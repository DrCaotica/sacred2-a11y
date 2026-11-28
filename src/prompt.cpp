#include "prompt.h"
#include "hud.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "nearby.h"
#include "rml.h"
#include "speech.h"
#include "util.h"
#include "world.h"
#include "worldsounds.h"

#include <RmlUi/Core.h>

#include <cmath>
#include <format>
#include <string>

namespace
{
    // What the hint is about: within this reach of the hero (world units, about 40 to the metre).
    constexpr double kReach = 250.0;
    // The hint must stay a few frames before it is said, and be gone a while before the same word is said again.
    constexpr int kShowFrames = 4;
    constexpr int kGoneFrames = 30;

    std::string g_said;
    bool g_shownNow = false;     // the hint is on the screen this frame
    std::string g_pending;
    int g_shown = 0;
    int g_gone = 0;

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

    // What the mouse pointer is on, as the game has it: with the mouse as the input device the hint is about that,
    // not about what is nearest. False when the game has nothing there. `name` stays empty for what the mod has no
    // name for; `creature` is set when it is a creature.
    bool hoveredThing(std::string& name, uint32_t& creature, std::string& what)
    {
        uint32_t ref = 0;
        uint32_t kind = 0;
        creature = 0;
        if (!World::hovered(ref, kind))
        {
            return false;
        }
        what = std::format("ref {} kind {:x}", ref, kind);
        if ((kind & 0xff) == 2)   // the object manager's
        {
            for (const World::Creature& c : World::creatures())
            {
                if (c.ref == ref)
                {
                    name = c.name;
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
            if (!c.hostile && !c.name.empty() && c.layer == hp.sz && d < bestD)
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
            std::string name = o.cls == "cEntityDoor" ? Lang::tr("Tür", "Door") : WorldSounds::landmarkName(o.type);
            if (name.empty())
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
                best = std::move(name);
                if (creature)
                {
                    *creature = 0;
                }
            }
        }
        if (best.empty() && !unnamed.empty() && !creature)
        {
            LOG("Prompt: nothing with a name near; the nearest thing of the world list: {}", unnamed);
        }
        return best;
    }
}

void Prompt::frame()
{
    const std::string t = (World::hero() && !Menu::active() && !Hud::quiet()) ? hintText() : std::string();
    g_shownNow = !t.empty();
    if (t.empty())
    {
        g_shown = 0;
        if (++g_gone > kGoneFrames)
        {
            g_said.clear();
        }
        return;
    }
    g_gone = 0;
    if (t != g_pending)
    {
        g_pending = t;
        g_shown = 0;
    }
    if (++g_shown != kShowFrames || t == g_said)
    {
        return;
    }
    g_said = t;
    uint32_t ref = 0;
    std::string what;
    std::string seen = "nothing under the pointer";
    if (!hoveredThing(what, ref, seen))
    {
        what = whatIsNear();
    }
    LOG("Prompt: '{}' ({}), {}", t, what, seen);
    Speech::say(what.empty() ? t : std::format("{}: {}", t, what), false, "prompt");
}

bool Prompt::underPointer()
{
    uint32_t ref = 0;
    uint32_t kind = 0;
    return g_shownNow && World::hovered(ref, kind);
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
    if (hoveredThing(name, creatureRef, seen))
    {
        return creatureRef != 0;
    }
    whatIsNear(&creatureRef);
    return creatureRef != 0;
}
