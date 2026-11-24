#include "nearby.h"
#include "directions.h"
#include "guide.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "speech.h"
#include "world.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

namespace
{
    // What a seeing player has on the screen, roughly: the view reaches about 30 m around the hero. Creatures far
    // above or below (on a cliff, in a cellar) are left out.
    constexpr double kRange = 1200.0;
    constexpr double kHeightRange = 400.0;
    // Said as "oben" / "unten" from here on (about 3 m).
    constexpr double kHeightSaid = 120.0;

    enum Group { All, Enemies, Others, GroupCount };

    Group g_group = All;
    uint32_t g_cursorRef = 0;      // the creature under the cursor (by its ref, which stays while it lives)
    bool g_hasCursor = false;

    const char* groupName(Group g)
    {
        switch (g)
        {
        case All: return Lang::tr("Alles", "Everything");
        case Enemies: return Lang::tr("Gegner", "Enemies");
        case Others: return Lang::tr("Figuren", "Characters");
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
    };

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
            const double dz = cr.at.z - h.z;
            if (d > kRange || std::abs(dz) > kHeightRange)
            {
                continue;
            }
            if (cr.name.empty())
            {
                // An unnamed friendly creature says nothing a seeing player would read; an unnamed enemy still
                // matters.
                if (!cr.hostile)
                {
                    continue;
                }
                cr.name = Lang::tr("Gegner", "Enemy");
            }
            if ((g_group == Enemies && !cr.hostile) || (g_group == Others && cr.hostile))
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
        std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.distance < b.distance; });
        return true;
    }

    std::string describe(const Entry& e, size_t index, size_t count)
    {
        std::string s = e.c.name;
        if (e.c.hostile)
        {
            s += std::string(", ") + Lang::tr("Gegner", "enemy");
        }
        if (e.distance / World::kUnitsPerMetre >= 2)
        {
            s += ", " + Directions::of(e.dx, e.dy);
        }
        s += ", " + Directions::distance(e.distance);
        if (e.dz > kHeightSaid)
        {
            s += std::string(", ") + Lang::tr("oben", "above");
        }
        else if (e.dz < -kHeightSaid)
        {
            s += std::string(", ") + Lang::tr("unten", "below");
        }
        s += std::format(", {} {} {}", index + 1, Lang::tr("von", "of"), count);
        return s;
    }

    std::string nothing()
    {
        switch (g_group)
        {
        case Enemies: return Lang::tr("Keine Gegner in der Nähe", "No enemies nearby");
        case Others: return Lang::tr("Niemand in der Nähe", "Nobody nearby");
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
        const std::string text = describe(list[at], at, n);
        Speech::say(prefix.empty() ? text : prefix + ". " + text, true, reason);
    }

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
    if (Menu::active() || !World::hero())
    {
        return;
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
                Speech::say(std::format("{} {}", Lang::tr("Blick nach", "Facing"), f), true, "facing");
            }
            if (Keys::pressed(VK_HOME) && !Keys::ctrl() && !Keys::alt())
            {
                said = f;
                Speech::say(std::format("{} {}", Lang::tr("Blick nach", "Facing"), f), true, "facing");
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
        // The chosen creature becomes the guide's target.
        std::vector<Entry> list;
        const int i = snapshot(list) ? indexOfCursor(list) : -1;
        if (i < 0)
        {
            Speech::say(Lang::tr("Erst mit den Pfeilen eine Figur wählen", "First choose a creature with the arrows"), true, "nearby");
            return;
        }
        const World::Creature& c = list[static_cast<size_t>(i)].c;
        Guide::setCreature(c.ref, c.at, c.name);
    }
}

bool Nearby::selected(uint32_t& ref)
{
    ref = g_cursorRef;
    return g_hasCursor;
}
