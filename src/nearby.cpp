#include "nearby.h"
#include "directions.h"
#include "gamedata.h"
#include "guide.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "speech.h"
#include "world.h"
#include "worldsounds.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

namespace
{
    // What a seeing player has around him: 30 m around the hero, and whatever else is on the screen (as the sounds). Creatures far
    // above or below (on a cliff, in a cellar) are left out.
    constexpr double kRange = 1200.0;
    constexpr double kEnemyRange = 1600.0;
    constexpr double kHeightRange = 400.0;
    // Said as "oben" / "unten" from here on (about 3 m).
    constexpr double kHeightSaid = 120.0;

    enum Group { All, Enemies, Companions, Others, Things, GroupCount };

    // Chests (from the world list, own refs) get this bit in the cursor's key; items share the creatures' refs.
    constexpr uint32_t kContainerBit = 0x40000000u;

    Group g_group = All;
    uint32_t g_cursorRef = 0;      // the creature under the cursor (by its ref, which stays while it lives)
    bool g_hasCursor = false;
    ULONGLONG g_cursorTick = 0;    // when the cursor was last put on something

    const char* groupName(Group g)
    {
        switch (g)
        {
        case All: return Lang::tr("Alles", "Everything");
        case Enemies: return Lang::tr("Gegner", "Enemies");
        case Companions: return Lang::tr("Begleiter", "Companions");
        case Others: return Lang::tr("Figuren", "Characters");
        case Things: return Lang::tr("Truhen und Gegenstände", "Chests and items");
        default: return "";
        }
    }

    struct Entry
    {
        World::Creature c;
        double distance = 0;
        double dx = 0;        // from the hero, world units
        double dy = 0;
        double forward = 0;   // along the camera's view on the ground
        double right = 0;
        double dz = 0;
        bool thing = false;   // a chest or an item (c holds its key, place and name)
        bool landmark = false; // a thing that is neither opened nor picked up: a soul stone
    };

    // On the screen: what the player sees, and what sounds (WorldSounds) - farther than kRange when the view reaches.
    bool onScreen(const World::Vec3& at)
    {
        double nx = 0, ny = 0;
        return World::toScreen({at.x, at.y, at.z + 30}, nx, ny) && std::abs(nx) <= 1.0 && std::abs(ny) <= 1.0;
    }

