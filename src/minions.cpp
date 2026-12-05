#include "minions.h"
#include "directions.h"
#include "hud.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "rml.h"
#include "speech.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <cmath>
#include <format>
#include <map>
#include <string>
#include <vector>

namespace
{
    struct Known
    {
        std::string name;
        float most = 0;      // the most life seen: what "low" is measured by (the maximum itself is not read)
        bool low = false;
        int missing = 0;     // frames not seen
    };
    std::map<uint32_t, Known> g_known;
    int g_range = -1;
    bool g_focus = false;
    int g_every = 0;

    std::map<uint32_t, float> g_lifeBefore;   // the companions' life when a healing potion was taken (Potions)

    // The game's own words for the orders (UI_ATTACKRANGE_LOW / _MID / _HIGH, UI_MINION_ATTACK_SPREAD / _FOCUS).
    std::string rangeText(int range)
    {
        static const char* keys[] = {"0022693587", "0022705659", "2558525393"};
        if (range < 0 || range > 2)
        {
            return {};
        }
        if (std::string t = Rmlx::translate(keys[range]); !t.empty())
        {
            return t;
        }
        switch (range)
        {
        case 0:
            return Lang::tr("Befehl: Bleibt in meiner Nähe", "Order: Stay near me");
        case 1:
            return Lang::tr("Befehl: Geht auf Halbdistanz", "Order: Stay at medium range");
        default:
            return Lang::tr("Befehl: Ausschwärmen", "Order: Spread out");
        }
    }

    std::string modeText(bool focus)
    {
        const std::string t = Rmlx::translate(focus ? "0519088685" : "2005335836");
        return !t.empty() ? t
                          : std::string(focus ? Lang::tr("Befehl: Greift als Gruppe an", "Order: Attack as group")
                                              : Lang::tr("Befehl: Einzeln angreifen", "Order: Attack individually"));
    }

    // A space at `at`: ASCII, no-break (U+00A0) or narrow no-break (U+202F, French before a colon). Its length in
    // bytes, 0 for none.
    size_t spaceAt(const std::string& s, size_t at)
    {
        if (at < s.size() && s[at] == ' ')
        {
            return 1;
        }
        if (s.compare(at, 2, "\xC2\xA0") == 0)
        {
            return 2;
        }
        if (s.compare(at, 3, "\xE2\x80\xAF") == 0)
        {
            return 3;
        }
        return 0;
    }

    // "Befehl: Ausschwärmen" -> "Ausschwärmen"; also the French "Ordre : ..." (with a no-break space before the colon).
    std::string bare(std::string s)
    {
        for (size_t at = s.find(':'); at != std::string::npos; at = s.find(':', at + 1))
        {
            if (spaceAt(s, at + 1) > 0)
            {
                s.erase(0, at + 1);
                break;
            }
        }
        size_t from = 0;
        for (size_t n; (n = spaceAt(s, from)) > 0;)
        {
            from += n;
        }
        s.erase(0, from);
        while (!s.empty() && s.back() == ' ')
        {
            s.pop_back();
        }
        return s;
    }

    std::vector<World::Creature> mine()
    {
        std::vector<World::Creature> out;
        for (World::Creature& c : World::creatures())
        {
            if (c.mine)
            {
                out.push_back(std::move(c));
            }
        }
        return out;
    }

