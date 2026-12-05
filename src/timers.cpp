#include "timers.h"
#include "gamedata.h"
#include "potions.h"
#include "bindings.h"
#include "combatarts.h"
#include "cues.h"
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

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <string>
#include <vector>

namespace
{
    // One gauge: where it rests when ready (learned by watching: the value it keeps), whether it moves now, how fast.
    struct Gauge
    {
        float value = -1;
        float rest = -1;          // the ready value, -1 until seen
        bool moving = false;
        float rate = 0;           // value per second (signed), smoothed
        ULONGLONG lastChange = 0;
        ULONGLONG lastTick = 0;
        ULONGLONG firstSeen = 0;
        ULONGLONG movingSince = 0;
    };

    struct Slot
    {
        std::string key;          // "slot1", "buff2", "god"
        std::string name;         // what is on it
        std::string keyName;      // the key that uses it ("1", "G")
        float value = -1;
        int buff = -1;            // a buff slot: 1 switched on, 0 off (Sacred 2's buffs last until switched off)
    };

    std::map<std::string, Gauge> g_gauges;

    float gaugeValue(Rml::Element* progress)
    {
        const std::string v = Rmlx::attr(progress, "value");
        return v.empty() ? -1.0f : static_cast<float>(std::atof(v.c_str()));
    }

    std::string spriteIn(Rml::Element* e)
    {
        for (int i = 0; e && i < e->GetNumChildren(false); ++i)
        {
            Rml::Element* c = e->GetChild(i);
            if (c && !Rmlx::isTextNode(c) && (c->IsClassSet("icon") || c->IsClassSet("icon-buff")))
            {
                return Rmlx::attr(c, "sprite");
            }
        }
        return {};
    }

    Rml::Element* gaugeIn(Rml::Element* e)
    {
        Rml::Element* found = nullptr;
        std::vector<Rml::Element*> stack{e};
        while (!stack.empty() && !found)
        {
            Rml::Element* x = stack.back();
            stack.pop_back();
            if (!x || Rmlx::isTextNode(x))
            {
                continue;
            }
            if (x->GetTagName() == "progress")
            {
                found = x;
                break;
            }
            for (int i = 0; i < x->GetNumChildren(false); ++i)
            {
                stack.push_back(x->GetChild(i));
            }
        }
        return found;
    }

    std::vector<Slot> slots()
    {
        std::vector<Slot> out;
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_taskBarActionSlots"))
        {
            for (int k = 0; k < 5; ++k)
            {
                Rml::Element* b = d->GetElementById(std::format("slot-{}", k).c_str());
                if (!b || !b->IsClassSet("hudSlotCA"))
                {
                    break;   // the weapon bar
                }
                Rml::Element* icon = nullptr;
                for (int i = 0; i < b->GetNumChildren(false); ++i)
                {
                    Rml::Element* c = b->GetChild(i);
                    if (c && !Rmlx::isTextNode(c) && c->IsClassSet("icon-combatart"))
                    {
                        icon = c;
                    }
                }
                if (!icon || b->IsPseudoClassSet("disabled"))
                {
                    continue;
                }
                Rml::Element* g = gaugeIn(icon);
                out.push_back({std::format("slot{}", k), CombatArts::nameOfSprite(Rmlx::attr(icon, "sprite")),
                    Bindings::keyOf(std::format("binding_spell_{}", k + 1)), g ? gaugeValue(g) : -1.0f});
            }
        }
        if (Rml::ElementDocument* d = Rmlx::visibleDocument("hud_taskBarCenter"))
        {
            for (int k = 0; k < 3; ++k)
            {
                Rml::Element* b = d->GetElementById(std::format("slot-r-{}", k).c_str());
                if (!b || b->IsPseudoClassSet("disabled"))
                {
                    continue;
                }
                const std::string sprite = spriteIn(b);
                if (sprite.empty())
                {
                    continue;
                }
                Rml::Element* g = gaugeIn(b);
                // The buff slot's key (or a click) switches the buff on and off; on, the slot is :selected (checked in
                // the game: Kampfhaltung on raised Schlaghagel's damage and its regeneration time).
                out.push_back({std::format("buff{}", k), CombatArts::nameOfSprite(sprite),
                    Bindings::keyOf(std::format("binding_buff_{}", k + 1)), g ? gaugeValue(g) : -1.0f,
                    b->IsPseudoClassSet("selected") ? 1 : 0});
            }
            if (Rml::Element* g = d->GetElementById("god-spell-gauge"))
            {
                // Named as the game's tooltip names the gift of the hero's god ("gott_krieg_kriegsrausch": "Kuans
                // Atem"); without its picture the game's word for all of them (text 21166262, "Göttliche Gabe").
                const std::string sprite = spriteIn(d->GetElementById("god-spell"));
                std::string name = sprite.empty() ? std::string() : CombatArts::nameOfSprite(sprite);
                if (name.empty() || name == sprite)
                {
                    name = GameData::text(21166262u);
                }
                if (name.empty())
                {
                    name = Lang::tr("Göttliche Gabe", "Divine gift");
                }
                out.push_back({"god", name, Bindings::keyOf("binding_godspell"), gaugeValue(g)});
            }
        }
        return out;
    }

