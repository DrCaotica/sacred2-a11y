#include "potions.h"
#include "config.h"
#include "gamedata.h"
#include "hud.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "minions.h"
#include "rml.h"
#include "speech.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <cmath>
#include <format>
#include <map>
#include <string>

namespace
{
    constexpr int kSlots = 6;

    enum Kind { Unknown, Heal, Mentor, Undead, Mend, Concentration };
    enum Size { Small, Middle, Big };

    // The potions by item type (scripts\server\blueprint.txt: the blueprint's itemtypes and its bonus group):
    // heal (SB_power_canheal), mentor (BONUS_MENTOR, more experience, for a time), undead banishing
    // (BONUS_BANISH_UNDEAD_POTENTIAL, for a time), mending (SB_power_mend_dot), concentration (SB_power_concentrate).
    struct Info
    {
        uint32_t type;
        uint32_t blueprint;   // for the game's own name (GameData::blueprintText)
        Kind kind;
        Size size;
        const char* de;       // when the game's name is not known
        const char* en;
    };
    constexpr Info kPotions[] = {
        {2917, 59, Heal, Big, L10N("Heiltrank", "Healing potion")},
        {2918, 58, Heal, Middle, L10N("Heiltrank", "Healing potion")},
        {2919, 57, Heal, Small, L10N("Heiltrank", "Healing potion")},
        {2908, 654, Mentor, Big, L10N("Trank des Mentors", "Potion of the Mentor")},
        {2909, 655, Mentor, Middle, L10N("Trank des Mentors", "Potion of the Mentor")},
        {2910, 656, Mentor, Small, L10N("Trank des Mentors", "Potion of the Mentor")},
        {2914, 652, Undead, Big, L10N("Sog der Hölle", "Potion of Undead Death")},
        {2915, 651, Undead, Middle, L10N("Sog der Hölle", "Potion of Undead Death")},
        {2916, 650, Undead, Small, L10N("Sog der Hölle", "Potion of Undead Death")},
        {2911, 657, Mend, Big, L10N("Elixier der Genesung", "Recovery Elixir")},
        {2912, 659, Mend, Middle, L10N("Elixier der Genesung", "Recovery Elixir")},
        {2913, 653, Mend, Small, L10N("Elixier der Genesung", "Recovery Elixir")},
        {2920, 649, Concentration, Big, L10N("Trank der Konzentration", "Concentration potion")},
        {2921, 648, Concentration, Middle, L10N("Trank der Konzentration", "Concentration potion")},
        {2922, 647, Concentration, Small, L10N("Trank der Konzentration", "Concentration potion")},
    };

    const Info* infoOf(uint32_t type)
    {
        for (const Info& i : kPotions)
        {
            if (i.type == type)
            {
                return &i;
            }
        }
        return nullptr;
    }

    std::string nameOf(const Info& i)
    {
        const std::string& t = GameData::blueprintText(i.blueprint);
        return t.empty() ? std::string(Lang::tr(i.de, i.en)) : t;
    }

    // How long a potion works, in seconds: balance.txt Potion_small_duration = {9000,8000,7000,5500,4000},
    // Potion_middle_duration = {9000,9000,8000,7000,6000}, Potion_big_duration = {9000,9000,9000,9000,7500}, per
    // difficulty (bronze first), in hundredths of a second. The difficulty is not read: bronze.
    double durationOf(const Info& i)
    {
        if (i.kind != Mentor && i.kind != Undead)
        {
            return 0;
        }
        return 90.0;
    }

    struct SlotState
    {
        uint32_t type = 0;
        int count = -1;
        bool selected = false;
    };
    SlotState g_slots[kSlots];
    bool g_known = false;

    struct Running
    {
        std::string name;
        ULONGLONG end = 0;
    };
    std::map<Kind, Running> g_running;

    // A healing potion taken: the companions' life is said a moment later (the healing has arrived by then).
    int g_sayHeal = 0;
    std::string g_healName;
    int g_healLeft = 0;

