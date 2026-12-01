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

    // --- The game's own gamepad code, run for a key (CrossKey) ---
    // While set, what the game stores for the hero is its own command and stands as it is (no order of the mod's
    // takes its place); a command with a target is remembered for taken().
    void keyCall(bool on);
    // While set, the command the mouse code stores for the hero in every frame is dropped. In gamepad play the
    // mouse code stores nothing, so a command of the gamepad's code stands until the game takes it; with the
    // keyboard as the device the mouse code would overwrite it in the same frame.
    void dropMouse(bool on);
    // The place in the game's mouse code that stores the hero's command was found (without it dropMouse does
    // nothing).
    bool mouseStoreKnown();
    // Once: the target of the last command stored during a key call - its ref, kind (2 creature or item, 1 thing of
    // the world list) and flags. False when there was none since the last call.
    bool taken(uint32_t& ref, int& kind, uint8_t flags[4]);
    // Log level 2: for so many milliseconds every command stored for the hero and every read of it goes to the log,
    // with the place in the game's code it came from (to compare the gamepad's button with the key).
    void traceFor(unsigned ms);
}
