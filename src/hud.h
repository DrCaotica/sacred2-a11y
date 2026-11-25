#pragma once
// What the game shows outside of menus: messages that fade in and out ("Spielstand gespeichert"), the loading screen,
// cut scenes (the black bars).
namespace Hud
{
    void frame();
    // The last message, again (Ctrl+F6).
    void sayLastMessage();
    // True while the game shows something to watch, not to play: a cut scene or the intro (black bars, a fade, or the
    // game's HUD hidden with no window open), the loading screen. The mod's sounds are silent then.
    bool quiet();
}
