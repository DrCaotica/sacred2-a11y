#include "combatarts.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "mouse.h"
#include "rml.h"
#include "speech.h"
#include "tooltip.h"
#include "util.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include <format>
#include <string>
#include <vector>

namespace
{
    struct Art
    {
        Rml::Element* el = nullptr;     // div.combat-art
        Rml::Element* icon = nullptr;   // the icon that is shown (learned or not)
        std::string name;
        std::string level;
        bool learned = false;
        std::vector<Rml::Element*> mods;   // 1a, 1b, 2a, 2b, 3a, 3b
    };

    bool g_open = false;
    int g_art = -1;
    int g_mod = -1;        // -1: the art itself
    Tooltip::Watch g_watch;
    std::string g_summary;  // said before the tooltip

    Rml::ElementDocument* doc() { return Rmlx::visibleDocument("ingame_CombatArts"); }

    Rml::Element* byId(const char* id)
    {
        Rml::ElementDocument* d = doc();
        return d ? d->GetElementById(id) : nullptr;
    }

    template <class F>
    void walk(Rml::Element* e, F&& f)
    {
        if (!e || Rmlx::isTextNode(e))
        {
            return;
        }
        f(e);
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            walk(e->GetChild(i), f);
        }
    }

    std::vector<Art> arts()
    {
        std::vector<Art> out;
        Rml::Element* box = byId("combat-arts-container");
        if (!box)
        {
            return out;
        }
        for (int i = 0; i < box->GetNumChildren(false); ++i)
        {
            Rml::Element* ca = box->GetChild(i);
            if (!ca || !ca->IsClassSet("combat-art") || !ca->IsVisible(false))
            {
                continue;
            }
            Art a;
            a.el = ca;
            Rml::Element* mods[6] = {};
            static const char* modClass[6] = {"mod1a", "mod1b", "mod2a", "mod2b", "mod3a", "mod3b"};
            walk(ca, [&](Rml::Element* e) {
                if (e->IsClassSet("combat-art-name"))
                {
                    a.name = Rmlx::text(e);
                }
                else if (e->IsClassSet("combat-art-level"))
                {
                    a.level = Rmlx::text(e);
                }
                else if (e->IsClassSet("combat-art-icon") && e->IsVisible(false))
                {
                    a.icon = e;
                    a.learned = !e->IsClassSet("not-learned");
                }
                else if (e->IsClassSet("node"))
                {
                    for (int k = 0; k < 6; ++k)
                    {
                        if (e->IsClassSet(modClass[k]))
                        {
                            mods[k] = e;
                        }
                    }
                }
            });
            for (Rml::Element* m : mods)
            {
                if (m && m->IsVisible(true))
                {
                    a.mods.push_back(m);
                }
            }
            out.push_back(std::move(a));
        }
        return out;
    }

    std::string aspectText()
    {
        std::string name;
        if (Rml::Element* n = byId("aspect-name"))
        {
            name = Rmlx::text(n);
        }
        std::string have, need;
        if (Rml::Element* c = byId("current-level")) have = Rmlx::text(c);
        if (Rml::Element* c = byId("needed-level")) need = Rmlx::text(c);
        std::string t = std::format("{} {}", Lang::tr("Aspekt", "Aspect"), name);
        if (!need.empty())
        {
            // "0 /" "3": what the game shows beside the aspect.
            if (have.ends_with("/"))
            {
                have.pop_back();
            }
            t += std::format(", {} {} {}", Util::squeeze(have), Lang::tr("von", "of"), need);
        }
        return t;
    }

    void sayTip(const std::string& summary, Rml::Element* target, const std::string& skipName)
    {
        g_summary = summary;
        Speech::say(summary, true, "ca");
        if (!target)
        {
            g_watch.stop();
            return;
        }
        Mouse::moveToElement(target);
        g_watch.start({"combatArts_Tooltip", "caModification_Tooltip"}, [skipName](std::vector<std::string>& lines) {
            // The art's name and level are said already.
            std::erase_if(lines, [&](const std::string& l) {
                return l == skipName || (l.size() <= 3 && l.find_first_not_of("0123456789") == std::string::npos);
            });
        });
    }

    void sayArt()
    {
        const std::vector<Art> list = arts();
        if (list.empty())
        {
            Speech::say(Lang::tr("Keine Kampfkünste", "No combat arts"), true, "ca");
            return;
        }
        const int n = static_cast<int>(list.size());
        g_art = (g_art % n + n) % n;
        const Art& a = list[static_cast<size_t>(g_art)];
        std::string s = a.name;
        if (a.learned)
        {
            s += std::format(", {} {}", Lang::tr("Stufe", "level"), a.level);
        }
        else
        {
            s += Lang::tr(", nicht erlernt", ", not learned");
        }
        if (!a.mods.empty())
        {
            s += std::format(", {} {}", a.mods.size(), Lang::tr("Modifikationen", "modifications"));
        }
        s += std::format(", {} {} {}", g_art + 1, Lang::tr("von", "of"), n);
        sayTip(s, a.icon, a.name);
    }

    void sayMod()
    {
        const std::vector<Art> list = arts();
        if (g_art < 0 || g_art >= static_cast<int>(list.size()))
        {
            return;
        }
        const Art& a = list[static_cast<size_t>(g_art)];
        if (g_mod < 0 || a.mods.empty())
        {
            g_mod = -1;
            sayArt();
            return;
        }
        g_mod = std::min(g_mod, static_cast<int>(a.mods.size()) - 1);
        static const char* tierDe[] = {"erste", "zweite", "dritte"};
        static const char* tierEn[] = {"first", "second", "third"};
        Rml::Element* m = a.mods[static_cast<size_t>(g_mod)];
        const std::string cls = m->GetClassNames();
        const int tier = cls.find("mod2") != std::string::npos ? 1 : cls.find("mod3") != std::string::npos ? 2 : 0;
        const bool upper = cls.find("down") == std::string::npos;
        const std::string s = std::format("{}, {} {}, {}", Lang::tr("Modifikation", "Modification"),
            Lang::german() ? tierDe[tier] : tierEn[tier], Lang::tr("Stufe", "tier"),
            upper ? Lang::tr("oberer Pfad", "upper path") : Lang::tr("unterer Pfad", "lower path"));
        sayTip(s, m, {});
    }

    void switchAspect(int delta)
    {
        int current = 0;
        for (int i = 1; i <= 3; ++i)
        {
            Rml::Element* t = byId(std::format("aspect-tab-{}", i).c_str());
            if (t && t->IsPseudoClassSet("selected"))
            {
                current = i - 1;
            }
        }
        const int next = ((current + delta) % 3 + 3) % 3;
        if (Rml::Element* t = byId(std::format("aspect-tab-{}", next + 1).c_str()))
        {
            t->Click();
        }
        g_art = -1;
        g_mod = -1;
        g_watch.stop();   // the aspect is said once the click took effect (a few frames)
    }
}

