#pragma once
// The hero's companions ("Vasallen", "Begleiter", "Diener" in the game's texts): summoned minions, the carrier,
// quest escorts. The game has three orders for them, all of them toggles on keys of its own (range near / medium /
// spread out; attack each his own target / as a group; show the order), and Ctrl + click for "attack this one".
// Built from the game's files and code; see docs/Welt.md "Vasallen" for what was seen in the game.
//
// Shift+B (gamepad: R3 + L3): the companions with their life and distance, and the order they have. A companion
// low on life and one lost are said once. A change of the order is said (the game shows it as a message as well).
namespace Minions
{
    // Once per frame on the game's thread.
    void frame();
    void sayStatus();
}
