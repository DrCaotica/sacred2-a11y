#include "tooltip.h"
#include "lang.h"
#include "rml.h"
#include "skillnames.h"
#include "world.h"

#include <format>
#include <set>

#include <RmlUi/Core.h>

namespace
{
    // Holds only text, or elements that hold only text: one line ("Level:" "1" -> "Level: 1").
    bool isLeaf(Rml::Element* e, int depth = 0)
    {
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            Rml::Element* c = e->GetChild(i);
            if (!c || Rmlx::isTextNode(c))
            {
                continue;
            }
            if (c->IsClassSet("nav-button") || depth >= 1 || !isLeaf(c, depth + 1))
            {
                return false;
            }
        }
        return true;
    }

    // Hidden on the PC (opacity 0): dropping and scrapping by key. With the gamepad they are shown.
    bool hiddenPrompt(Rml::Element* e)
    {
        if (World::inputDevice() == 1)
        {
            return false;
        }
        const std::string c = e->GetClassNames();
        return c.find("item-inventory-drop") != std::string::npos || c.find("item-inventory-scrap") != std::string::npos;
    }

    // Labels made for prompts (with their colon), so a label without its text can be told and dropped.
    std::set<std::string> g_keyLabels;

    // With the gamepad: the button a prompt's picture shows, from the picture's name in the game's prompt styles
    // (PlaystationPrompts.rcss, XboxPrompts.rcss: "decorator: image(Ps-Ex contain)").
    std::string padKey(Rml::Element* e)
    {
        struct Name { const char* image; const char* de; const char* en; };
        static const Name names[] = {
            {"Ps-Ex", "Kreuz", "Cross"}, {"Ps-Circle", "Kreis", "Circle"}, {"Ps-Square", "Quadrat", "Square"},
            {"Ps-Triangle", "Dreieck", "Triangle"}, {"Ps-L1", "L1", "L1"}, {"Ps-L2", "L2", "L2"}, {"Ps-R1", "R1", "R1"},
            {"Ps-R2", "R2", "R2"}, {"Ps-LStick-click", "L3", "L3"}, {"Ps-RStick-click", "R3", "R3"},
            {"Ps-Dpad-d", "Steuerkreuz runter", "D-pad down"}, {"Ps-Dpad-l", "Steuerkreuz links", "D-pad left"},
            {"Ps-Dpad-r", "Steuerkreuz rechts", "D-pad right"}, {"Ps-Dpad-t", "Steuerkreuz hoch", "D-pad up"},
            {"Ps5-Options", "Options", "Options"}, {"Ps5-Share", "Create", "Create"}, {"Ps5-touch", "Touchpad", "Touchpad"},
            {"Xbox-A", "A", "A"}, {"Xbox-B", "B", "B"}, {"Xbox-X", "X", "X"}, {"Xbox-Y", "Y", "Y"}, {"Xbox-LB", "LB", "LB"},
            {"Xbox-RB", "RB", "RB"}, {"Xbox-LT", "LT", "LT"}, {"Xbox-RT", "RT", "RT"},
            {"Xbox-LStick-click", "linker Stick, drücken", "left stick click"},
            {"Xbox-RStick-click", "rechter Stick, drücken", "right stick click"},
            {"Xbox-Dpad-d", "Steuerkreuz runter", "D-pad down"}, {"Xbox-Dpad-l", "Steuerkreuz links", "D-pad left"},
            {"Xbox-Dpad-r", "Steuerkreuz rechts", "D-pad right"}, {"Xbox-Dpad-t", "Steuerkreuz hoch", "D-pad up"},
            {"Xbox-Settings", "Menü-Taste", "Menu button"}, {"Xbox-Status", "Ansicht-Taste", "View button"},
            {"Controller-LStick", "linker Stick", "left stick"}, {"Controller-RStick-lr", "rechter Stick", "right stick"},
            {"Controller-RStick-td", "rechter Stick", "right stick"},
        };
        const Rml::Property* p = e->GetProperty("decorator");
        const std::string value = p ? p->ToString() : std::string();
        const size_t at = value.find("image(");
        if (at == std::string::npos)
        {
            return {};
        }
        const size_t from = at + 6;
        const size_t to = value.find_first_of(" ,)", from);
        const std::string image = value.substr(from, to == std::string::npos ? std::string::npos : to - from);
        for (const Name& n : names)
        {
            if (image == n.image)
            {
                return Lang::tr(n.de, n.en);
            }
        }
        return image;   // a picture the mod has no word for: its name
    }

    // The key a prompt's picture shows, in the mod's terms (the mouse buttons are J and N).
    std::string promptKey(Rml::Element* e)
    {
        const std::string c = e->GetClassNames();
        if (World::inputDevice() == 1)
        {
            return padKey(e);
        }
        if (c.find("-move") != std::string::npos || c.find("left-click") != std::string::npos)
        {
            return "J";
        }
        if (c.find("-equip") != std::string::npos || c.find("right-click") != std::string::npos)
        {
            return "N";
        }
        if (c.find("-compare") != std::string::npos)
        {
            return "Alt";
        }
        if (c.find("left-ctrl") != std::string::npos)
        {
            return Lang::tr("Strg", "Ctrl");
        }
        return {};
    }

    bool isKey(const std::string& l)
    {
        if (g_keyLabels.contains(l))
        {
            return true;
        }
        return l.ends_with(":") && (l.size() <= 5 || ((l.starts_with("Strg+") || l.starts_with("Ctrl+")) && l.size() <= 8));
    }

    // Laid out but not drawn (opacity 0), as the "Setwerte" title of an item that belongs to no set.
    bool transparent(Rml::Element* e)
    {
        const Rml::Property* p = Rmlx::isTextNode(e) ? nullptr : e->GetProperty("opacity");
        return p && p->Get<float>() <= 0.0f;
    }

    // An item's tooltip names one skill in words: "Modifiziert durch: Fernkämpfer" (#tooltip-item-mastery-
    // requirements) beside its picture (#requirement-skill-icon). Kept for the places that show the picture only.
    void learnSkill(Rml::ElementDocument* d)
    {
        Rml::Element* icon = d->GetElementById("requirement-skill-icon");
        Rml::Element* words = d->GetElementById("tooltip-item-mastery-requirements");
        if (!icon || !words || !icon->IsVisible(true) || !words->IsVisible(true))
        {
            return;
        }
        const std::string t = Rmlx::text(words);
        const size_t colon = t.find(':');
        if (colon == std::string::npos)
        {
            return;
        }
        size_t from = colon + 1;
        while (from < t.size() && t[from] == ' ')
        {
            ++from;
        }
        SkillNames::learn(Rmlx::attr(icon, "sprite"), t.substr(from));
    }

    // The name of the skill whose picture (img.stat-value-icon) stands beside a bonus; empty when unknown.
    std::string skillBeside(Rml::Element* e)
    {
        Rml::Element* box = e->GetParentNode();
        for (int i = 0; box && i < box->GetNumChildren(false); ++i)
        {
            Rml::Element* c = box->GetChild(i);
            if (c && !Rmlx::isTextNode(c) && c->IsClassSet("stat-value-icon"))
            {
                return SkillNames::name(Rmlx::attr(c, "sprite"));
            }
        }
        return {};
    }

    void collect(Rml::Element* e, std::vector<std::string>& out, bool price)
    {
        if (!e->IsVisible(false) || hiddenPrompt(e) || transparent(e) || (!price && e->GetId() == "price-panel"))
        {
            return;
        }
        if (e->GetId() == "weapon-slots-panel")
        {
            // The item's sockets for the blacksmith: drawn as shapes only (class rune-<kind>-big, a picture inside
            // when something is forged in).
            std::string s;
            int n = 0;
            for (int i = 0; i < e->GetNumChildren(false); ++i)
            {
                Rml::Element* c = e->GetChild(i);
                if (!c || Rmlx::isTextNode(c) || !c->IsVisible(false))
                {
                    continue;
                }
                const std::string cls = c->GetClassNames();
                const char* kind = cls.find("rune-bronze") != std::string::npos ? "Bronze"
                                 : cls.find("rune-silver") != std::string::npos ? Lang::tr("Silber", "silver")
                                 : cls.find("rune-gold") != std::string::npos ? "Gold"
                                 : cls.find("rune-damage") != std::string::npos ? Lang::tr("Schadenskanal", "damage channel")
                                 : nullptr;
                if (!kind)
                {
                    continue;
                }
                ++n;
                s += std::format("{}{} {}", s.empty() ? "" : ", ", kind,
                    c->GetNumChildren(false) > 0 ? Lang::tr("belegt", "filled") : Lang::tr("leer", "empty"));
            }
            if (n > 0)
            {
                out.push_back(std::format("{}: {}", n == 1 ? Lang::tr("1 Sockel", "1 socket") : std::format("{} {}", n, Lang::tr("Sockel", "sockets")), s));
            }
            return;
        }
        if (e->IsClassSet("nav-button"))
        {
            const std::string k = promptKey(e);
            if (!k.empty() && !out.empty() && (out.back() == "Strg:" || out.back() == "Ctrl:"))
            {
                out.back().pop_back();
                out.back() += "+" + k + ":";   // Ctrl and the left button: "Strg+J:"
            }
            else if (!k.empty())
            {
                g_keyLabels.insert(k + ":");
                out.push_back(k + ":");
            }
            return;
        }
        if (Rmlx::isTextNode(e) || isLeaf(e))
        {
            std::string t = Rmlx::text(e);
            // A bonus the hero does not get ("Nicht freigeschaltet"): the game shows the skill it needs as a picture
            // beside it only.
            if (!Rmlx::isTextNode(e) && !t.empty())
            {
                // The line is the bonus's container (picture and words) or the words themselves.
                Rml::Element* words = e->IsClassSet("stat-value-not-learned") ? e : nullptr;
                for (int i = 0; !words && i < e->GetNumChildren(false); ++i)
                {
                    Rml::Element* c = e->GetChild(i);
                    if (c && !Rmlx::isTextNode(c) && c->IsClassSet("stat-value-not-learned"))
                    {
                        words = c;
                    }
                }
                if (const std::string skill = words ? skillBeside(words) : std::string(); !skill.empty())
                {
                    t += std::format(", {} {}", Lang::tr("braucht die Fertigkeit", "needs the skill"), skill);
                }
            }
            for (size_t at; (at = t.find(" :")) != std::string::npos;)
            {
                t.erase(at, 1);
            }
            if (e->GetId() == "price-panel" && !t.empty())
            {
                t += " Gold";
            }
            if (!t.empty())
            {
                // After a key, and after a key with a word of its own ("Dreieck: halten:" + "Schreddern").
                const auto keyed = [](const std::string& l) {
                    if (!l.ends_with(":"))
                    {
                        return false;
                    }
                    for (const std::string& k : g_keyLabels)
                    {
                        if (l.starts_with(k))
                        {
                            return true;
                        }
                    }
                    return false;
                };
                if (!out.empty() && (isKey(out.back()) || keyed(out.back())))
                {
                    out.back() += " " + t;
                }
                else
                {
                    out.push_back(t);
                }
            }
            return;
        }
        for (int i = 0; i < e->GetNumChildren(false); ++i)
        {
            if (Rml::Element* c = e->GetChild(i))
            {
                collect(c, out, price);
            }
        }
    }
}

