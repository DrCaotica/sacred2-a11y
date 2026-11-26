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

#include "bindings.h"

#include <format>
#include <map>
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

    // Left / Right go through the three aspects, then the combos, then the quick slots.
    enum Page { Arts, Combos, Slots };

    struct Target
    {
        Rml::Element* el = nullptr;
        std::string text;
        bool tip = true;    // the game shows a tooltip for it (not for a locked or empty slot)
    };

    bool g_open = false;
    Page g_page = Arts;
    int g_art = -1;
    int g_mod = -1;        // -1: the art itself
    int g_item = -1;       // on the combos and slots pages
    Tooltip::Watch g_watch;
    std::string g_summary;  // said before the tooltip
    std::map<std::string, std::string> g_spriteNames;   // icon sprite -> the art's name (all aspects seen)
    std::string g_carried;                              // the sprite of the art at the pointer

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
            if (a.icon && !a.name.empty())
            {
                g_spriteNames[Rmlx::attr(a.icon, "sprite")] = a.name;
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

    // ---- Combos and quick slots ---------------------------------------------------------------------------------

    std::string artName(const std::string& sprite)
    {
        const auto it = g_spriteNames.find(sprite);
        return it != g_spriteNames.end() ? it->second : sprite;
    }

    Rml::Element* firstWithClass(Rml::Element* e, const char* cls)
    {
        Rml::Element* found = nullptr;
        walk(e, [&](Rml::Element* c) {
            if (!found && c->IsClassSet(cls))
            {
                found = c;
            }
        });
        return found;
    }

    // The sprite of an art icon inside `e` ("" when it holds none).
    std::string spriteIn(Rml::Element* e, const char* iconClass)
    {
        Rml::Element* icon = firstWithClass(e, iconClass);
        return icon && icon->IsVisible(true) ? Rmlx::attr(icon, "sprite") : std::string();
    }

    std::vector<Target> comboTargets()
    {
        std::vector<Target> out;
        Rml::Element* edit = byId("combo-edit-panel");
        if (edit && edit->IsVisible(true))
        {
            Rml::Element* title = byId("combo-edit-title");
            const std::string name = title ? Util::squeeze(Rmlx::text(title)) : std::string();
            for (int k = 1; k <= 4; ++k)
            {
                Rml::Element* b = byId(std::format("combo-edit-button-{}", k).c_str());
                if (!b || !b->IsVisible(true))
                {
                    continue;
                }
                std::string t = std::format("{}, {} {}", name, Lang::tr("Platz", "slot"), k);
                bool tip = false;
                if (b->IsPseudoClassSet("disabled"))
                {
                    t += Lang::tr(", gesperrt", ", locked");
                }
                else
                {
                    const std::string sprite = spriteIn(b, "combo-combat-art-icon");
                    t += sprite.empty() ? Lang::tr(", leer", ", empty") : ", " + artName(sprite);
                    tip = !sprite.empty();
                }
                out.push_back({b, t, tip});
            }
        }
        for (int k = 1; k <= 4; ++k)
        {
            if (Rml::Element* b = byId(std::format("combo-button-{}", k).c_str()))
            {
                out.push_back({b, std::format("{} {}", Lang::tr("Kombo", "Combo"), k)});
            }
        }
        return out;
    }

    std::string keyText(const char* action)
    {
        const std::string k = Bindings::keyOf(action);
        return k.empty() ? std::string() : std::format(", {} {}", Lang::tr("Taste", "key"), k);
    }

    // One quick slot: its number, key, what lies on it; "passt" while an art is carried that it takes.
    Target slotTarget(Rml::Element* b, const std::string& label, const char* action)
    {
        std::string t = label + keyText(action);
        if (b->IsPseudoClassSet("disabled"))
        {
            t += Lang::tr(", gesperrt", ", locked");
            return {b, t, false};
        }
        else
        {
            std::string sprite = spriteIn(b, "icon-combatart");
            if (sprite.empty())
            {
                sprite = spriteIn(b, "icon-buff");   // a buff slot: img.icon-buff sprite="se_co_kampfhaltung"
            }
            if (sprite.empty())
            {
                sprite = spriteIn(b, "icon");
            }
            t += sprite.empty() ? Lang::tr(", leer", ", empty") : ", " + artName(sprite);
            if (!g_carried.empty() && b->IsClassSet("usable"))
            {
                t += Lang::tr(", passt", ", fits");
            }
            return {b, t, !sprite.empty()};
        }
    }

    std::vector<Target> slotTargets()
    {
        std::vector<Target> out;
        for (Rml::ElementDocument* d : Rmlx::visibleDocuments("hud_taskBarActionSlots"))
        {
            for (int k = 0; k < 5; ++k)
            {
                Rml::Element* b = d->GetElementById(std::format("slot-{}", k).c_str());
                if (!b || !b->IsClassSet("hudSlotCA"))
                {
                    break;   // the weapon bar
                }
                const std::string action = std::format("binding_spell_{}", k + 1);
                out.push_back(slotTarget(b, std::format("{} {}", Lang::tr("Schnellplatz", "Quick slot"), k + 1), action.c_str()));
            }
        }
        if (Rml::ElementDocument* d = Rmlx::visibleDocument("hud_taskBarCenter"))
        {
            for (int k = 0; k < 3; ++k)
            {
                if (Rml::Element* b = d->GetElementById(std::format("slot-r-{}", k).c_str()))
                {
                    const std::string action = std::format("binding_buff_{}", k + 1);
                    out.push_back(slotTarget(b, std::format("{} {}", Lang::tr("Buff-Platz", "Buff slot"), k + 1), action.c_str()));
                }
            }
        }
        return out;
    }

    std::vector<Target> targets()
    {
        return g_page == Combos ? comboTargets() : slotTargets();
    }

    void sayTarget()
    {
        const std::vector<Target> list = targets();
        if (list.empty())
        {
            Speech::say(Lang::tr("Nichts da", "Nothing there"), true, "ca");
            return;
        }
        const int n = static_cast<int>(list.size());
        g_item = (g_item % n + n) % n;
        const Target& t = list[static_cast<size_t>(g_item)];
        sayTip(std::format("{}, {} {} {}", t.text, g_item + 1, Lang::tr("von", "of"), n), t.el, {});
        if (!t.tip)
        {
            g_watch.stop();   // a tooltip still shown would be an earlier one's
            return;
        }
        // An art's level ("1") and a name said already are left out.
        const std::string said = t.text;
        g_watch.start({"combatArts_Tooltip", "combo_Tooltip"}, [said](std::vector<std::string>& lines) {
            std::erase_if(lines, [&](const std::string& l) {
                return (l.size() <= 3 && l.find_first_not_of("0123456789") == std::string::npos) ||
                       (l.size() > 3 && said.find(l) != std::string::npos);
            });
        });
    }

    void sayPage()
    {
        g_item = -1;
        g_watch.stop();
        if (g_page == Combos)
        {
            const bool editing = byId("combo-edit-panel") && byId("combo-edit-panel")->IsVisible(true);
            Speech::say(editing ? Lang::tr("Kombos, Bearbeitung offen", "Combos, editing") : Lang::tr("Kombos", "Combos"), true, "ca");
        }
        else
        {
            Speech::say(std::format("{}, {} {}", Lang::tr("Schnellplätze", "Quick slots"), slotTargets().size(), Lang::tr("Plätze", "slots")), true, "ca");
        }
    }

    // What hangs at the pointer (an art picked up with a click), said when it changes.
    void watchCarried()
    {
        Rml::ElementDocument* d = Rmlx::visibleDocument("mouse_Inventory");
        Rml::Element* item = d ? d->GetElementById("mouse-item") : nullptr;
        std::string sprite;
        if (item && item->IsVisible(true))
        {
            sprite = spriteIn(item, "item-icon");
        }
        if (sprite == g_carried)
        {
            return;
        }
        if (!sprite.empty())
        {
            Speech::say(std::format("{}: {}", Lang::tr("Aufgenommen", "Taken"), artName(sprite)), true, "ca");
        }
        else
        {
            Speech::say(std::format("{}: {}", Lang::tr("Abgelegt", "Put down"), artName(g_carried)), true, "ca");
        }
        LOG("CombatArts: carried '{}' -> '{}'", g_carried, sprite);
        g_carried = sprite;
    }

    int currentAspect()
    {
        for (int i = 1; i <= 3; ++i)
        {
            Rml::Element* t = byId(std::format("aspect-tab-{}", i).c_str());
            if (t && t->IsPseudoClassSet("selected"))
            {
                return i - 1;
            }
        }
        return 0;
    }
}

