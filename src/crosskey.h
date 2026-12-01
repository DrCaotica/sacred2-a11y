#pragma once
#include <cstdint>

// The gamepad's Cross from the keyboard. With the gamepad the game itself chooses what Cross acts on: it attacks
// the enemy it picks, else uses the first of its candidates (what is close in front of the hero: the one its
// interaction hint is about). That code only works while the gamepad is the input device. For J the mod runs the
// game's own code for Cross - press, hold, release - and lets it find the gamepad as the device for the length of
// each call; the game does not switch devices (no window is rebuilt, the keyboard stays what it is). What the hero
// then does is what Cross makes him do: same target, same command.
namespace CrossKey
{
    // Finds the game's functions and hooks them, all or nothing; false (the log says why): J stays the mod's own.
    bool install();
    bool ready();
    // Once per frame: J is down and meant for the world (false: it is up, or not for the world now).
    void setKey(bool down);
    // A press was handed to the game and is not let go yet.
    bool active();
    // Once per frame on the mod's side: says whom the game's command went to.
    void frame();
    // The first of the game's candidates - what Cross or J would use, what the gamepad's hint is about: its ref, its
    // kind (2 creature or item, 1 thing of the world list) and the kind of hint. False when there is none.
    bool candidate(uint32_t& ref, int& kind, int& type);
    // With the keyboard as the device the game's hint is made the gamepad's (about the first candidate, not about
    // what the mouse pointer is on): [World] CrossHint=1 and the game's function was found.
    bool padHint();
}
