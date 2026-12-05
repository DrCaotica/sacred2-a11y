#include "prompt.h"
#include "crosskey.h"
#include "hud.h"
#include "gamedata.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "nearby.h"
#include "order.h"
#include "pad.h"
#include "rml.h"
#include "speech.h"
#include "util.h"
#include "world.h"
#include "worldsounds.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <cmath>
#include <format>
#include <string>

namespace
{
    // What the hint is about: within this reach of the hero (world units, about 40 to the metre).
    constexpr double kReach = 250.0;
    // The hint must stay a moment before it is said (walking past a door it flickers between the things in reach),
    // and be gone a while before the same one is said again. In time, not frames: the game runs at 60 to 140 a second.
    constexpr ULONGLONG kShowMs = 200;
    constexpr ULONGLONG kGoneMs = 500;

    std::string g_said;          // the hint last said: its word and what it is about
    bool g_shownNow = false;     // the hint is on the screen this frame
    std::string g_pending;       // the hint on the screen (empty: none)
    ULONGLONG g_goneSince = 0;   // since when no hint is shown (0: one is)
    ULONGLONG g_since = 0;       // when the hint shown now appeared

    std::string hintText()
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("ingame_InteractPrompt");
        if (!d)
        {
            return {};
        }
        Rml::Element* panel = d->GetElementById("prompt");
        Rml::Element* text = d->GetElementById("prompt-text");
        if (!panel || !text || !panel->IsVisible(true))
        {
            return {};
        }
        return Util::squeeze(Rmlx::text(text));
    }

    // What a ref of the game's stands for (kind 2: a creature or an item of the object manager, 1: a thing of the
    // world list). True when the mod finds it in its lists; `name` stays empty for what it has no name for;
    // `creature` is set when it is a creature.
    bool describe(uint32_t ref, uint32_t kind, std::string& name, uint32_t& creature, std::string& what)
    {
        creature = 0;
        what = std::format("ref {} kind {:x}", ref, kind);
        if ((kind & 0xff) == 2)   // the object manager's
        {
            for (const World::Creature& c : World::creatures())
            {
                if (c.ref == ref)
                {
                    name = c.name.empty() && c.hostile ? std::string(Lang::tr("Gegner", "Enemy")) : c.name;
                    creature = ref;
                    return true;
                }
            }
            for (const World::GroundItem& it : World::groundItems())
            {
                if (it.ref == ref)
                {
                    name = WorldSounds::itemName(it);
                    return true;
                }
            }
        }
        else if ((kind & 0xff) == 1)   // the world list's
        {
            for (const World::WorldObject& o : World::worldObjects(true))
            {
                if (o.ref == ref)
                {
                    what += std::format(" {} type {}", o.cls, o.type);
                    if (o.cls == "cEntityDoor")
                    {
                        name = Lang::tr("Tür", "Door");
                    }
                    else if (WorldSounds::isContainer(o))
                    {
                        name = WorldSounds::containerName(o);
                    }
                    else
                    {
                        name = WorldSounds::landmarkName(o.type);
                    }
                    return true;
                }
            }
        }
        return false;
    }

    // The hint is the gamepad's: about the first of the game's candidates (what is close in front of the hero), not
    // about what the mouse pointer is on. So with the gamepad, and with the keyboard when the mod makes it so.
    bool padStyle()
    {
        return World::inputDevice() == 1 || CrossKey::padHint();
    }

    // What the mouse pointer is on, as the game has it: with the mouse as the input device the hint is about that,
    // not about what is nearest. False when the game has nothing there.
    bool hoveredThing(std::string& name, uint32_t& creature, std::string& what)
    {
        uint32_t ref = 0;
        uint32_t kind = 0;
        creature = 0;
        if (padStyle() || !World::hovered(ref, kind))
        {
            return false;
        }
        describe(ref, kind, name, creature, what);
        return true;
    }

    // The first of the game's candidates: what the gamepad's hint is about, and what Cross (or J) uses. False when
    // the game has none (or the mod does not know them).
    bool candidateThing(std::string& name, uint32_t& creature, std::string& what)
    {
        uint32_t ref = 0;
        int kind = 0;
        int type = 0;
        creature = 0;
        if (!padStyle() || !CrossKey::candidate(ref, kind, type))
        {
            return false;
        }
        describe(ref, static_cast<uint32_t>(kind), name, creature, what);
        what = std::format("the game's candidate: {}, hint type {}", what, type);
        return true;
    }

    // The nearest thing (chest, item) or friendly creature close to the hero; `creature` set when it is a creature.
    // A guess, for when the game does not tell what the hint is about.
    std::string whatIsNear(uint32_t* creature = nullptr)
    {
        World::Pos hp;
        if (!World::heroPos(hp))
        {
            return {};
        }
        const World::Vec3 h = World::global(hp);
        std::string best;
        double bestD = kReach;
        for (const World::Creature& c : World::creatures())
        {
            const double d = std::hypot(c.at.x - h.x, c.at.y - h.y);
            // An animal is never what the hint is about (a cat near a temple's altar was said as "Benutzen: Katze").
            const GameData::Type* type = GameData::type(c.type);
            const bool animal = type && (type->subfamily == "SUBFAM_LIFE_ANIMAL" || type->subfamily == "SUBFAM_LIFE_ANIMAL_ATMO" ||
                                         type->subfamily == "SUBFAM_LIFE_INSECT");
            // Nor somebody on the floor above or below (a door under the village elder's room was "Öffnen:
            // Ortsvorsteher Throdeth").
            if (!animal && !c.hostile && !c.name.empty() && c.layer == hp.sz && d < bestD && std::abs(c.at.z - h.z) <= 120)
            {
                bestD = d;
                best = c.name;
                if (creature)
                {
                    *creature = c.ref;
                }
            }
        }
        World::Vec3 at;
        std::string name;
        uint32_t key = 0;
        if (Nearby::nearestThing(bestD, at, name, key) && std::hypot(at.x - h.x, at.y - h.y) < bestD)
        {
            bestD = std::hypot(at.x - h.x, at.y - h.y);
            best = name;
            if (creature)
            {
                *creature = 0;   // a thing is nearer
            }
        }
        // Doors ("Öffnen" / "Schliessen" at a house door) and the other things to use: soul stones ("Aktivieren"),
        // portals, the player chest ... (WorldSounds::landmarkName). The nearest thing without a name goes to the log,
        // to be given one.
        std::string unnamed;
        double unnamedD = kReach;
        for (const World::WorldObject& o : World::worldObjects(true))
        {
            const double d = std::hypot(o.at.x - h.x, o.at.y - h.y);
            if (o.layer != hp.sz || d >= kReach || std::abs(o.at.z - h.z) > 200)
            {
                continue;
            }
            std::string label = o.cls == "cEntityDoor" ? Lang::tr("Tür", "Door") : WorldSounds::landmarkName(o.type);
            if (label.empty())
            {
                if (d < unnamedD && o.cls != "cEntityTree3D" && o.cls != "cEntityTriggerVol" && !WorldSounds::isContainer(o))
                {
                    unnamedD = d;
                    unnamed = std::format("{} type {} at {:.0f}", o.cls, o.type, d);
                }
                continue;
            }
            if (d < bestD)
            {
                bestD = d;
                best = std::move(label);
                if (creature)
                {
                    *creature = 0;
                }
            }
        }
        if (best.empty() && !unnamed.empty() && (!creature || *creature == 0))
        {
            LOG("Prompt: nothing with a name near; the nearest thing of the world list: {}", unnamed);
        }
        return best;
    }
}