std::vector<std::string> Tooltip::lines(const char* title)
{
    return lines(Rmlx::visibleDocument(title));
}

std::vector<std::string> Tooltip::lines(Rml::ElementDocument* d, bool price)
{
    std::vector<std::string> out;
    Rml::Element* panel = d ? d->GetElementById("tooltip-panel") : nullptr;
    if (!panel || !panel->IsVisible(true))
    {
        return out;
    }
    learnSkill(d);
    collect(panel, out, price);
    std::erase_if(out, isKey);   // a key without its text
    return out;
}

std::string Tooltip::join(const std::vector<std::string>& lines)
{
    std::string out;
    for (const std::string& l : lines)
    {
        if (!out.empty())
        {
            out += ", ";
        }
        out += l;
    }
    return out;
}

std::string Tooltip::Watch::current()
{
    for (const char* t : m_titles)
    {
        std::vector<std::string> l = lines(t);
        if (!l.empty())
        {
            m_lines = std::move(l);
            return join(m_lines);
        }
    }
    m_lines.clear();
    return {};
}

void Tooltip::Watch::start(std::vector<const char*> titles, std::function<void(std::vector<std::string>&)> edit)
{
    m_titles = std::move(titles);
    m_edit = std::move(edit);
    m_frames = 90;
    m_before = current();
    m_last.clear();
    m_stable = 0;
}

bool Tooltip::Watch::frame(std::string& out)
{
    if (m_frames <= 0)
    {
        return false;
    }
    --m_frames;
    const std::string t = current();
    m_stable = (!t.empty() && t == m_last) ? m_stable + 1 : 0;
    m_last = t;
    if (m_stable >= 2 && (t != m_before || m_stable >= 12))
    {
        m_frames = 0;
        std::vector<std::string> l = m_lines;
        if (m_edit)
        {
            m_edit(l);
        }
        out = join(l);
        return true;
    }
    if (m_frames == 0)
    {
        out.clear();
        return true;
    }
    return false;
}
