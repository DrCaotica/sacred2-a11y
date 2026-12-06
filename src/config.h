#pragma once
#include <string>

// Sacred2A11y.ini next to the game's exe. Every setting is documented in the ini written on first start.
namespace Config
{
    enum class Backend { Auto, Nvda, Sapi, Log };

    struct Settings
    {
        Backend backend = Backend::Auto;   // [Speech] Backend = auto | nvda | sapi | log
        std::string languageCode;           // [Speech] Language = auto ("") | de | en | fr | es | it | ru | pl | hu
        int logLevel = 1;                   // [Debug] Log = 0 (quiet) | 1 (speech) | 2 (verbose)
        bool padModifier = true;            // [Gamepad] Modifier = 1: R3 held + a button = the mod's functions
        bool testPad = false;               // [Debug] TestPad = 1: gamepad 0 is a pad driven by a file (tests only)
        bool updateCheck = true;            // [Update] Check = 1: at the start, ask GitHub for a newer version
        std::string updateUrl;              // [Update] Url = another list of releases (tests only, with TestPad=1)
        bool hover = false;                 // [Menu] SpeakHover = 1: what the mouse points at is said too
        bool compass = true;                // [World] Directions = compass (Norden ...) | camera (vorn, links ...)
        bool wallSounds = true;             // [World] WallSounds = 1: walls near the hero sound (V toggles)
        float wallVolume = 0.6f;            // [World] WallVolume = 0..100 (percent)
        // [World] ExploreGuide = 1: in a cave, with no target set, the guide leads once through all of it (Shift+G,
        // R3 + D-pad left toggle)
        bool exploreGuide = true;
        // [Sound] Volume = 0..100: all of the mod's sounds. Like ObjectVolume, WallVolume and WallSounds only the
        // starting value of the menu Barrierefreiheit ([A11y.Volumes]), as long as it has none of its own.
        float soundVolume = 0.8f;
        float objectVolume = 1.0f;          // [Sound] ObjectVolume = 0..200 (percent): the objects' sounds together
        // [World] CrossKey = 1: J in the world is the gamepad's Cross (the game's own code and choice of target);
        // Shift+J is the mod's own order (DirectOrders) | 0: J is the mod's own order, as it was
        bool crossKey = true;
        // [World] CrossHint = 1: with the keyboard the game's interaction hint is the gamepad's (what is close in
        // front of the hero) | 0: it is about what the mouse pointer is on
        bool crossHint = true;
        // [World] DirectOrders (Shift+J; J when CrossKey = 0) = 0: clicks with the mouse | 1: tells the hero
        // directly (items on the screen: the mouse) | 2: always directly
        int directOrders = 1;
        bool worldSounds = true;            // [Sound] WorldSounds = 1: people, enemies, chests, items sound (Shift+V)
    };

    extern Settings settings;
    void load();

    // Sacred2A11y.ini (full path).
    std::wstring iniPath();
    // A number from the ini; `def` when the key is missing.
    int readInt(const wchar_t* section, const wchar_t* key, int def);
    // True when the ini has the key.
    bool has(const wchar_t* section, const wchar_t* key);
    // Writes one key into the ini (the menu's settings); the rest of the file stays as it is.
    void writeInt(const wchar_t* section, const wchar_t* key, int value);
}