    // Companions that come, go and get low on life; the order when it changes.
    void watch()
    {
        int range = -1;
        bool focus = false;
        if (World::minionOrders(range, focus))
        {
            if (g_range >= 0 && (range != g_range || focus != g_focus))
            {
                // The game shows the same words as a message, which Hud says: only when it did not.
                const std::string text = range != g_range ? rangeText(range) : modeText(focus);
                LOG("Minions: order now range {} focus {} ('{}')", range, focus, text);
                if (!Hud::saidLately(text))
                {
                    Speech::say(text, false, "minions");
                }
            }
            g_range = range;
            g_focus = focus;
        }
        for (auto& [ref, k] : g_known)
        {
            ++k.missing;
        }
        for (const World::Creature& c : mine())
        {
            const bool isNew = !g_known.contains(c.ref);
            Known& k = g_known[c.ref];
            k.missing = 0;
            k.name = c.name.empty() ? std::string(Lang::tr("Begleiter", "Companion")) : c.name;
            k.most = std::max(k.most, c.health);
            if (isNew)
            {
                LOG("Minions: '{}' ref {} is the hero's (owner {}, group {}, life {:.0f})", k.name, c.ref, c.owner, c.group, c.health);
            }
            const bool low = k.most > 0 && c.health < k.most * 0.3f;
            if (low && !k.low)
            {
                Speech::say(std::format("{}: {}", k.name, Lang::tr("wenig Leben", "low on life")), false, "minions");
            }
            // Once low, it stays low until the life is back above 45 %: no new warning for every dip around 30 %.
            k.low = low || (k.low && c.health < k.most * 0.45f);
        }
        for (auto it = g_known.begin(); it != g_known.end();)
        {
            // Gone for three checks (about a second): dead, sent away, or left behind out of the game's range.
            if (it->second.missing >= 3)
            {
                LOG("Minions: '{}' ref {} is gone", it->second.name, it->first);
                Speech::say(std::format("{}: {}", it->second.name, Lang::tr("nicht mehr da", "gone")), false, "minions");
                it = g_known.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }
}

void Minions::rememberLife()
{
    g_lifeBefore.clear();
    for (const World::Creature& c : mine())
    {
        g_lifeBefore[c.ref] = c.health;
    }
}

std::string Minions::lifeAfterPotion()
{
    std::string s;
    for (const World::Creature& c : mine())
    {
        const auto before = g_lifeBefore.find(c.ref);
        LOG("Minions: after the potion '{}' life {:.0f} -> {:.0f}", c.name, before != g_lifeBefore.end() ? before->second : -1.0f,
            c.health);
        s += (s.empty() ? "" : "; ")
            + Lang::format(Lang::tr("{}, Leben {:.0f}", "{}, life {:.0f}"),
                c.name.empty() ? std::string(Lang::tr("Begleiter", "Companion")) : c.name, c.health);
    }
    return s;
}

void Minions::sayStatus()
{
    World::Pos hp;
    if (!World::heroPos(hp))
    {
        return;
    }
    const World::Vec3 h = World::global(hp);
    const std::vector<World::Creature> list = mine();
    std::string s;
    if (list.empty())
    {
        s = Lang::tr("Keine Begleiter", "No companions");
    }
    else
    {
        const long long count = static_cast<long long>(list.size());
        s = Lang::format(Lang::plural(count, "{} Begleiter", "{} companion", "{} Begleiter", "{} companions"), count);
        for (const World::Creature& c : list)
        {
            const double dx = c.at.x - h.x;
            const double dy = c.at.y - h.y;
            s += std::format("{} {}, {}, {}", &c == &list.front() ? ":" : ";",
                Lang::format(Lang::tr("{}, Leben {:.0f}", "{}, life {:.0f}"),
                    c.name.empty() ? std::string(Lang::tr("Begleiter", "Companion")) : c.name, c.health),
                Directions::of(dx, dy), Directions::distance(std::hypot(dx, dy)));
        }
    }
    int range = -1;
    bool focus = false;
    if (World::minionOrders(range, focus))
    {
        s += ". " + Lang::format(Lang::tr("Befehl: {}, {}", "Order: {}, {}"), bare(rangeText(range)), bare(modeText(focus)));
    }
    Speech::say(s, true, "minions");
}

void Minions::frame()
{
    if (!World::hero())
    {
        g_known.clear();
        g_range = -1;
        return;
    }
    if (++g_every % 20 == 0 && !Hud::quiet())
    {
        watch();
    }
    if (Keys::gameHasFocus() && !Menu::typing() && Keys::shift() && !Keys::ctrl() && !Keys::alt() && Keys::pressed('B'))
    {
        sayStatus();
    }
}