bool CombatArts::active()
{
    return g_open;
}

bool CombatArts::sayCurrent()
{
    if (!g_open)
    {
        return false;
    }
    if (g_page != Arts)
    {
        if (g_item < 0)
        {
            sayPage();
        }
        else
        {
            sayTarget();
        }
        return true;
    }
    if (g_art < 0)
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
    static int targetSayIn = 0;
    const bool open = doc() != nullptr;
    if (open && !g_open)
    {
        g_page = Arts;
        g_art = -1;
        g_mod = -1;
        g_item = -1;
        g_carried.clear();
        Speech::say(std::format("{}, {} {}", aspectText(), arts().size(), Lang::tr("Kampfkünste", "combat arts")), false, "ca");
    }
    g_open = open;
    if (!open)
    {
        g_watch.stop();
        aspectSayIn = 0;
        targetSayIn = 0;
        return;
    }
    watchCarried();
    std::string tip;
    if (g_watch.frame(tip) && !tip.empty())
    {
        Speech::say(tip, false, "ca");
    }
    if (aspectSayIn > 0 && --aspectSayIn == 0)
    {
        Speech::say(std::format("{}, {} {}", aspectText(), arts().size(), Lang::tr("Kampfkünste", "combat arts")), true, "ca");
    }
    if (targetSayIn > 0 && --targetSayIn == 0)
    {
        if (g_page == Combos)
        {
            sayPage();   // the edit panel opened or closed: the list changed
        }
        else if (g_page == Slots)
        {
            sayTarget();
        }
    }
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::pressed(VK_RIGHT) || Keys::pressed(VK_LEFT))
    {
        // The three aspects, the combos, the quick slots, around.
        const int d = Keys::pressed(VK_RIGHT) ? 1 : -1;
        const int pos = g_page == Arts ? currentAspect() : g_page == Combos ? 3 : 4;
        const int next = ((pos + d) % 5 + 5) % 5;
        if (next < 3)
        {
            g_page = Arts;
            if (Rml::Element* t = byId(std::format("aspect-tab-{}", next + 1).c_str()))
            {
                t->Click();
            }
            g_art = -1;
            g_mod = -1;
            g_watch.stop();
            aspectSayIn = 4;   // once the click took effect
        }
        else
        {
            g_page = next == 3 ? Combos : Slots;
            sayPage();
        }
        return;
    }
    if (g_page != Arts)
    {
        const int n = static_cast<int>(targets().size());
        if (Keys::repeated(VK_DOWN)) { ++g_item; sayTarget(); }
        else if (Keys::repeated(VK_UP)) { g_item = g_item <= 0 ? n - 1 : g_item - 1; sayTarget(); }
        else if (Keys::pressed(VK_HOME)) { g_item = 0; sayTarget(); }
        else if (Keys::pressed(VK_END)) { g_item = n - 1; sayTarget(); }
        else if (Keys::pressed(VK_RETURN) && g_item >= 0)
        {
            Mouse::click(0);
            targetSayIn = 10;
            LOG("CombatArts: click ({} {})", g_page == Combos ? "combo item" : "slot", g_item);
        }
        return;
    }
    if (Keys::repeated(VK_DOWN)) { ++g_art; g_mod = -1; sayArt(); }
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

std::string CombatArts::nameOfSprite(const std::string& sprite)
{
    if (const auto it = g_spriteNames.find(sprite); it != g_spriteNames.end())
    {
        return it->second;
    }
    // "se_co_schlaghagel": after class and aspect, capitalised (the sprites carry the German names).
    size_t from = sprite.find('_');
    from = from == std::string::npos ? 0 : sprite.find('_', from + 1);
    std::string n = sprite.substr(from == std::string::npos ? 0 : from + 1);
    std::replace(n.begin(), n.end(), '_', ' ');
    if (!n.empty())
    {
        n[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(n[0])));
    }
    return n;
}