    bool snapshot(std::vector<Entry>& out)
    {
        out.clear();
        World::Pos hp;
        if (!World::heroPos(hp))
        {
            return false;
        }
        const World::Vec3 h = World::global(hp);
        for (World::Creature& cr : World::creatures())
        {
            const double dx = cr.at.x - h.x;
            const double dy = cr.at.y - h.y;
            const double d = std::hypot(dx, dy);
            if (!cr.active && cr.taskId == 0)
            {
                continue;   // not placed by the game yet (see World::Creature::active); named people stay, for the guide
            }
            // Until it is placed its height is not known: taken as the hero's.
            const double dz = cr.active ? cr.at.z - h.z : 0.0;
            // A cave lies under the same place as the land above it: only the hero's own level counts.
            if ((d > kRange && !onScreen(cr.at)) || std::abs(dz) > kHeightRange || cr.layer != hp.sz)
            {
                continue;
            }
            // Enemies only as far as they sound (40 m): the screen can reach 150 m, and the list held 108 of them.
            if (cr.hostile && d > kEnemyRange)
            {
                continue;
            }
            if (cr.name.empty())
            {
                // An unnamed friendly creature says nothing a seeing player would read; an unnamed enemy still
                // matters, and so does one of the hero's own.
                if (cr.mine)
                {
                    cr.name = Lang::tr("Begleiter", "Companion");
                }
                else if (!cr.hostile)
                {
                    continue;
                }
                else
                {
                    cr.name = Lang::tr("Gegner", "Enemy");
                }
            }
            if ((g_group == Enemies && !cr.hostile) || (g_group == Others && (cr.hostile || cr.mine)) ||
                (g_group == Companions && !cr.mine) || g_group == Things)
            {
                continue;
            }
            Entry e;
            e.distance = d;
            Directions::relative(dx, dy, e.forward, e.right);
            e.dx = dx;
            e.dy = dy;
            e.dz = dz;
            e.c = std::move(cr);
            out.push_back(std::move(e));
        }
        if (g_group == All || g_group == Things)
        {
            const auto add = [&](uint32_t key, const World::Vec3& at, int layer, std::string name, bool landmark = false) {
                const double dx = at.x - h.x;
                const double dy = at.y - h.y;
                const double d = std::hypot(dx, dy);
                // Chests and items: as the sounds, not from farther or from more above or below than they are seen.
                if ((d > kRange && !onScreen(at)) || !WorldSounds::thingInView(h, at) || layer != hp.sz)
                {
                    return;
                }
                Entry e;
                e.thing = true;
                e.landmark = landmark;
                e.c.ref = key;
                e.c.at = at;
                e.c.layer = layer;
                e.c.name = std::move(name);
                e.distance = d;
                Directions::relative(dx, dy, e.forward, e.right);
                e.dx = dx;
                e.dy = dy;
                e.dz = at.z - h.z;
                out.push_back(std::move(e));
            };
            for (const World::WorldObject& o : World::worldObjects())
            {
                if (WorldSounds::isContainer(o))
                {
                    add(kContainerBit | o.ref, o.at, o.layer, WorldSounds::containerName(o));
                }
                else if (WorldSounds::isSoulStone(o))
                {
                    add(kContainerBit | o.ref, o.at, o.layer, WorldSounds::landmarkName(o.type), true);
                }
            }
            for (const World::GroundItem& it : World::groundItems())
            {
                add(it.ref, it.at, it.layer, WorldSounds::itemName(it));
            }
        }
        std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.distance < b.distance; });
        return true;
    }

    std::string describe(const Entry& e, size_t index, size_t count)
    {
        std::string s = e.c.name;
        if (!e.thing && !e.c.hostile && !e.c.mine)
        {
            // A combo master, a blacksmith, a trader ... by what the creature is in the game's tables.
            if (const std::string job = GameData::job(e.c.creatureId); !job.empty() && e.c.name.find(job) == std::string::npos)
            {
                s += ", " + job;
            }
        }
        if (!e.thing && !e.c.hostile && WorldSounds::hasQuest(e.c.taskId))
        {
            s += std::string(", ") + Lang::tr("Quest", "Quest");   // a quest to take from this person, or one to report to them
        }
        if (e.c.hostile)
        {
            s += std::string(", ") + Lang::tr("Gegner", "enemy");
            World::Pos hp;
            if (World::heroPos(hp) && WorldSounds::inReach(World::global(hp), hp.sz, e.c, World::weaponReach()))
            {
                s += std::string(", ") + Lang::tr("in Reichweite", "in range");
            }
        }
        else if (e.c.mine)
        {
            // In the companions' own group the word is the group's name already; the life points instead.
            s += g_group == Companions ? ", " + Lang::format(Lang::tr("Leben {:.0f}", "life {:.0f}"), e.c.health)
                                       : std::string(", ") + Lang::tr("Begleiter", "companion");
        }
        if (e.distance / World::kUnitsPerMetre >= 2)
        {
            s += ", " + Directions::of(e.dx, e.dy);
        }
        s += ", " + Directions::distance(e.distance);
        // On another floor or up a rock: by how much ("hier, oben" for somebody on the floor above read as a
        // contradiction).
        if (std::abs(e.dz) > kHeightSaid)
        {
            const int m = std::max(1, static_cast<int>(std::lround(std::abs(e.dz) / World::kUnitsPerMetre)));
            s += ", " + Lang::format(e.dz > 0 ? Lang::plural(m, "{} Meter höher", "{} metre higher", "{} Meter höher", "{} metres higher")
                                              : Lang::plural(m, "{} Meter tiefer", "{} metre lower", "{} Meter tiefer", "{} metres lower"), m);
        }
        s += ", " + Lang::format(Lang::tr("{} von {}", "{} of {}"), index + 1, count);
        return s;
    }

    std::string nothing()
    {
        switch (g_group)
        {
        case Enemies: return Lang::tr("Keine Gegner in der Nähe", "No enemies nearby");
        case Companions: return Lang::tr("Keine Begleiter in der Nähe", "No companions nearby");
        case Others: return Lang::tr("Niemand in der Nähe", "Nobody nearby");
        case Things: return Lang::tr("Keine Truhen oder Gegenstände in der Nähe", "No chests or items nearby");
        default: return Lang::tr("Nichts in der Nähe", "Nothing nearby");
        }
    }

    int indexOfCursor(const std::vector<Entry>& list)
    {
        if (!g_hasCursor)
        {
            return -1;
        }
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (list[i].c.ref == g_cursorRef)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    void sayAt(const std::vector<Entry>& list, int i, const std::string& prefix, const char* reason)
    {
        if (list.empty())
        {
            g_hasCursor = false;
            Speech::say(prefix.empty() ? nothing() : prefix + ". " + nothing(), true, reason);
            return;
        }
        const size_t n = list.size();
        const size_t at = static_cast<size_t>((i % static_cast<int>(n) + static_cast<int>(n)) % static_cast<int>(n));
        g_cursorRef = list[at].c.ref;
        g_hasCursor = true;
        g_cursorTick = GetTickCount64();
        const std::string text = describe(list[at], at, n);
        Speech::say(prefix.empty() ? text : prefix + ". " + text, true, reason);
    }

    bool g_sayFacing = false;   // asked for from outside (the gamepad)

    void step(int delta)
    {
        std::vector<Entry> list;
        if (!snapshot(list))
        {
            return;
        }
        const int i = indexOfCursor(list);
        // From nowhere (or a creature that went away): the nearest one, whichever way.
        sayAt(list, i < 0 ? 0 : i + delta, {}, "nearby");
    }

    void switchGroup(int delta)
    {
        g_group = static_cast<Group>(((g_group + delta) % GroupCount + GroupCount) % GroupCount);
        std::vector<Entry> list;
        if (!snapshot(list))
        {
            return;
        }
        sayAt(list, 0, groupName(g_group), "nearby");
    }

    void repeat()
    {
        std::vector<Entry> list;
        if (!snapshot(list))
        {
            return;
        }
        const int i = indexOfCursor(list);
        if (i < 0)
        {
            sayAt(list, 0, {}, "nearby");
            return;
        }
        sayAt(list, i, {}, "nearby");
    }
}

