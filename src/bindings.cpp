#include "bindings.h"
#include "lang.h"
#include "log.h"
#include "util.h"

#include <windows.h>

#include <fstream>
#include <map>

namespace
{
    std::map<std::string, std::string> g_byKey;

    std::string trim(const std::string& s)
    {
        const size_t a = s.find_first_not_of(" \t\r\n");
        const size_t b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    }
}

void Bindings::load()
{
    g_byKey.clear();
    std::ifstream in(Util::gameDir() + L"\\scripts\\keybindings.txt");
    if (!in)
    {
        LOG("Bindings: scripts\\keybindings.txt not readable");
        return;
    }
    // binding_potion_1 = KEYBOARD_BUTTON_R
    // binding_inventory = KEYBOARD_BUTTON_I | GAMEPAD_BUTTON_SELECT
    // (keyboard keys before the "|", "+" joins a combination)
    std::string line;
    while (std::getline(in, line))
    {
        const std::string t = trim(line);
        const size_t eq = t.find('=');
        if (t.empty() || t[0] == '#' || eq == std::string::npos)
        {
            continue;
        }
        const std::string action = trim(t.substr(0, eq));
        std::string keys = trim(t.substr(eq + 1));
        if (const size_t bar = keys.find('|'); bar != std::string::npos)
        {
            keys = trim(keys.substr(0, bar));
        }
        constexpr std::string_view prefix = "KEYBOARD_BUTTON_";
        if (!keys.starts_with(prefix) || keys.find('+') != std::string::npos)
        {
            continue;
        }
        const std::string key = keys.substr(prefix.size());
        if (!g_byKey.contains(key))
        {
            g_byKey[key] = action;
        }
    }
    LOG("Bindings: {} keys bound", g_byKey.size());
}

std::string Bindings::actionOf(const std::string& key)
{
    const auto it = g_byKey.find(key);
    return it == g_byKey.end() ? std::string() : it->second;
}

std::string Bindings::keyOf(const std::string& action)
{
    for (const auto& [key, a] : g_byKey)
    {
        if (a == action)
        {
            return key;
        }
    }
    return {};
}

std::string Bindings::spoken(const std::string& action)
{
    struct Name { const char* id; const char* de; const char* en; };
    static const Name names[] = {
        {"binding_combatarts", "Kampfkünste", "combat arts"},
        {"binding_inventory", "Inventar", "inventory"},
        {"binding_logbook", "Logbuch", "log book"},
        {"binding_worldmap", "Weltkarte", "world map"},
        {"binding_attributes", "Charakterwerte", "attributes"},
        {"binding_minimap0", "Minikarte", "minimap"},
        {"binding_heal", "Heiltrank", "healing potion"},
        {"binding_godspell", "Göttliche Gabe", "divine gift"},
        {"binding_autocollect", "Aufsammeln", "collect"},
        {"binding_toggle_minion_attackrange", "Vasallen Reichweite ändern", "toggle minion range"},
        {"binding_toggle_minion_attackmode", "Vasallen Angriffsmodus ändern", "toggle minion attack mode"},
        {"binding_minion_status", "Befehlsstatus der Vasallen anzeigen", "show minion order status"},
    };
    for (const Name& n : names)
    {
        if (action == n.id)
        {
            return Lang::tr(n.de, n.en);
        }
    }
    return action;
}
