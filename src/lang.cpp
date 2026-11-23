#include "lang.h"
#include "config.h"
#include "log.h"

#include <windows.h>
#include <cstring>

namespace
{
    bool g_german = true;
    bool g_detected = false;
}

void Lang::detect()
{
    if (g_detected)
    {
        return;
    }
    g_detected = true;
    switch (Config::settings.language)
    {
    case Config::Language::German:
        g_german = true;
        LOG("Language: German (ini)");
        return;
    case Config::Language::English:
        g_german = false;
        LOG("Language: English (ini)");
        return;
    default:
        break;
    }
    // Steam's flat API: the language the game was started in.
    if (HMODULE steam = GetModuleHandleW(L"steam_api64.dll"))
    {
        using AppsFn = void*(__cdecl*)();
        using LangFn = const char*(__cdecl*)(void*);
        auto apps = reinterpret_cast<AppsFn>(GetProcAddress(steam, "SteamAPI_SteamApps_v008"));
        auto lang = reinterpret_cast<LangFn>(GetProcAddress(steam, "SteamAPI_ISteamApps_GetCurrentGameLanguage"));
        if (apps && lang)
        {
            if (void* a = apps())
            {
                if (const char* l = lang(a))
                {
                    g_german = std::strcmp(l, "german") == 0;
                    LOG("Language: Steam says '{}' -> {}", l, g_german ? "German" : "English");
                    return;
                }
            }
        }
    }
    // No Steam (GOG): the Windows display language.
    g_german = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN;
    LOG("Language: no Steam answer, Windows -> {}", g_german ? "German" : "English");
}

bool Lang::german()
{
    return g_german;
}