namespace
{
    // What the person is (", Kombomeister") and ", Quest" for one with a quest to give or to report to.
    std::string questMark(uint32_t creatureRef)
    {
        if (creatureRef)
        {
            for (const World::Creature& c : World::creatures())
            {
                if (c.ref == creatureRef)
                {
                    std::string out;
                    if (const std::string job = GameData::job(c.creatureId); !job.empty() && c.name.find(job) == std::string::npos)
                    {
                        out += ", " + job;
                    }
                    if (WorldSounds::hasQuest(c.taskId))
                    {
                        out += std::string(", ") + Lang::tr("Quest", "Quest");
                    }
                    return out;
                }
            }
        }
        return {};
    }

    // With the gamepad the game chooses whom Cross (or R1) talks to: near the hero, in the direction he looks or
    // walks. Its command to the hero names the target, so after the press the mod says who was meant - the hint
    // itself does not tell, and the nearest person need not be the one.
    void watchPadTarget()
    {
        static ULONGLONG pressed = 0;
        static ULONGLONG seenTick = 0;
        static uint32_t saidRef = 0;
        static ULONGLONG saidAt = 0;
        if (World::inputDevice() != 1)
        {
            return;
        }
        const ULONGLONG now = GetTickCount64();
        if (Pad::pressedAlone(Pad::Cross) || Pad::pressedAlone(Pad::R1))
        {
            pressed = now;
        }
        uint32_t ref = 0;
        int kind = 0;
        unsigned long long tick = 0;
        if (!Order::padTarget(ref, kind, tick) || tick == seenTick)
        {
            return;
        }
        seenTick = tick;
        if (now - pressed > 700 || kind != 2 || (ref == saidRef && now - saidAt < 3000))
        {
            return;
        }
        for (const World::Creature& c : World::creatures())
        {
            if (c.ref != ref || c.hostile || c.name.empty())
            {
                continue;
            }
            saidRef = ref;
            saidAt = now;
            const bool quest = WorldSounds::hasQuest(c.taskId);
            LOG("Prompt: the gamepad's command goes to '{}' (ref {}, task {}{})", c.name, ref, c.taskId, quest ? ", quest" : "");
            Speech::say(quest ? c.name + ", " + Lang::tr("Quest", "Quest") : c.name, false, "target");
            return;
        }
    }
}

