#pragma once
#include <string>

// Sacred2A11y.ini next to the game's exe. Every setting is documented in the ini written on first start.
namespace Config
{
    enum class Backend { Auto, Nvda, Sapi, Log };
    enum class Language { Auto, German, English };

    struct Settings
    {
        Backend backend = Backend::Auto;   // [Speech] Backend = auto | nvda | sapi | log
        Language language = Language::Auto; // [Speech] Language = auto | de | en
        int logLevel = 1;                   // [Debug] Log = 0 (quiet) | 1 (speech) | 2 (verbose)
        bool hover = false;                 // [Menu] SpeakHover = 1: what the mouse points at is said too
        bool compass = true;                // [World] Directions = compass (Norden ...) | camera (vorn, links ...)
        bool wallSounds = true;             // [World] WallSounds = 1: walls near the hero sound (V toggles)
        float wallVolume = 0.6f;            // [World] WallVolume = 0..100 (percent)
        float soundVolume = 0.8f;           // [Sound] Volume = 0..100: all of the mod's sounds
        bool worldSounds = true;            // [Sound] WorldSounds = 1: people, enemies, chests, items sound (Shift+V)
    };

    extern Settings settings;
    void load();
}
