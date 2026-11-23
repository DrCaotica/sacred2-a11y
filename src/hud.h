#pragma once
// What the game shows outside of menus: messages that fade in and out ("Spielstand gespeichert"), the loading screen,
// cut scenes (the black bars).
namespace Hud
{
    void frame();
    // The last message, again (Ctrl+F6).
    void sayLastMessage();
}