bool CombatArts::active()
{
    return g_open;
}

bool CombatArts::sayCurrent()
{
    if (!g_open || g_art < 0)
    {
        return false;
    }
    if (g_mod >= 0)
    {
        sayMod();
    }
    else
    {
        sayArt();
    }
    return true;
}

void CombatArts::frame()
{
    static int aspectSayIn = 0;
    const bool open = doc() != nullptr;
    if (open && !g_open)
    {
        g_art = -1;
        g_mod = -1;
        Speech::say(std::format("{}, {} {}", aspectText(), arts().size(), Lang::tr("Kampfkünste", "combat arts")), false, "ca");
    }
    g_open = open;
    if (!open)
    {
        g_watch.stop();
        return;
    }
    std::string tip;
    if (g_watch.frame(tip) && !tip.empty())
    {
        Speech::say(tip, false, "ca");
    }
    if (aspectSayIn > 0 && --aspectSayIn == 0)
    {
        Speech::say(std::format("{}, {} {}", aspectText(), arts().size(), Lang::tr("Kampfkünste", "combat arts")), true, "ca");
    }
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::pressed(VK_RIGHT) || Keys::pressed(VK_LEFT))
    {
        switchAspect(Keys::pressed(VK_RIGHT) ? 1 : -1);
        aspectSayIn = 4;
    }
    else if (Keys::repeated(VK_DOWN)) { ++g_art; g_mod = -1; sayArt(); }
    else if (Keys::repeated(VK_UP)) { g_art = g_art < 0 ? -1 : g_art - 1; g_mod = -1; sayArt(); }
    else if (Keys::pressed(VK_HOME)) { g_art = 0; g_mod = -1; sayArt(); }
    else if (Keys::pressed(VK_END)) { g_art = -1; g_mod = -1; sayArt(); }
    else if (Keys::pressed(VK_TAB) && g_art >= 0)
    {
        const std::vector<Art> list = arts();
        const int mods = g_art < static_cast<int>(list.size()) ? static_cast<int>(list[static_cast<size_t>(g_art)].mods.size()) : 0;
        // -1 (the art), 0 .. mods-1, around.
        const int span = mods + 1;
        g_mod = ((g_mod + 1 + (Keys::shift() ? -1 : 1)) % span + span) % span - 1;
        sayMod();
    }
    else if (Keys::pressed(VK_RETURN) && g_art >= 0)
    {
        Mouse::click(0);
        LOG("CombatArts: click (art {}, mod {})", g_art, g_mod);
    }
}
