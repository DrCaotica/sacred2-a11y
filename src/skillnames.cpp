#include "skillnames.h"
#include "lang.h"
#include "log.h"
#include "util.h"

#include <cstdio>
#include <map>

namespace
{
    std::map<std::string, std::string> g_names;   // "de|icon-skill-sword-lore" -> "Schwertkämpfer"
    bool g_loaded = false;

    std::wstring path() { return Util::gameDir() + L"\\Sacred2A11y-skills.txt"; }

    // The picture without its form: "icon-skill-sword-lore_do_sq" and "icon-skill-sword-lore_do" are one skill.
    std::string key(std::string sprite)
    {
        for (const char* end : {"_sq", "_do"})
        {
            if (sprite.ends_with(end))
            {
                sprite.erase(sprite.size() - 3);
            }
        }
        return std::string(Lang::code()) + "|" + sprite;
    }

    void load()
    {
        if (g_loaded)
        {
            return;
        }
        std::string text;
        if (Util::readFile(path(), text) == Util::Read::Failed)
        {
            // There but not readable just now: try again next time, and write nothing over it meanwhile.
            LOG("SkillNames: Sacred2A11y-skills.txt not readable now");
            return;
        }
        g_loaded = true;
        for (const std::string& l : Util::lines(text))
        {
            const size_t tab = l.find('\t');
            if (tab != std::string::npos && tab > 0 && tab + 1 < l.size())
            {
                g_names[l.substr(0, tab)] = l.substr(tab + 1);
            }
        }
        LOG("SkillNames: {} names of skills read from Sacred2A11y-skills.txt", g_names.size());
    }

    void save()
    {
        if (!g_loaded)
        {
            return;   // the file could not be read: writing now would lose the names in it
        }
        std::string out;
        for (const auto& [k, n] : g_names)
        {
            out += k + '\t' + n + '\n';
        }
        if (!Util::writeFileSafely(path(), out))
        {
            LOG("SkillNames: Sacred2A11y-skills.txt could not be written");
        }
    }
}

void SkillNames::learn(const std::string& sprite, const std::string& name)
{
    if (sprite.empty() || name.empty() || name.size() > 80)
    {
        return;
    }
    load();
    std::string& known = g_names[key(sprite)];
    if (known != name)
    {
        LOG("SkillNames: {} is '{}'", sprite, name);
        known = name;
        save();
    }
}

std::string SkillNames::name(const std::string& sprite)
{
    if (sprite.empty())
    {
        return {};
    }
    load();
    const auto it = g_names.find(key(sprite));
    return it == g_names.end() ? std::string() : it->second;
}
