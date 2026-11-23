#pragma once
// Keyboard state polled once per frame while the game's window has the focus.
namespace Keys
{
    void poll();
    bool down(int vk);
    // Went down since the last poll.
    bool pressed(int vk);
    // Went down, or is held and repeats (like typing).
    bool repeated(int vk);
    bool ctrl();
    bool shift();
    bool alt();
    bool gameHasFocus();
}
