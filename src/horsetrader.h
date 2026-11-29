#pragma once
// The horse trader (trader_horsetrader): one mount is shown at a time - its name (#horse-name), level (#horse-level)
// and values (#dynamic-bonus-stats) - with the buttons #prev and #next (OnPrevHorse / OnNextHorse), the buy button
// (#buy-button: its word and #horse-price) and the close button. The buttons are read by the menu like those of any
// screen; this module says the mount shown: when the window opens and whenever another one is shown.
//
// Written from the window's file on 29.11.2026 and tried with a mock-up only (line "p" of the test pad): nobody has
// been at a horse trader with the mod yet.
namespace Horsetrader
{
    // Once per frame on the game's thread.
    void frame();
    // F6: the mount shown again; false when the horse trader is not shown.
    bool sayCurrent();
    // For tests: shows / closes the game's window filled with made-up values.
    void mock();
}