    // Seconds left, or -1 when unknown.
    double secondsLeft(const Gauge& g)
    {
        if (!g.moving || std::abs(g.rate) < 1e-4f)
        {
            return -1;
        }
        const double left = (g.rest - g.value) / g.rate;
        return left > 0 ? left : -1;
    }

    void update(const Slot& s, ULONGLONG now)
    {
        if (s.value < 0)
        {
            return;
        }
        Gauge& g = g_gauges[s.key];
        if (!g.firstSeen)
        {
            g.firstSeen = now;
            g.lastChange = now;
        }
        const float before = g.value;
        if (g.lastTick && std::abs(s.value - before) > 1e-5f)
        {
            const float dt = static_cast<float>(now - g.lastTick) / 1000.0f;
            if (dt > 0)
            {
                const float r = (s.value - before) / dt;
                g.rate = g.moving && g.rate != 0 ? g.rate * 0.7f + r * 0.3f : r;
            }
            g.lastChange = now;
            if (!g.moving && g.rest >= 0 && std::abs(s.value - g.rest) > 0.01f)
            {
                g.moving = true;
                g.movingSince = now;
            }
        }
        g.value = s.value;
        g.lastTick = now;
        // The rest value: where it stays still for a moment at either end. A gauge that stands still at an end for
        // longer than any recharge step is at rest (a jump while the game loaded is no recharge).
        const bool atEnd = s.value <= 0.001f || s.value >= 0.999f;
        if (g.rest < 0 && now - g.lastChange > 1500 && atEnd)
        {
            g.rest = s.value;
        }
        if (g.moving && atEnd && now - g.lastChange > 3000 && std::abs(s.value - g.rest) >= 0.005f)
        {
            LOG("Timers: {} rests at {:.2f}, not {:.2f}", s.name, s.value, g.rest);
            g.rest = s.value;
            g.moving = false;
            g.rate = 0;
        }
        if (g.moving && g.rest >= 0 && std::abs(s.value - g.rest) < 0.005f)
        {
            g.moving = false;
            g.rate = 0;
            // A real recharge lasts; a gauge that only twitched (equipment changed) says nothing.
            if (!Hud::quiet() && now - g.movingSince > 1000)
            {
                Cues::play(Cues::Kind::Ready);
                Speech::say(Lang::format(Lang::tr("{} bereit", "{} ready"), s.name), false, "ready");
            }
            LOG("Timers: {} ready", s.name);
        }
    }

