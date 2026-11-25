#include "rml.h"
#include "util.h"

#include <format>

std::vector<Rml::Context*> Rmlx::contexts()
{
    std::vector<Rml::Context*> out;
    const int n = Rml::GetNumContexts();
    for (int i = 0; i < n; ++i)
    {
        if (Rml::Context* c = Rml::GetContext(i))
        {
            out.push_back(c);
        }
    }
    return out;
}

Rml::ElementDocument* Rmlx::visibleDocument(const std::string& title)
{
    Rml::Context* ctx = Rml::GetContext(0);
    if (!ctx)
    {
        return nullptr;
    }
    for (int i = 0; i < ctx->GetNumDocuments(); ++i)
    {
        Rml::ElementDocument* d = ctx->GetDocument(i);
        if (d && d->IsVisible() && d->GetTitle() == title)
        {
            return d;
        }
    }
    return nullptr;
}

std::vector<Rml::ElementDocument*> Rmlx::visibleDocuments(const std::string& title)
{
    std::vector<Rml::ElementDocument*> out;
    if (Rml::Context* ctx = Rml::GetContext(0))
    {
        for (int i = 0; i < ctx->GetNumDocuments(); ++i)
        {
            Rml::ElementDocument* d = ctx->GetDocument(i);
            if (d && d->IsVisible() && d->GetTitle() == title)
            {
                out.push_back(d);
            }
        }
    }
    return out;
}

std::string Rmlx::attr(const Rml::Element* e, const std::string& name)
{
    const Rml::Variant* v = e->GetAttribute(name);
    if (!v)
    {
        return {};
    }
    switch (v->GetType())
    {
    case Rml::Variant::STRING:
        return v->Get<Rml::String>();
    case Rml::Variant::INT:
    case Rml::Variant::INT64:
    case Rml::Variant::UINT:
    case Rml::Variant::UINT64:
        return std::to_string(v->Get<long long>());
    case Rml::Variant::FLOAT:
    case Rml::Variant::DOUBLE:
        return std::format("{}", v->Get<double>());
    case Rml::Variant::BOOL:
        return v->Get<bool>() ? "true" : "false";
    default:
        return {};
    }
}

bool Rmlx::isTextNode(Rml::Element* e)
{
    return e->GetTagName() == "#text";
}

bool Rmlx::visible(Rml::Element* e)
{
    return e->IsVisible(true);
}

namespace
{
    void collect(Rml::Element* e, bool visibleOnly, std::string& out)
    {
        if (visibleOnly && !e->IsVisible(false))
        {
            return;
        }
        if (Rmlx::isTextNode(e))
        {
            const std::string t = Util::squeeze(static_cast<Rml::ElementText*>(e)->GetText());
            if (!t.empty())
            {
                if (!out.empty())
                {
                    out += ' ';
                }
                out += t;
            }
            return;
        }
        const int n = e->GetNumChildren(false);
        for (int i = 0; i < n; ++i)
        {
            if (Rml::Element* c = e->GetChild(i))
            {
                collect(c, visibleOnly, out);
            }
        }
    }
}

std::string Rmlx::text(Rml::Element* e, bool visibleOnly)
{
    std::string out;
    if (e)
    {
        collect(e, visibleOnly, out);
    }
    return out;
}

std::string Rmlx::describeNode(Rml::Element* e)
{
    std::string s = e->GetTagName();
    const std::string& id = e->GetId();
    if (!id.empty())
    {
        s += '#';
        s += id;
    }
    std::string classes = e->GetClassNames();
    if (!classes.empty())
    {
        for (char& c : classes)
        {
            if (c == ' ')
            {
                c = '.';
            }
        }
        s += '.';
        s += classes;
    }
    return s;
}

std::string Rmlx::path(Rml::Element* e)
{
    std::vector<std::string> parts;
    for (Rml::Element* p = e; p; p = p->GetParentNode())
    {
        parts.push_back(describeNode(p));
    }
    std::string out;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it)
    {
        if (!out.empty())
        {
            out += " > ";
        }
        out += *it;
    }
    return out;
}

namespace
{
    void dumpElement(Rml::Element* e, int depth, std::string& out)
    {
        out.append(static_cast<size_t>(depth) * 2, ' ');
        if (Rmlx::isTextNode(e))
        {
            out += std::format("\"{}\"{}\n", Util::squeeze(static_cast<Rml::ElementText*>(e)->GetText()),
                e->IsVisible(false) ? "" : " [hidden]");
            return;
        }
        out += Rmlx::describeNode(e);
        for (const char* key : {"type", "value", "onclick", "data-event-click", "style", "data-if", "data-for", "src", "sprite"})
        {
            const std::string v = Rmlx::attr(e, key);
            if (!v.empty())
            {
                out += std::format(" {}=\"{}\"", key, v.size() > 80 ? v.substr(0, 80) + "..." : v);
            }
        }
        for (const std::string& pc : e->GetActivePseudoClasses())
        {
            out += " :" + pc;
        }
        if (!e->IsVisible(false))
        {
            out += " [hidden]";
        }
        const Rml::Vector2f pos = e->GetAbsoluteOffset(Rml::BoxArea::Border);
        out += std::format(" @{:.0f},{:.0f}\n", pos.x, pos.y);
        const int n = e->GetNumChildren(false);
        for (int i = 0; i < n; ++i)
        {
            if (Rml::Element* c = e->GetChild(i))
            {
                dumpElement(c, depth + 1, out);
            }
        }
    }
}

void Rmlx::dumpAll(std::string& out)
{
    for (Rml::Context* c : contexts())
    {
        Rml::Element* focus = c->GetFocusElement();
        Rml::Element* hover = c->GetHoverElement();
        const Rml::Vector2i dim = c->GetDimensions();
        out += std::format("=== Context '{}' {}x{} documents={} focus={} hover={}\n", c->GetName(), dim.x, dim.y,
            c->GetNumDocuments(), focus ? path(focus) : "-", hover ? path(hover) : "-");
        for (int i = 0; i < c->GetNumDocuments(); ++i)
        {
            Rml::ElementDocument* d = c->GetDocument(i);
            if (!d)
            {
                continue;
            }
            out += std::format("--- Document {} title='{}' url='{}' visible={} modal={}\n", i, d->GetTitle(),
                d->GetSourceURL(), d->IsVisible(false), d->IsModal());
            dumpElement(d, 1, out);
        }
    }
}

std::string Rmlx::translate(const std::string& key)
{
    Rml::SystemInterface* sys = Rml::GetSystemInterface();
    if (!sys)
    {
        return {};
    }
    Rml::String out;
    sys->TranslateString(out, key);
    return out == key ? std::string() : out;
}
