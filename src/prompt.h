#pragma once
#include <cstdint>
#include <string>
// The game's interaction hint (ingame_InteractPrompt: "Cross / R1: Öffnen"), shown when the hero stands close to
// something to use. Said when it appears or its word changes, with what it is about ("Öffnen: Truhe"): with the
// gamepad (and with the keyboard when CrossKey makes the hint the gamepad's) the first of the game's candidates,
// with the mouse what the pointer is on; the nearest thing only when the game tells neither.
namespace Prompt
{
    void frame();
    // The hint is shown and the game has something under the mouse pointer: the hint is about that (with the mouse
    // as the input device the game takes what the pointer is on), and a click where the pointer is acts on it.
    // False while the hint is the gamepad's.
    bool underPointer();
    // While the hint is shown: the creature it is about (the game's candidate, or the one under the mouse pointer;
    // when the game tells neither, the nearest friendly one close to the hero). False when the hint is not shown or
    // it is about a thing.
    bool subject(uint32_t& creatureRef);
    // The name of what a ref of the game's stands for (kind 2: a creature or an item of the object manager, 1: a
    // thing of the world list - door, container, soul stone ...). `creature`: the ref again when it is a creature,
    // else 0. False when the mod does not find it; the name stays empty for what it has no name for.
    bool nameOf(uint32_t ref, uint32_t kind, std::string& name, uint32_t& creature);
    // Since when the hint shown now has stood (GetTickCount64), 0 when none is shown.
    unsigned long long since();
}
