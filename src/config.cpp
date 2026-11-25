#include "config.h"
#include "log.h"
#include "util.h"

#include <windows.h>
#include <algorithm>

Config::Settings Config::settings;

namespace
{
    const wchar_t* kDefaultIni =
        L"; Sacred 2 Remaster accessibility mod (Sacred2A11y)\r\n"
        L"\r\n"
        L"[Speech]\r\n"
        L"; auto = NVDA when it runs, else Windows voices (SAPI); nvda; sapi; log = only write to the log\r\n"
        L"Backend=auto\r\n"
        L"; Language of the mod's own words: auto = the game's language; de; en\r\n"
        L"Language=auto\r\n"
        L"\r\n"
        L"[Menu]\r\n"
        L"; 1 = what the mouse points at in menus is said as well\r\n"
        L"SpeakHover=0\r\n"
        L"\r\n"
        L"[World]\r\n"
        L"; Directions in lists and announcements: compass (Norden, Osten ...) or camera (vorn, links ...)\r\n"
        L"Directions=compass\r\n"
        L"; 1 = walls within about 2.5 m sound as a quiet wind from their direction (V turns it on and off)\r\n"
        L"WallSounds=1\r\n"
        L"; Volume of the walls, 0 to 100\r\n"
        L"WallVolume=60\r\n"
        L"\r\n"
        L"[Sound]\r\n"
        L"; Volume of all of the mod's own sounds, 0 to 100 (the game's sound is not touched)\r\n"
        L"Volume=80\r\n"
        L"; 1 = people, enemies, chests and items on the screen sound from their place (Shift+V turns it on and off)\r\n"
        L"WorldSounds=1\r\n"
        L"\r\n"
        L"[Debug]\r\n"
        L"; 0 = quiet, 1 = everything said, 2 = verbose\r\n"
        L"Log=1\r\n";

    std::wstring readString(const std::wstring& ini, const wchar_t* section, const wchar_t* key, const wchar_t* def)
    {
        wchar_t buf[256];
        GetPrivateProfileStringW(section, key, def, buf, 256, ini.c_str());
        return buf;
    }
}

void Config::load()
{
    const std::wstring ini = Util::gameDir() + L"\\Sacred2A11y.ini";
    if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        HANDLE f = CreateFileW(ini.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE)
        {
            const std::string text = Util::utf8(kDefaultIni);
            DWORD written = 0;
            WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
            CloseHandle(f);
        }
    }
    const std::wstring backend = readString(ini, L"Speech", L"Backend", L"auto");
    settings.backend = backend == L"nvda" ? Backend::Nvda : backend == L"sapi" ? Backend::Sapi : backend == L"log" ? Backend::Log : Backend::Auto;
    const std::wstring lang = readString(ini, L"Speech", L"Language", L"auto");
    settings.language = lang == L"de" ? Language::German : lang == L"en" ? Language::English : Language::Auto;
    settings.hover = GetPrivateProfileIntW(L"Menu", L"SpeakHover", 0, ini.c_str()) != 0;
    settings.compass = readString(ini, L"World", L"Directions", L"compass") != L"camera";
    settings.logLevel = static_cast<int>(GetPrivateProfileIntW(L"Debug", L"Log", 1, ini.c_str()));
    settings.wallSounds = GetPrivateProfileIntW(L"World", L"WallSounds", 1, ini.c_str()) != 0;
    settings.wallVolume = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"World", L"WallVolume", 60, ini.c_str())), 0, 100) / 100.0f;
    settings.worldSounds = GetPrivateProfileIntW(L"Sound", L"WorldSounds", 1, ini.c_str()) != 0;
    settings.soundVolume =std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Sound", L"Volume", 80, ini.c_str())), 0, 100) / 100.0f;
    LOG("Config: backend={} language={} hover={} log={}", Util::utf8(backend), Util::utf8(lang), settings.hover,
        settings.logLevel);
}
