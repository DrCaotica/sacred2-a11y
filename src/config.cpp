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
        L"; Language of the mod's own words: auto = the game's language (as Steam has it); or one of\r\n"
        L"; de (Deutsch), en (English), fr (Fran\u00e7ais), es (Espa\u00f1ol), it (Italiano), ru, pl, hu\r\n"
        L"Language=auto\r\n"
        L"\r\n"
        L"[Menu]\r\n"
        L"; 1 = what the mouse points at in menus is said as well\r\n"
        L"SpeakHover=0\r\n"
        L"\r\n"
        L"[World]\r\n"
        L"; Directions in lists and announcements: compass (Norden, Osten ...) or camera (vorn, links ...)\r\n"
        L"Directions=compass\r\n"
        L"; 1 = J in the world does what Cross does on the gamepad: the game itself chooses the target (what is close in\r\n"
        L"; front of the hero, the enemy in reach). Shift+J sends the hero to the entry chosen in the list, as J used to.\r\n"
        L"; 0 = J alone is that old order.\r\n"
        L"CrossKey=1\r\n"
        L"; 1 = with the keyboard the game's hint (\"Reden\") appears as with the gamepad, for what is close in front of\r\n"
        L"; the hero. 0 = for what the mouse pointer is on.\r\n"
        L"CrossHint=1\r\n"
        L"; Shift+J in the world (J when CrossKey=0). 1 = the hero is told directly whom to attack or talk to and which\r\n"
        L"; chest to open (no mouse pointer needed, the target need not be on the screen); items on the screen are\r\n"
        L"; clicked with the mouse. 2 = items directly as well (not tried yet). 0 = always a click with the mouse.\r\n"
        L"DirectOrders=1\r\n"
        L"; 1 = walls within about 2.5 m sound as a quiet wind from their direction (V turns it on and off). Only the\r\n"
        L"; starting value: the options' menu Accessibility keeps its own ([A11y.Volumes] Wall.On).\r\n"
        L"WallSounds=1\r\n"
        L"; Volume of the walls, 0 to 100 (starting value, as WallSounds; [A11y.Volumes] Wall)\r\n"
        L"WallVolume=60\r\n"
        L"; 1 = the exploration guide is on: in a cave, while no target is set, the guide's tone leads once through all\r\n"
        L"; of it, last to the boss or to the way out (Shift+G or R3 + D-pad left turns it on and off)\r\n"
        L"ExploreGuide=1\r\n"
        L"\r\n"
        L"[Sound]\r\n"
        L"; The mod's sounds are set in the game's options, menu Accessibility (Barrierefreiheit): all and each sound on\r\n"
        L"; or off, the overall volume and each sound's volume. It keeps them in [A11y.Volumes]. Volume and\r\n"
        L"; ObjectVolume here are only the starting values, until the menu has values of its own.\r\n"
        L"; Volume of all of the mod's own sounds, 0 to 100 (the game's sound is not touched)\r\n"
        L"Volume=80\r\n"
        L"; Volume of the objects' sounds together (people, chests, doors, items, gold, potions, soul stones), 0 to 200;\r\n"
        L"; 100 = as they are. The enemies' and the guide's sounds are not touched.\r\n"
        L"ObjectVolume=100\r\n"
        L"; 1 = people, enemies, chests and items on the screen sound from their place (Shift+V turns it on and off)\r\n"
        L"WorldSounds=1\r\n"
        L"\r\n"
        L"[Gamepad]\r\n"
        L"; 1 = R3 (right stick pressed) held + a button = the mod's functions; the game does not get those buttons.\r\n"
        L"; R3 alone, pressed shortly, stays the game's (camera reset). 0 = the mod leaves the gamepad to the game.\r\n"
        L"Modifier=1\r\n"
        L"\r\n"
        L"[Update]\r\n"
        L"; 1 = at the start of the game the mod asks GitHub whether there is a newer version of it and offers to\r\n"
        L"; install it (nothing is sent but the question). 0 = never ask.\r\n"
        L"Check=1\r\n"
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
    const std::wstring ini = iniPath();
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
    settings.languageCode = lang == L"auto" ? std::string() : Util::utf8(lang);
    settings.hover = GetPrivateProfileIntW(L"Menu", L"SpeakHover", 0, ini.c_str()) != 0;
    settings.compass = readString(ini, L"World", L"Directions", L"compass") != L"camera";
    settings.logLevel = static_cast<int>(GetPrivateProfileIntW(L"Debug", L"Log", 1, ini.c_str()));
    settings.testPad = GetPrivateProfileIntW(L"Debug", L"TestPad", 0, ini.c_str()) != 0;
    settings.updateCheck = GetPrivateProfileIntW(L"Update", L"Check", 1, ini.c_str()) != 0;
    settings.updateUrl = settings.testPad ? Util::utf8(readString(ini, L"Update", L"Url", L"")) : std::string();
    settings.padModifier = GetPrivateProfileIntW(L"Gamepad", L"Modifier", 1, ini.c_str()) != 0;
    settings.wallSounds = GetPrivateProfileIntW(L"World", L"WallSounds", 1, ini.c_str()) != 0;
    settings.exploreGuide = GetPrivateProfileIntW(L"World", L"ExploreGuide", 1, ini.c_str()) != 0;
    settings.directOrders = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"World", L"DirectOrders", 1, ini.c_str())), 0, 2);
    settings.crossKey = GetPrivateProfileIntW(L"World", L"CrossKey", 1, ini.c_str()) != 0;
    settings.crossHint = GetPrivateProfileIntW(L"World", L"CrossHint", 1, ini.c_str()) != 0;
    settings.wallVolume = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"World", L"WallVolume", 60, ini.c_str())), 0, 100) / 100.0f;
    settings.worldSounds = GetPrivateProfileIntW(L"Sound", L"WorldSounds", 1, ini.c_str()) != 0;
    settings.soundVolume =std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Sound", L"Volume", 80, ini.c_str())), 0, 100) / 100.0f;
    settings.objectVolume = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Sound", L"ObjectVolume", 100, ini.c_str())), 0, 200) / 100.0f;
    LOG("Config: backend={} language={} hover={} log={}", Util::utf8(backend), Util::utf8(lang), settings.hover,
        settings.logLevel);
}

std::wstring Config::iniPath()
{
    return Util::gameDir() + L"\\Sacred2A11y.ini";
}

int Config::readInt(const wchar_t* section, const wchar_t* key, int def)
{
    return static_cast<int>(GetPrivateProfileIntW(section, key, def, iniPath().c_str()));
}

bool Config::has(const wchar_t* section, const wchar_t* key)
{
    wchar_t buf[8];
    return GetPrivateProfileStringW(section, key, L"", buf, 8, iniPath().c_str()) > 0;
}

void Config::writeInt(const wchar_t* section, const wchar_t* key, int value)
{
    if (!WritePrivateProfileStringW(section, key, std::to_wstring(value).c_str(), iniPath().c_str()))
    {
        LOG("Config: could not write [{}] {} ({})", Util::utf8(section), Util::utf8(key), GetLastError());
    }
}