void Nearby::frame()
{
    // Menus have the arrows; outside the world (no hero) there is nothing to list.
    if (!World::hero())
    {
        // Loading another save: the cursor's ref would name another entity in the next world (J would walk to it).
        g_hasCursor = false;
        return;
    }
    if (Menu::active())
    {
        return;
    }
    // Going down into a cave level or back up (Pos.sz: 0 the surface; navi files D1, D2 below it).
    {
        // (The cave levels are the layers -1 and -2: "not known yet" must be none of them. With -1 for it, coming up
        // from the first level was never said.)
        constexpr int kUnknown = 127;
        static int lastLayer = kUnknown;
        World::Pos hp;
        if (World::heroPos(hp) && hp.sz != lastLayer)
        {
            if (lastLayer != kUnknown)
            {
                LOG("Nearby: hero layer {} -> {}", lastLayer, hp.sz);
                Speech::say(hp.sz == 0 ? std::string(Lang::tr("Oberfläche", "Surface"))
                                       : Lang::format(Lang::tr("Untergrund, Ebene {}", "Underground, level {}"), std::abs(hp.sz)),
                    false, "layer");
            }
            lastLayer = hp.sz;
        }
    }
    // The camera's view as a compass word: said when it turned and has stood still for a moment in another
    // direction (A/D, the pad), and on Home.
    {
        static double lastC = 2;
        static double lastS = 2;
        static ULONGLONG stillSince = 0;
        static std::string said;
        double c = 0;
        double s = 0;
        if (World::camera(c, s))
        {
            const ULONGLONG now = GetTickCount64();
            if (std::abs(c - lastC) > 1e-4 || std::abs(s - lastS) > 1e-4)
            {
                lastC = c;
                lastS = s;
                stillSince = now;
            }
            const std::string f = Directions::facing();
            if (said.empty())
            {
                said = f;   // the first view after loading is not news
            }
            else if (now - stillSince > 350 && f != said)
            {
                said = f;
                Speech::say(Lang::format(Lang::tr("Blick nach {}", "Facing {}"), f), true, "facing");
            }
            if ((Keys::pressed(VK_HOME) && !Keys::ctrl() && !Keys::alt()) || g_sayFacing)
            {
                g_sayFacing = false;
                said = f;
                Speech::say(Lang::format(Lang::tr("Blick nach {}", "Facing {}"), f), true, "facing");
            }
        }
    }
    if (Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::pressed(VK_DOWN))
    {
        step(1);
    }
    else if (Keys::pressed(VK_UP))
    {
        step(-1);
    }
    else if (Keys::pressed(VK_RIGHT))
    {
        switchGroup(1);
    }
    else if (Keys::pressed(VK_LEFT))
    {
        switchGroup(-1);
    }
    else if (Keys::pressed(VK_END) && !Keys::shift())
    {
        repeat();
    }
    else if (Keys::pressed(VK_RETURN))
    {
        setTarget();
    }
}

