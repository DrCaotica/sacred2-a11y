#pragma once
#include <cstdint>

// Orders to the hero without the mouse pointer. Each frame the game stores the hero's input command (message 0x14E
// to the hero: target, place, flags; a left click is the target under the pointer and one flag) and then sends it
// on. The mod hooks the creatures' message function and puts its own command in the stored one's place, so the hero
// acts on a target as on a left click on it - wherever the pointer is, whether or not the target is on the screen.
namespace Order
{
    // Hooks the message function; false when it was not found (the log says why).
    bool install();
    bool ready();
    // The hero acts on the target as on a left click on it, for `frames` frames of the game: the button goes down
    // in the first and is held in the others (an attack goes on while it is held). `target`: the entity; `kind`: 2
    // for an entity of the object manager (creature, item), 1 for a thing of the world list (chest, door);
    // `hostile`: an enemy (the game marks the command so, and the hero attacks).
    bool leftClick(const void* target, uint32_t ref, int kind, bool hostile, int frames);
    // The button stays down on the same target for `frames` more frames; a new click when no order is under way.
    bool hold(const void* target, uint32_t ref, int kind, bool hostile, int frames);
    // Ends an order under way (the key was let go).
    void stop();
    bool active();
    // The target of the game's own gamepad command (Cross / R1: attack, talk, open), as the game last stored it for
    // the hero: its ref and kind (2 creature or item, 1 thing of the world list) and when (GetTickCount64). False
    // when none was seen.
    bool padTarget(uint32_t& ref, int& kind, unsigned long long& tick);
}
