#include "tooltip.h"
#include "lang.h"
#include "rml.h"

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

    // Hidden on the PC (opacity 0): dropping and scrapping by key.
    bool hiddenPrompt(Rml::Element* e)
    {
        const std::string c = e->GetClassNames();
        return c.find("item-inventory-drop") != std::string::npos || c.find("item-inventory-scrap") != std::string::npos;
    }

    // The key a prompt's picture shows, in the mod's terms (the mouse buttons are J and N).
    std::string promptKey(Rml::Element* e)
    {
        const std::string c = e->GetClassNames();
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
        return l.ends_with(":") && (l.size() <= 5 || ((l.starts_with("Strg+") || l.starts_with("Ctrl+")) && l.size() <= 8));
    }

    void collect(Rml::Element* e, std::vector<std::string>& out)
    {
        if (!e->IsVisible(false) || hiddenPrompt(e))
        {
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
                out.push_back(k + ":");
            }
            return;
        }
        if (Rmlx::isTextNode(e) || isLeaf(e))
        {
            std::string t = Rmlx::text(e);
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
                if (!out.empty() && isKey(out.back()))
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
                collect(c, out);
            }
        }
    }
}

std::vector<std::string> Tooltip::lines(const char* title)
{
    std::vector<std::string> out;
    Rml::ElementDocument* d = Rmlx::visibleDocument(title);
    Rml::Element* panel = d ? d->GetElementById("tooltip-panel") : nullptr;
    if (!panel || !panel->IsVisible(true))
    {
        return out;
    }
    collect(panel, out);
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
