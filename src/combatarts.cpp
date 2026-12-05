#include "combatarts.h"
#include "gamedata.h"
#include "skillnames.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "mouse.h"
#include "rml.h"
#include "speech.h"
#include "tooltip.h"
#include "util.h"
#include "world.h"

#include <windows.h>
#include <RmlUi/Core.h>

#include "bindings.h"

#include <cctype>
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
                const std::string sprite = Rmlx::attr(a.icon, "sprite");
                if (!g_spriteNames.contains(sprite))
                {
                    if (const std::string tables = CombatArts::nameOfSprite(sprite); tables != a.name)
                    {
                        LOG("CombatArts: '{}' is '{}' in the window, '{}' from the tables", sprite, a.name, tables);
                    }
                }
                g_spriteNames[sprite] = a.name;
                // Kept over a new start, per language: the Dryad's and the Dragon Mage's arts have no text key
                // the mod knows.
                SkillNames::learn("ca|" + sprite, a.name);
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
        std::string t = Lang::format(Lang::tr("Aspekt {}", "Aspect {}"), name);
        if (!need.empty())
        {
            // "0 /" "3": what the game shows beside the aspect.
            if (have.ends_with("/"))
            {
                have.pop_back();
            }
            t += ", " + Lang::format(Lang::tr("{} von {}", "{} of {}"), Util::squeeze(have), need);
        }
        return t;
    }

    // The aspect and how many arts it has: "Aspekt Kampf, 0 von 3, 12 Kampfkünste".
    std::string artsText()
    {
        const size_t n = arts().size();
        return std::format("{}, {}", aspectText(),
            Lang::format(Lang::plural(static_cast<long long>(n), "{} Kampfkunst", "{} combat art", "{} Kampfkünste", "{} combat arts"), n));
    }

    bool g_interrupt = true;   // false for the first thing said after the window opened (its name is being said)

    void sayTip(const std::string& summary, Rml::Element* target, const std::string& skipName)
    {
        g_summary = summary;
        Speech::say(summary, g_interrupt, "ca");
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
            s += Lang::format(Lang::tr(", Stufe {}", ", level {}"), a.level);
        }
        else
        {
            s += Lang::tr(", nicht erlernt", ", not learned");
        }
        if (!a.mods.empty())
        {
            s += Lang::format(Lang::plural(static_cast<long long>(a.mods.size()), ", {} Modifikation", ", {} modification", ", {} Modifikationen",
                ", {} modifications"), a.mods.size());
        }
        s += ", " + Lang::format(Lang::tr("{} von {}", "{} of {}"), g_art + 1, n);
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
        Rml::Element* m = a.mods[static_cast<size_t>(g_mod)];
        const std::string cls = m->GetClassNames();
        const int tier = cls.find("mod2") != std::string::npos ? 1 : cls.find("mod3") != std::string::npos ? 2 : 0;
        const bool upper = cls.find("down") == std::string::npos;
        const char* fmt = nullptr;
        switch (tier)
        {
        case 1: fmt = Lang::tr("Modifikation, zweite Stufe, {}", "Modification, second tier, {}"); break;
        case 2: fmt = Lang::tr("Modifikation, dritte Stufe, {}", "Modification, third tier, {}"); break;
        default: fmt = Lang::tr("Modifikation, erste Stufe, {}", "Modification, first tier, {}"); break;
        }
        const std::string s = Lang::format(fmt, upper ? Lang::tr("oberer Pfad", "upper path") : Lang::tr("unterer Pfad", "lower path"));
        sayTip(s, m, {});
    }

    // ---- Combos and quick slots ---------------------------------------------------------------------------------

    std::string artName(const std::string& sprite)
    {
        return CombatArts::nameOfSprite(sprite);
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
                std::string t = Lang::format(Lang::tr("{}, Platz {}", "{}, slot {}"), name, k);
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
                out.push_back({b, Lang::format(Lang::tr("Kombo {}", "Combo {}"), k)});
            }
        }
        return out;
    }

    std::string keyText(const char* action)
    {
        const std::string k = Bindings::keyOf(action);
        return k.empty() ? std::string() : Lang::format(Lang::tr(", Taste {}", ", key {}"), k);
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
                out.push_back(slotTarget(b, Lang::format(Lang::tr("Schnellplatz {}", "Quick slot {}"), k + 1), action.c_str()));
            }
        }
        if (Rml::ElementDocument* d = Rmlx::visibleDocument("hud_taskBarCenter"))
        {
            for (int k = 0; k < 3; ++k)
            {
                if (Rml::Element* b = d->GetElementById(std::format("slot-r-{}", k).c_str()))
                {
                    const std::string action = std::format("binding_buff_{}", k + 1);
                    out.push_back(slotTarget(b, Lang::format(Lang::tr("Buff-Platz {}", "Buff slot {}"), k + 1), action.c_str()));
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
        sayTip(std::format("{}, {}", t.text, Lang::format(Lang::tr("{} von {}", "{} of {}"), g_item + 1, n)), t.el, {});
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
            const size_t slots = slotTargets().size();
            Speech::say(Lang::format(Lang::plural(static_cast<long long>(slots), "Schnellplätze, {} Platz", "Quick slots, {} slot",
                "Schnellplätze, {} Plätze", "Quick slots, {} slots"), slots), true, "ca");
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
            Speech::say(Lang::format(Lang::tr("Aufgenommen: {}", "Taken: {}"), artName(sprite)), true, "ca");
        }
        else
        {
            Speech::say(Lang::format(Lang::tr("Abgelegt: {}", "Put down: {}"), artName(g_carried)), true, "ca");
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

    // ---- With the gamepad -----------------------------------------------------------------------------------
    //
    // The game has a selection of its own then, moved with the D-pad: over the combos (and an open combo's places),
    // the arts of the aspect with their modifications, and the quick slots below. It marks the chosen element with
    // :hover and shows its tooltip (none for a quick slot). L2 / R2 change the aspect, Cross picks an art up and
    // puts it down, and opens a combo. The mod says what the game chose.
    Rml::Element* g_padEl = nullptr;
    std::string g_padKey;
    int g_padStable = 0;
    std::string g_padSaid;
    int g_padAspect = -1;
    int g_aspectSayIn = 0;
    bool g_padEditing = false;

    bool hovered(Rml::Element* e)
    {
        bool found = false;
        walk(e, [&](Rml::Element* c) { found = found || c->IsPseudoClassSet("hover"); });
        return found;
    }

    void padFollow()
    {
        const int aspect = currentAspect();
        if (g_padAspect >= 0 && aspect != g_padAspect)
        {
            g_aspectSayIn = 4;   // once the arts are the new aspect's
            g_padSaid.clear();
        }
        g_padAspect = aspect;
        if (g_aspectSayIn > 0)
        {
            return;
        }
        // Cross on a combo opens its places (to the left of the combos); the selection stays where it is.
        Rml::Element* panel = byId("combo-edit-panel");
        const bool editing = panel && panel->IsVisible(true);
        if (editing != g_padEditing)
        {
            g_padEditing = editing;
            Rml::Element* title = byId("combo-edit-title");
            const std::string name = title ? Util::squeeze(Rmlx::text(title)) : std::string();
            Speech::say(editing ? Lang::format(Lang::tr("{}: Plätze offen, links von den Kombos", "{}: slots open, left of the combos"), name)
                                : std::string(Lang::tr("Plätze der Kombo geschlossen", "the combo's slots closed")), true, "ca");
        }
        Page page = Arts;
        int art = -1, mod = -1, item = -1;
        Rml::Element* el = nullptr;
        std::string key;
        const std::vector<Art> list = arts();
        for (size_t i = 0; i < list.size() && !el; ++i)
        {
            const Art& a = list[i];
            for (size_t k = 0; k < a.mods.size() && !el; ++k)
            {
                if (hovered(a.mods[k]))
                {
                    el = a.mods[k];
                    art = static_cast<int>(i);
                    mod = static_cast<int>(k);
                    key = std::format("{} mod {} {}", a.name, k, el->GetClassNames());
                }
            }
            if (!el && a.icon && hovered(a.icon))
            {
                el = a.icon;
                art = static_cast<int>(i);
                key = std::format("{} {} {} {}", a.name, a.level, a.learned, a.mods.size());
            }
        }
        if (!el)
        {
            const std::vector<Target> combos = comboTargets();
            for (size_t i = 0; i < combos.size() && !el; ++i)
            {
                if (combos[i].el && hovered(combos[i].el))
                {
                    el = combos[i].el;
                    page = Combos;
                    item = static_cast<int>(i);
                    key = combos[i].text;
                }
            }
        }
        if (!el)
        {
            const std::vector<Target> slots = slotTargets();
            for (size_t i = 0; i < slots.size() && !el; ++i)
            {
                if (slots[i].el && hovered(slots[i].el))
                {
                    el = slots[i].el;
                    page = Slots;
                    item = static_cast<int>(i);
                    key = slots[i].text;
                }
            }
        }
        if (!el)
        {
            g_padEl = nullptr;
            g_padStable = 0;
            return;
        }
        key = std::format("{} {}", static_cast<const void*>(el), key);
        g_padStable = el == g_padEl && key == g_padKey ? g_padStable + 1 : 0;
        g_padEl = el;
        g_padKey = key;
        if (g_padStable != 2 || key == g_padSaid)
        {
            return;
        }
        g_interrupt = !g_padSaid.empty();
        g_padSaid = key;
        g_page = page;
        g_art = art;
        g_mod = mod;
        g_item = item;
        if (page != Arts)
        {
            sayTarget();
        }
        else if (mod >= 0)
        {
            sayMod();
        }
        else
        {
            sayArt();
        }
        g_interrupt = true;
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
    int& aspectSayIn = g_aspectSayIn;
    static int targetSayIn = 0;
    const bool open = doc() != nullptr;
    if (open && !g_open)
    {
        g_page = Arts;
        g_art = -1;
        g_mod = -1;
        g_item = -1;
        g_carried.clear();
        g_padSaid.clear();
        g_padEl = nullptr;
        g_padAspect = -1;
        g_padEditing = false;
        Speech::say(artsText(), false, "ca");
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
        Speech::say(artsText(), true, "ca");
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
    if (World::inputDevice() == 1)
    {
        padFollow();   // the game's own selection; the keys below are the keyboard's
        return;
    }
    g_padAspect = -1;
    g_padSaid.clear();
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
    // The game's texts, in the language of its texts. First the name the game's own tooltip uses: the text whose key
    // is the hash (h = h * 113 + byte) of "UI_TT_" + the picture's name in capitals + "_NAME" (sacred2.exe builds it
    // from these pieces; "UI_TT_MOUNT_SPRUNG_NAME" stands there whole). It names every art of all seven classes, the
    // Dragon Mage's forms, the buffs ("UI_TT_TW_CC_KAMPFAURA_BUFF_NAME" "Battle Aura", not "Combat Alert") and the
    // horse's arts (checked against all 183 pictures of spells.rcss, 5.12.2026). The divine gifts have it per god:
    // "gott_krieg_kriegsrausch" is "UI_TT_KUAN_NAME", "Kuans Atem", as a title in markup. Then the art's rune
    // ("rune_dr_nm_rindenhaut", blueprint 1485): the item's name, for the Dragon Mage at times not the art's ("Magic
    // Wall" for "Magic Barrier"). Then "<NAME>_NAME" ("SK_HC_RAMMSTOSS_NAME" "Ram Burst"; the window says "Ruinous
    // Onslaught" like UI_TT). The pictures' forms ("_small", "_buff") are one art; two pictures are spelt otherwise
    // ("dr_hu_projektilfocus", "dm_form_drng_feuerball").
    auto key = [](const std::string& s) {
        uint32_t h = 0;
        for (char c : s)
        {
            h = h * 113u + static_cast<uint8_t>(std::toupper(static_cast<unsigned char>(c)));
        }
        return h;
    };
    auto plain = [](const std::string& t) {
        std::string out;
        bool tag = false;
        for (char c : t)
        {
            if (c == '<')
            {
                tag = true;
            }
            else if (c == '>')
            {
                tag = false;
            }
            else if (!tag)
            {
                out += c;
            }
        }
        return out;
    };
    if (sprite.starts_with("gott_"))
    {
        static const std::pair<const char*, const char*> kGods[] = {
            {"licht", "LUMEN"}, {"chaos", "KER"}, {"krieg", "KUAN"}, {"natur", "KYBELE"}, {"philosophie", "FORENS"}, {"wissen", "TESTA"}};
        const std::string area = sprite.substr(5, sprite.find('_', 5) - 5);
        for (const auto& [word, god] : kGods)
        {
            if (area == word)
            {
                if (std::string t = plain(GameData::text(key(std::string("UI_TT_") + god + "_NAME"))); !t.empty())
                {
                    return t;
                }
            }
        }
    }
    std::string base = sprite;
    if (base.ends_with("focus"))
    {
        base.replace(base.size() - 5, 5, "fokus");
    }
    if (const size_t p = base.find("_drng_"); p != std::string::npos)
    {
        base.replace(p, 6, "_drgn_");
    }
    for (int pass = 0; pass < 3 && !base.empty(); ++pass)
    {
        if (std::string t = plain(GameData::text(key("ui_tt_" + base + "_name"))); !t.empty())
        {
            return t;
        }
        uint32_t rune = GameData::blueprintId("rune_" + base);
        if (!rune && base.ends_with("fokus"))
        {
            rune = GameData::blueprintId("rune_" + base.substr(0, base.size() - 5) + "focus");   // the Dryad's "Projektilfokus"
        }
        if (rune)
        {
            if (const std::string& t = GameData::blueprintText(rune); !t.empty())
            {
                return t;
            }
        }
        if (const std::string& t = GameData::text(key(base + "_name")); !t.empty())
        {
            return t;
        }
        if (base.ends_with("_small"))
        {
            base.erase(base.size() - 6);
        }
        else if (base.ends_with("_buff"))
        {
            base.erase(base.size() - 5);
        }
        else
        {
            break;
        }
    }
    // Seen in the combat arts' window before (also in an earlier game).
    if (std::string seen = SkillNames::name("ca|" + sprite); !seen.empty())
    {
        return seen;
    }
    // "se_co_schlaghagel": after class and aspect, capitalised (the sprites carry the German names).
    const size_t first = sprite.find('_');
    const size_t second = first == std::string::npos ? std::string::npos : sprite.find('_', first + 1);
    std::string n = sprite.substr(second == std::string::npos ? 0 : second + 1);
    std::replace(n.begin(), n.end(), '_', ' ');
    if (!n.empty())
    {
        n[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(n[0])));
    }
    return n;
}
