#include "attributes.h"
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

#include <format>
#include <string>
#include <vector>

namespace
{
    struct Line
    {
        std::string text;               // said before the tooltip
        int group = 0;
        std::string groupName;
        Rml::Element* hover = nullptr;  // the pointer goes here (tooltip, click)
        std::string tipSkip;            // a tooltip line already said
        Rml::Element* pad = nullptr;    // what the game marks for this line when driven by the gamepad
    };

    bool g_open = false;
    int g_line = -1;
    bool g_skills = false;      // the tab shown
    int g_sayTabIn = 0;         // frames until the new tab is said
    int g_sayValueIn = 0;       // frames until the line is said again after a click
    std::string g_lastGroup;
    Tooltip::Watch g_watch;

    Rml::ElementDocument* doc() { return Rmlx::visibleDocument("ingame_Attributes"); }
    Rml::ElementDocument* panelDoc() { return Rmlx::visibleDocument("ingame_damageArmorPanel"); }

    Rml::Element* byId(Rml::ElementDocument* d, const char* id) { return d ? d->GetElementById(id) : nullptr; }

    std::string textOf(Rml::ElementDocument* d, const char* id)
    {
        Rml::Element* e = byId(d, id);
        return e ? Util::squeeze(Rmlx::text(e)) : std::string();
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

    bool skillsShown()
    {
        Rml::Element* t = byId(doc(), "skills-tab");
        return t && t->IsPseudoClassSet("selected");
    }

    const char* kindName(const std::string& id)
    {
        if (id.ends_with("physical")) return Lang::tr("Physisch", "Physical");
        if (id.ends_with("fire")) return Lang::tr("Feuer", "Fire");
        if (id.ends_with("ice")) return Lang::tr("Eis", "Ice");
        if (id.ends_with("magic")) return Lang::tr("Magie", "Magic");
        if (id.ends_with("poison")) return Lang::tr("Gift", "Poison");
        return "";
    }

    // "Schaden 29 - 33, Physisch 29 - 33" (kinds with nothing are left out).
    std::string damageArmor(Rml::ElementDocument* p, const char* totalId, const char* kindPrefix, const char* name)
    {
        std::string s = std::format("{} {}", name, textOf(p, totalId));
        static const char* kinds[] = {"physical", "fire", "ice", "magic", "poison"};
        for (const char* k : kinds)
        {
            const std::string id = std::format("{}{}", kindPrefix, k);
            const std::string v = textOf(p, id.c_str());
            if (!v.empty() && v != "0" && v != "0 - 0")
            {
                s += std::format(", {} {}", kindName(id), v);
            }
        }
        return s;
    }

    void attributeLines(std::vector<Line>& out)
    {
        Rml::ElementDocument* d = doc();
        const std::string gAttr = Lang::tr("Attribute", "Attributes");
        out.push_back({std::format("{} {}", textOf(d, "attribute-points-text"), textOf(d, "attribute-points-value")), 0, ""});
        static const char* ids[] = {"strength", "stamina", "vitality", "dexterity", "intelligence", "willpower"};
        for (const char* id : ids)
        {
            Rml::Element* v = byId(d, id);
            if (!v)
            {
                continue;
            }
            Rml::Element* bg = v->GetParentNode();   // div.attribute-background: hover shows the tooltip, click spends
            Rml::Element* nameEl = bg ? firstWithClass(bg, "attribute-name") : nullptr;
            const std::string name = nameEl ? Util::squeeze(Rmlx::text(nameEl)) : std::string(id);
            std::string s = std::format("{} {}", name, Util::squeeze(Rmlx::text(v)));
            // The plus button is enabled while points are left.
            Rml::Element* line = bg ? bg->GetParentNode() : nullptr;
            Rml::Element* attr = line ? line->GetParentNode() : nullptr;
            Rml::Element* plus = attr ? firstWithClass(attr, "plusButton") : nullptr;
            if (plus && !plus->IsPseudoClassSet("disabled") && plus->IsVisible(true))
            {
                s += Lang::tr(", steigerbar", ", can be raised");
            }
            out.push_back({s, 0, gAttr, bg, name, plus});
        }

        Rml::ElementDocument* p = panelDoc();
        if (p)
        {
            const std::string gDmg = Lang::tr("Schaden und Rüstung", "Damage and armour");
            out.push_back({damageArmor(p, "player-damage-value", "damage-", Lang::tr("Schaden", "Damage")), 1, gDmg});
            out.push_back({damageArmor(p, "player-armor-value", "armor-", Lang::tr("Rüstung", "Armour")), 1, gDmg});
            if (Rml::Element* regen = byId(p, "player-ca-regen-value"))
            {
                Rml::Element* box = regen->GetParentNode();
                Rml::Element* nameEl = box ? firstWithClass(box, "regen-name") : nullptr;
                std::string name = nameEl ? Util::squeeze(Rmlx::text(nameEl)) : std::string();
                // "Regenerations -belastung": a word broken over two lines.
                if (const size_t at = name.find(" -"); at != std::string::npos)
                {
                    name.erase(at, 2);
                    if (at < name.size())
                    {
                        name[at] = static_cast<char>(tolower(static_cast<unsigned char>(name[at])));
                    }
                }
                out.push_back({std::format("{} {}", name, Util::squeeze(Rmlx::text(regen))), 1, gDmg});
            }
            if (Rml::Element* box = byId(p, "base-stats-container"))
            {
                Rml::Element* head = firstWithClass(box, "base-stats-headline");
                const std::string gStat = head ? Util::squeeze(Rmlx::text(head)) : Lang::tr("Charakterstatistik", "Character statistics");
                walk(box, [&](Rml::Element* e) {
                    if (!e->IsClassSet("base-stat-line"))
                    {
                        return;
                    }
                    Rml::Element* n = firstWithClass(e, "base-stat-name");
                    Rml::Element* v = firstWithClass(e, "base-stat-value");
                    if (n && v)
                    {
                        out.push_back({std::format("{} {}", Util::squeeze(Rmlx::text(n)), Util::squeeze(Rmlx::text(v))), 2, gStat});
                    }
                });
            }
        }

        Rml::Element* enemy = byId(d, "enemy-info-panel");
        if (enemy && enemy->IsVisible(true) && !textOf(d, "enemy-name").empty())
        {
            const std::string gEnemy = textOf(d, "enemy-title");
            out.push_back({std::format("{}, {} {}", textOf(d, "enemy-name"), Lang::tr("Stufe", "level"), textOf(d, "enemy-level")), 3, gEnemy});
            walk(enemy, [&](Rml::Element* e) {
                if (e->IsClassSet("enemy-base-stat-line"))
                {
                    out.push_back({Util::squeeze(Rmlx::text(e)), 3, gEnemy});
                }
            });
            out.push_back({std::format("{} {}", Lang::tr("Schaden", "Damage"), textOf(d, "enemy-damage-value")), 3, gEnemy});
            out.push_back({std::format("{} {}", Lang::tr("Rüstung", "Armour"), textOf(d, "enemy-armor-value")), 3, gEnemy});
        }
    }

    std::string skillState(Rml::Element* frame)
    {
        Rml::Element* icon = firstWithClass(frame, "skill-icon");
        if (!icon)
        {
            return {};
        }
        if (icon->IsClassSet("not-available"))
        {
            return Lang::tr("nicht verfügbar", "not available");
        }
        // Other states the game marks (seen so far only "not-available"): say the class as it is, for the log.
        static std::string logged;
        if (const std::string cls = icon->GetClassNames(); cls != logged)
        {
            logged = cls;
            LOG("Attributes: skill icon classes '{}'", cls);
        }
        return {};
    }

    void skillLines(std::vector<Line>& out)
    {
        Rml::ElementDocument* d = doc();
        out.push_back({std::format("{} {}", textOf(d, "skill-points-text"), textOf(d, "skill-points-value")), 0, ""});
        if (Rml::Element* slots = byId(d, "skill-slots"))
        {
            Rml::Element* head = firstWithClass(doc(), "learned-skills-text");
            const std::string g = head ? Util::squeeze(Rmlx::text(head)) : Lang::tr("Erlernte Fertigkeiten", "Learned skills");
            for (int i = 0; i < slots->GetNumChildren(false); ++i)
            {
                Rml::Element* s = slots->GetChild(i);
                if (!s || Rmlx::isTextNode(s) || !s->IsVisible(true))
                {
                    continue;
                }
                if (s->IsClassSet("skill-slot-locked"))
                {
                    Rml::Element* lv = firstWithClass(s, "skill-level-text");
                    out.push_back({std::format("{}, {} {}", Lang::tr("Gesperrt", "Locked"), Lang::tr("ab Stufe", "from level"),
                        lv ? Util::squeeze(Rmlx::text(lv)) : std::string()), 1, g, nullptr, {}, s});
                }
                else
                {
                    // A learned skill (or a free slot): its text, and its tooltip when it has an icon.
                    Rml::Element* frame = firstWithClass(s, "skill-icon-frame");
                    std::string t = Util::squeeze(Rmlx::text(s));
                    if (t.empty())
                    {
                        t = Lang::tr("Freier Platz", "Free slot");
                    }
                    out.push_back({t, 1, g, frame ? frame : s, {}, s});
                }
            }
        }
        if (Rml::Element* box = byId(d, "available-skills-container"))
        {
            int group = 2;
            for (int i = 0; i < box->GetNumChildren(false); ++i)
            {
                Rml::Element* grp = box->GetChild(i);
                if (!grp || !grp->IsClassSet("skill-group") || !grp->IsVisible(true))
                {
                    continue;
                }
                Rml::Element* head = firstWithClass(grp, "skill-group-name");
                const std::string g = head ? Util::squeeze(Rmlx::text(head)) : std::string();
                std::vector<Rml::Element*> frames;
                walk(grp, [&](Rml::Element* e) {
                    if (e->IsClassSet("skill-icon-frame") && e->IsVisible(true))
                    {
                        frames.push_back(e);
                    }
                });
                for (size_t k = 0; k < frames.size(); ++k)
                {
                    std::string t = std::format("{} {} {} {}", Lang::tr("Fertigkeit", "Skill"), k + 1, Lang::tr("von", "of"), frames.size());
                    const std::string st = skillState(frames[k]);
                    if (!st.empty())
                    {
                        t += ", " + st;
                    }
                    out.push_back({t, group, g, frames[k], {}, frames[k]});
                }
                ++group;
            }
        }
    }

    std::vector<Line> lines()
    {
        std::vector<Line> out;
        if (g_skills)
        {
            skillLines(out);
        }
        else
        {
            attributeLines(out);
        }
        return out;
    }

    bool g_padTip = false;   // the line said is the one the game chose: its tooltip is the one shown

    void sayLine(bool interrupt = true)
    {
        const std::vector<Line> list = lines();
        if (list.empty())
        {
            return;
        }
        const int n = static_cast<int>(list.size());
        g_line = (g_line % n + n) % n;
        const Line& l = list[static_cast<size_t>(g_line)];
        std::string s;
        if (l.groupName != g_lastGroup && !l.groupName.empty())
        {
            s = l.groupName + ": ";
        }
        g_lastGroup = l.groupName;
        s += l.text;
        Speech::say(s, interrupt, "attr");
        if (!l.hover || (World::inputDevice() == 1 && !g_padTip))
        {
            // No tooltip of its own; with the gamepad the tooltip shown is the one of the game's selection.
            g_watch.stop();
            return;
        }
        Mouse::moveToElement(l.hover);
        const std::string skip = l.tipSkip;
        g_watch.start({"atribute_Tooltip", "skill_Tooltip"}, [skip](std::vector<std::string>& tip) {
            std::erase_if(tip, [&](const std::string& t) { return !skip.empty() && t == skip; });
        });
    }

    void jumpGroup(int delta)
    {
        const std::vector<Line> list = lines();
        if (list.empty())
        {
            return;
        }
        const int n = static_cast<int>(list.size());
        const int cur = g_line < 0 ? -1 : list[static_cast<size_t>(g_line % n)].group;
        if (delta > 0)
        {
            for (int i = std::max(g_line, 0); i < n; ++i)
            {
                if (list[static_cast<size_t>(i)].group != cur)
                {
                    g_line = i;
                    sayLine();
                    return;
                }
            }
            g_line = 0;   // around
        }
        else
        {
            // The start of the previous group (or of this one, when not at its start).
            int i = std::max(g_line, 0);
            int target = list[static_cast<size_t>(i)].group;
            if (i > 0 && list[static_cast<size_t>(i - 1)].group == target)
            {
                while (i > 0 && list[static_cast<size_t>(i - 1)].group == target) --i;
            }
            else
            {
                i = i > 0 ? i - 1 : n - 1;
                target = list[static_cast<size_t>(i)].group;
                while (i > 0 && list[static_cast<size_t>(i - 1)].group == target) --i;
            }
            g_line = i;
        }
        g_lastGroup.clear();
        sayLine();
    }

    // The tab's name (not when the window just opened: the menu said it) and the points left.
    void sayTab(bool withName)
    {
        g_skills = skillsShown();
        g_line = -1;
        g_lastGroup.clear();
        const std::vector<Line> list = lines();
        std::string s = withName ? (g_skills ? Lang::tr("Fertigkeiten", "Skills") : Lang::tr("Attribute", "Attributes")) : "";
        if (!list.empty())
        {
            s += (s.empty() ? "" : ", ") + list.front().text;
        }
        Speech::say(s, withName, "attr");
    }

    bool g_tabNamed = false;   // whether the next sayTab names the tab

    // ---- With the gamepad -----------------------------------------------------------------------------------
    //
    // The game has a selection of its own then (D-pad): the plus buttons of the attributes, the two buttons of the
    // enemy panel; on the skills tab the learned slots and the skills to choose. It marks the chosen element with
    // :hover and shows its tooltip. L2 / R2 change the tab; Cross presses the button (spends a point). The mod says
    // what the game chose; the lines the game's selection never reaches are read with the mod's own list.
    Rml::Element* g_padEl = nullptr;
    std::string g_padKey;
    int g_padStable = 0;
    Rml::Element* g_padSaidEl = nullptr;
    std::string g_padSaid;
    bool g_padFirst = true;

    // The deepest element of the window the game marks; null when none.
    Rml::Element* marked()
    {
        Rml::Element* found = nullptr;
        if (Rml::ElementDocument* d = doc())
        {
            for (int i = 0; i < d->GetNumChildren(false); ++i)
            {
                walk(d->GetChild(i), [&](Rml::Element* e) {
                    if (e->IsPseudoClassSet("hover") && e->IsVisible(true))
                    {
                        found = e;   // a child comes after its parent
                    }
                });
            }
        }
        return found;
    }

    bool within(Rml::Element* e, Rml::Element* box)
    {
        for (; e; e = e->GetParentNode())
        {
            if (e == box)
            {
                return true;
            }
        }
        return false;
    }

    void padFollow()
    {
        if (skillsShown() != g_skills && g_sayTabIn == 0)
        {
            // L2 / R2: the other tab.
            g_watch.stop();
            g_sayTabIn = 4;
            g_tabNamed = true;
            g_padSaid.clear();
            g_padSaidEl = nullptr;
            g_padFirst = true;   // the selection there is said after the tab's name
        }
        if (g_sayTabIn > 0)
        {
            return;
        }
        Rml::Element* el = marked();
        if (!el)
        {
            g_padEl = nullptr;
            g_padStable = 0;
            return;
        }
        const std::vector<Line> list = lines();
        int line = -1;
        for (size_t i = 0; i < list.size() && line < 0; ++i)
        {
            if (list[i].pad && (within(el, list[i].pad) || within(list[i].pad, el)))
            {
                line = static_cast<int>(i);
            }
        }
        std::string text;
        if (line >= 0)
        {
            text = list[static_cast<size_t>(line)].text;
        }
        else if (const std::string id = el->GetId(); id.starts_with("enemy-"))
        {
            // The buttons of the enemy panel: the enemies met last, one after the other.
            text = el->IsClassSet("arrow-right") ? Lang::tr("Nächster Gegner, Schaltfläche", "Next enemy, button")
                                                 : Lang::tr("Voriger Gegner, Schaltfläche", "Previous enemy, button");
            if (const std::string name = textOf(doc(), "enemy-name"); !name.empty())
            {
                text += std::format(". {}: {}, {} {}", Lang::tr("Gezeigt", "Shown"), name, Lang::tr("Stufe", "level"), textOf(doc(), "enemy-level"));
            }
        }
        else
        {
            return;   // a panel or the like
        }
        g_padStable = el == g_padEl && text == g_padKey ? g_padStable + 1 : 0;
        g_padEl = el;
        g_padKey = text;
        if (g_padStable != 2 || (el == g_padSaidEl && text == g_padSaid))
        {
            return;
        }
        const bool sameElement = el == g_padSaidEl;
        g_padSaidEl = el;
        g_padSaid = text;
        const bool interrupt = !g_padFirst;
        g_padFirst = false;
        if (line < 0)
        {
            g_watch.stop();
            Speech::say(text, interrupt, "attr");
            return;
        }
        g_line = line;
        if (sameElement)
        {
            // The value changed under the selection (a point was spent): the line and the points left.
            Speech::say(std::format("{}. {}", text, list.front().text), true, "attr");
            return;
        }
        g_padTip = true;
        sayLine(interrupt);
        g_padTip = false;
    }
}

bool Attributes::active()
{
    return g_open;
}

void Attributes::step(int delta)
{
    if (delta > 0)
    {
        ++g_line;
    }
    else
    {
        g_line = g_line <= 0 ? -1 : g_line - 1;
    }
    sayLine();
}

void Attributes::jump(int delta)
{
    jumpGroup(delta);
}

bool Attributes::sayCurrent()
{
    if (!g_open || g_line < 0)
    {
        return false;
    }
    g_lastGroup.clear();
    sayLine();
    return true;
}

void Attributes::frame()
{
    const bool open = doc() != nullptr;
    if (open && !g_open)
    {
        // The menu says the window's name; the points follow.
        g_skills = skillsShown();
        g_sayTabIn = 2;
        g_tabNamed = false;
        g_padSaid.clear();
        g_padSaidEl = nullptr;
        g_padEl = nullptr;
        g_padFirst = true;
    }
    g_open = open;
    if (!open)
    {
        g_watch.stop();
        g_sayTabIn = 0;
        g_sayValueIn = 0;
        return;
    }
    std::string tip;
    if (g_watch.frame(tip) && !tip.empty())
    {
        Speech::say(tip, false, "attr");
    }
    if (g_sayTabIn > 0 && --g_sayTabIn == 0)
    {
        sayTab(g_tabNamed);
    }
    if (g_sayValueIn > 0 && --g_sayValueIn == 0)
    {
        g_lastGroup.clear();
        // The new value without moving the pointer again (the tooltip stays).
        const std::vector<Line> list = lines();
        if (g_line >= 0 && g_line < static_cast<int>(list.size()))
        {
            const std::string pts = list.front().text;
            Speech::say(std::format("{}. {}", list[static_cast<size_t>(g_line)].text, pts), true, "attr");
        }
    }
    if (World::inputDevice() == 1)
    {
        padFollow();   // the game's own selection; the keys below are the keyboard's
        return;
    }
    g_padSaid.clear();
    g_padSaidEl = nullptr;
    if (!Keys::gameHasFocus() || Keys::ctrl() || Keys::alt())
    {
        return;
    }
    if (Keys::pressed(VK_RIGHT) || Keys::pressed(VK_LEFT))
    {
        const bool toSkills = !skillsShown();
        if (Rml::Element* t = byId(doc(), toSkills ? "skills-tab" : "attributes-tab"))
        {
            t->Click();
        }
        g_watch.stop();
        g_sayTabIn = 4;
        g_tabNamed = true;
    }
    else if (Keys::repeated(VK_DOWN)) { step(1); }
    else if (Keys::repeated(VK_UP)) { step(-1); }
    else if (Keys::pressed(VK_HOME)) { g_line = 0; g_lastGroup.clear(); sayLine(); }
    else if (Keys::pressed(VK_END)) { g_line = -1; g_lastGroup.clear(); sayLine(); }
    else if (Keys::pressed(VK_TAB)) { jumpGroup(Keys::shift() ? -1 : 1); }
    else if (Keys::pressed(VK_RETURN) && g_line >= 0)
    {
        const std::vector<Line> list = lines();
        if (g_line < static_cast<int>(list.size()) && list[static_cast<size_t>(g_line)].hover)
        {
            Mouse::click(0);
            g_sayValueIn = 12;
            LOG("Attributes: click line {}", g_line);
        }
    }
}