    // A gauge of the hero portrait (hud_characterDetails) as a share 0..1: the game draws share * 0.8 + 0.1 (found in
    // its HUD code; full health = 0.9, an empty shield = 0.1). -1 when not shown.
    float portraitShare(const char* id)
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("hud_characterDetails");
        Rml::Element* g = d ? d->GetElementById(id) : nullptr;
        const float v = g ? gaugeValue(g) : -1.0f;
        return v < 0 ? -1.0f : std::clamp((v - 0.1f) / 0.8f, 0.0f, 1.0f);
    }

    // "65 Prozent".
    std::string percentText(double share)
    {
        const long long n = std::llround(share * 100);
        return Lang::format(Lang::plural(n, "{} Prozent", "{} percent", "{} Prozent", "{} percent"), n);
    }

    // "Gesundheit 120 von 186, 65 Prozent", the shield when there is one. Sacred 2 has no mana: combat arts only
    // recharge.
    std::string healthText()
    {
        const float share = portraitShare("health-gauge");
        float now = 0;
        std::string t;
        if (World::heroHealth(now) && now >= 0)
        {
            const double cur = std::ceil(now);
            if (share > 0.01f)
            {
                const double max = std::round(now / share);
                t = std::format("{}, {}", Lang::format(Lang::tr("Gesundheit {:.0f} von {:.0f}", "Health {:.0f} of {:.0f}"), cur, std::max(max, cur)),
                    percentText(share));
            }
            else
            {
                t = Lang::format(Lang::tr("Gesundheit {:.0f}", "Health {:.0f}"), cur);
            }
        }
        else if (share >= 0)
        {
            t = Lang::format(Lang::tr("Gesundheit {}", "Health {}"), percentText(share));
        }
        const float shield = portraitShare("shield-gauge");
        if (shield > 0.005f)
        {
            t += std::format("{}{}", t.empty() ? "" : ", ", Lang::format(Lang::tr("Schild {}", "Shield {}"), percentText(shield)));
        }
        return t.empty() ? t : t + ". ";
    }

    void sayAll()
    {
        const std::string health = healthText();
        std::vector<std::string> recharging;
        std::vector<std::string> ready;
        std::vector<std::string> on;
        std::vector<std::string> off;
        for (const Slot& s : slots())
        {
            if (s.buff >= 0)
            {
                (s.buff ? on : off).push_back(s.name);
                continue;
            }
            const auto it = g_gauges.find(s.key);
            if (it != g_gauges.end() && it->second.moving)
            {
                const double left = secondsLeft(it->second);
                const long long seconds = static_cast<long long>(std::ceil(left));
                recharging.push_back(left > 0 ? Lang::format(Lang::plural(seconds, "{} {} Sekunde", "{} {} second", "{} {} Sekunden",
                                                    "{} {} seconds"), s.name, seconds)
                                              : s.name);
            }
            else
            {
                ready.push_back(s.name);
            }
        }
        std::string buffs;
        if (!on.empty())
        {
            buffs += Lang::tr("Buff an: ", "Buff on: ");
            for (size_t i = 0; i < on.size(); ++i)
            {
                buffs += (i ? ", " : "") + on[i];
            }
            buffs += ". ";
        }
        if (!off.empty())
        {
            buffs += Lang::tr("Buff aus: ", "Buff off: ");
            for (size_t i = 0; i < off.size(); ++i)
            {
                buffs += (i ? ", " : "") + off[i];
            }
            buffs += ". ";
        }
        buffs += Potions::status();   // potions still working, with the time left
        if (recharging.empty() && ready.empty())
        {
            Speech::say(health + buffs + Lang::tr("Keine Kampfkünste auf den Plätzen", "No combat arts on the slots"), true, "timers");
            return;
        }
        std::string t = health + buffs;
        if (!recharging.empty())
        {
            t += Lang::tr("Lädt: ", "Recharging: ");   // after the health and the buffs
            for (size_t i = 0; i < recharging.size(); ++i)
            {
                t += (i ? ", " : "") + recharging[i];
            }
            t += ". ";
        }
        if (!ready.empty())
        {
            t += Lang::tr("Bereit: ", "Ready: ");
            for (size_t i = 0; i < ready.size(); ++i)
            {
                t += (i ? ", " : "") + ready[i];
            }
        }
        Speech::say(t, true, "timers");
    }
}

void Timers::sayStatus()
{
    sayAll();
}

void Timers::frame()
{
    static std::map<std::string, std::pair<std::string, int>> buffs;   // slot -> the buff on it, on/off
    if (!World::hero())
    {
        g_gauges.clear();
        buffs.clear();
        return;
    }
    const ULONGLONG now = GetTickCount64();
    for (const Slot& s : slots())
    {
        update(s, now);
        if (s.buff < 0)
        {
            continue;
        }
        auto it = buffs.find(s.key);
        if (it != buffs.end() && it->second.first == s.name && it->second.second != s.buff && !Hud::quiet())
        {
            LOG("Timers: buff {} {}", s.name, s.buff ? "on" : "off");
            Speech::say(Lang::format(s.buff ? Lang::tr("{} an", "{} on") : Lang::tr("{} aus", "{} off"), s.name), true, "buff");
        }
        buffs[s.key] = {s.name, s.buff};
    }
    if (Keys::pressed('B') && Keys::gameHasFocus() && !Keys::ctrl() && !Keys::alt() && !Keys::shift() && !Menu::active())
    {
        sayAll();
    }
}
