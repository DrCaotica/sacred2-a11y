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
        return std::string(Lang::tr("de", "en")) + "|" + sprite;
    }

    void load()
    {
        if (g_loaded)
        {
            return;
        }
        g_loaded = true;
        FILE* f = _wfopen(path().c_str(), L"rb");
        if (!f)
        {
            return;
        }
        char line[512];
        while (fgets(line, sizeof(line), f))
        {
            std::string l = line;
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r'))
            {
                l.pop_back();
            }
            const size_t tab = l.find('\t');
            if (tab != std::string::npos && tab > 0 && tab + 1 < l.size())
            {
                g_names[l.substr(0, tab)] = l.substr(tab + 1);
            }
        }
        fclose(f);
        LOG("SkillNames: {} names of skills read from Sacred2A11y-skills.txt", g_names.size());
    }

    void save()
    {
        if (FILE* f = _wfopen(path().c_str(), L"wb"))
        {
            for (const auto& [k, n] : g_names)
            {
                fprintf(f, "%s\t%s\n", k.c_str(), n.c_str());
            }
            fclose(f);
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