    bool readSlots(SlotState (&out)[kSlots])
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("hud_taskBarCenter");
        if (!d)
        {
            return false;
        }
        for (int k = 0; k < kSlots; ++k)
        {
            out[k] = {};
            Rml::Element* slot = d->GetElementById(std::format("slot-l-{}", k).c_str());
            if (!slot)
            {
                continue;
            }
            out[k].selected = slot->IsPseudoClassSet("selected");
            for (int i = 0; i < slot->GetNumChildren(); ++i)
            {
                Rml::Element* c = slot->GetChild(i);
                if (!c)
                {
                    continue;
                }
                if (c->IsClassSet("stack-count"))
                {
                    const std::string t = Rmlx::text(c, false);
                    const size_t at = t.find_first_of("0123456789");
                    out[k].count = at == std::string::npos ? -1 : std::atoi(t.c_str() + at);
                }
                else if (c->IsClassSet("icon-item"))
                {
                    // "Textures/data/icons/items/002919a.dds": the item type.
                    const std::string src = Rmlx::attr(c, "src");
                    const size_t slash = src.find_last_of('/');
                    out[k].type = static_cast<uint32_t>(std::strtoul(src.c_str() + (slash == std::string::npos ? 0 : slash + 1), nullptr, 10));
                }
            }
        }
        return true;
    }

    void taken(const SlotState& before, int left)
    {
        const Info* info = infoOf(before.type);
        const std::string name = info ? nameOf(*info) : std::string(Lang::tr("Trank", "Potion"));
        LOG("Potions: '{}' (type {}) taken, {} -> {}", name, before.type, before.count, left);
        if (info && info->kind == Heal)
        {
            Minions::rememberLife();
            g_sayHeal = 3;   // about a second
            g_healName = name;
            g_healLeft = left;
            return;
        }
        std::string s = Lang::format(Lang::tr("{} genommen. Noch {}", "{} taken. Left: {}"), name, left);
        if (info)
        {
            if (const double seconds = durationOf(*info); seconds > 0)
            {
                g_running[info->kind] = {name, GetTickCount64() + static_cast<ULONGLONG>(seconds * 1000)};
                const long long n = std::llround(seconds);
                s += ". " + Lang::format(Lang::plural(n, "Wirkt {} Sekunde", "Works for {} second", "Wirkt {} Sekunden",
                    "Works for {} seconds"), n);
            }
        }
        Speech::say(s, false, "potion");
    }

    void check()
    {
        SlotState now[kSlots];
        if (!readSlots(now))
        {
            g_known = false;   // the bar hidden: compare nothing with what was before
            return;
        }
        // With a window open (inventory, trader, a menu) a falling count is a potion sold, dropped or moved.
        const bool world = !Menu::active();
        for (int k = 0; k < kSlots; ++k)
        {
            const SlotState& a = g_slots[k];
            const SlotState& b = now[k];
            if (g_known && a.selected != b.selected && Config::settings.logLevel >= 2)
            {
                LOG("Potions: slot {} (type {}) selected {} -> {}", k, b.type, a.selected, b.selected);
            }
            if (g_known && world && a.count > 0 && b.count >= 0 && b.count < a.count && (b.type == a.type || b.count == 0))
            {
                taken(a, b.count);
            }
            g_slots[k] = b;
        }
        if (!g_known && Config::settings.logLevel >= 2)
        {
            for (int k = 0; k < kSlots; ++k)
            {
                const Info* i = infoOf(now[k].type);
                LOG("Potions: slot {}: type {} '{}' count {}", k, now[k].type, i ? nameOf(*i) : std::string("?"), now[k].count);
            }
        }
        g_known = true;

        if (g_sayHeal > 0 && --g_sayHeal == 0)
        {
            const std::string companions = Minions::lifeAfterPotion();
            Speech::say(companions.empty()
                            ? Lang::format(Lang::tr("{} genommen. Noch {}", "{} taken. Left: {}"), g_healName, g_healLeft)
                            : Lang::format(Lang::tr("{} genommen. {}. Noch {}", "{} taken. {}. Left: {}"), g_healName,
                                  companions, g_healLeft),
                false, "potion");
        }
        const ULONGLONG tick = GetTickCount64();
        for (auto it = g_running.begin(); it != g_running.end();)
        {
            if (tick >= it->second.end)
            {
                LOG("Potions: '{}' is over", it->second.name);
                Speech::say(Lang::format(Lang::tr("{}: Wirkung beendet", "{}: has worn off"), it->second.name), false, "potion");
                it = g_running.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }
}

void Potions::frame()
{
    static int every = 0;
    if (!World::hero())
    {
        g_known = false;
        g_running.clear();
        g_sayHeal = 0;
        return;
    }
    if (Menu::active())
    {
        // A window may sell, drop or move potions; the counts are read afresh once it is closed (else a potion
        // sold just before closing was said as taken).
        g_known = false;
        return;
    }
    if (++every % 20 == 0 && !Hud::quiet())
    {
        check();
    }
}

std::string Potions::status()
{
    std::string s;
    const ULONGLONG tick = GetTickCount64();
    for (const auto& [kind, r] : g_running)
    {
        if (r.end > tick)
        {
            const long long n = static_cast<long long>(std::ceil((r.end - tick) / 1000.0));
            s += Lang::format(Lang::plural(n, "{}, noch {} Sekunde", "{}, still {} second", "{}, noch {} Sekunden",
                "{}, still {} seconds"), r.name, n) + ". ";
        }
    }
    return s;
}