void Nearby::step(int delta)
{
    ::step(delta);
}

void Nearby::switchGroup(int delta)
{
    ::switchGroup(delta);
}

void Nearby::repeat()
{
    ::repeat();
}

void Nearby::setTarget()
{
    // The chosen creature becomes the guide's target.
    std::vector<Entry> list;
    const int i = snapshot(list) ? indexOfCursor(list) : -1;
    if (i < 0)
    {
        Speech::say(Lang::tr("Erst eine Figur aus der Liste wählen", "First choose a creature from the list"), true, "nearby");
        return;
    }
    const Entry& e = list[static_cast<size_t>(i)];
    if (e.thing)
    {
        Guide::setPlace(e.c.at, e.c.name, e.c.layer);   // chests and items stay where they are
    }
    else
    {
        Guide::setCreature(e.c.ref, e.c.at, e.c.name, e.c.layer);
    }
}

void Nearby::sayFacing()
{
    g_sayFacing = true;   // said by frame(), which knows the camera
}

bool Nearby::selected(uint32_t& ref)
{
    ref = g_cursorRef;
    return g_hasCursor;
}

void Nearby::select(uint32_t ref)
{
    g_cursorRef = ref;
    g_hasCursor = true;
    g_cursorTick = GetTickCount64();
}

unsigned long long Nearby::selectedAt()
{
    return g_hasCursor ? g_cursorTick : 0;
}

bool Nearby::selectedThing(World::Vec3& at, std::string& name)
{
    if (!g_hasCursor)
    {
        return false;
    }
    const Group keep = g_group;
    g_group = Things;
    std::vector<Entry> list;
    const bool ok = snapshot(list);
    g_group = keep;
    if (!ok)
    {
        return false;
    }
    for (const Entry& e : list)
    {
        if (e.c.ref == g_cursorRef)
        {
            at = e.c.at;
            name = e.c.name;
            return true;
        }
    }
    return false;
}

bool Nearby::nearestThing(double reach, World::Vec3& at, std::string& name, uint32_t& key)
{
    const Group keep = g_group;
    g_group = Things;
    std::vector<Entry> list;
    const bool ok = snapshot(list);
    g_group = keep;
    // The nearest chest or item; a soul stone is nothing to open or pick up.
    for (const Entry& e : list)
    {
        if (!ok || e.distance > reach)
        {
            break;
        }
        if (!e.landmark)
        {
            at = e.c.at;
            name = e.c.name;
            key = e.c.ref;
            return true;
        }
    }
    return false;
}
