#pragma once
// The mod's functions on the gamepad: the modifier (R3) held and a button (see padkeys.cpp for the table).
namespace PadKeys
{
    // Once per frame on the game's thread.
    void frame();
}