void Prompt::frame()
{
    if (World::hero() && !Menu::active())
    {
        watchPadTarget();
    }
    const std::string t = (World::hero() && !Menu::active() && !Hud::quiet()) ? hintText() : std::string();
    g_shownNow = !t.empty();
    const ULONGLONG now = GetTickCount64();
    if (t.empty())
    {
        g_pending.clear();
        if (!g_goneSince)
        {
            g_goneSince = now;
        }
        if (now - g_goneSince > kGoneMs)
        {
            g_said.clear();
        }
        return;
    }
    g_goneSince = 0;
    // The same word about something else is another hint ("Reden" for the guard, then for the trader beside him):
    // where the game tells what the hint is about, that counts as well.
    std::string key = t;
    if (uint32_t candidate = 0; padStyle())
    {
        int kind = 0;
        int type = 0;
        if (CrossKey::candidate(candidate, kind, type))
        {
            key += std::format("|{}:{}", candidate, kind);
        }
    }
    if (key != g_pending)
    {
        g_pending = key;
        g_since = now;
    }
    if (now - g_since < kShowMs || key == g_said)
    {
        return;
    }
    g_said = key;
    uint32_t ref = 0;
    std::string what;
    // The gamepad's hint (and the keyboard's, when the mod makes it the gamepad's) is about the first of the game's
    // candidates; the mouse's about what the pointer is on. Only when the game tells neither: the nearest thing.
    std::string seen = padStyle() ? "no candidate known" : "nothing under the pointer";
    if (!candidateThing(what, ref, seen) && !hoveredThing(what, ref, seen))
    {
        what = whatIsNear(&ref);
    }
    what += questMark(ref);
    LOG("Prompt: '{}' ({}), {}", t, what, seen);
    Speech::say(what.empty() ? t : std::format("{}: {}", t, what), false, "prompt");
}

bool Prompt::underPointer()
{
    uint32_t ref = 0;
    uint32_t kind = 0;
    return g_shownNow && !padStyle() && World::hovered(ref, kind);
}

bool Prompt::nameOf(uint32_t ref, uint32_t kind, std::string& name, uint32_t& creature)
{
    std::string what;
    return describe(ref, kind, name, creature, what);
}

unsigned long long Prompt::since()
{
    return g_shownNow ? g_since : 0;
}

bool Prompt::subject(uint32_t& creatureRef)
{
    if (!g_shownNow)
    {
        return false;
    }
    creatureRef = 0;
    std::string name;
    std::string seen;
    if (candidateThing(name, creatureRef, seen) || hoveredThing(name, creatureRef, seen))
    {
        return creatureRef != 0;
    }
    whatIsNear(&creatureRef);
    return creatureRef != 0;
}
