#pragma once
#include <cstdint>

// Where the mod's sounds go: plain stereo or, as the game is set, onto the rear speakers as well.
//
// The game's setting (Optionen -> Audio -> "Anzahl der Lautsprecher"; options.txt, sound.speakers): 0 the system's
// (the Windows output device decides), 1 stereo, 2 four speakers, 3 six (5.1), 4 seven (6.1), 5 eight (7.1),
// 6 nine (8.1). The mod follows it: stereo when the game is set to stereo or the output device has no rear
// speakers (headphones), else its sounds come from where their source is, behind the listener too.
namespace Speakers
{
    constexpr uint32_t kMaxChannels = 16;

    // The game's setting, read again when options.txt changes; -1 when it cannot be read (then as 0).
    int gameSetting();

    // How one output device is used.
    struct Layout
    {
        uint32_t channels = 2;     // the device's channels (the size of a mono voice's output matrix)
        int frontLeft = 0;         // channel indices; -1: none
        int frontRight = 1;
        int rearLeft = -1;
        int rearRight = -1;
        bool surround = false;     // the rear speakers are used
        int setting = 0;           // the game's setting this was made for
    };
    // The layout for a device (its channel count and channel mask, 0 if unknown) with the game's setting now.
    Layout layout(uint32_t channels, uint32_t channelMask);

    // The gains of a mono voice per output channel (`out` holds layout.channels values). `pan`: -1 left .. 1 right;
    // `depth`: 1 ahead .. -1 behind (ignored in stereo). Constant power.
    void gains(const Layout& layout, float pan, float depth, float volume, float* out);
}
