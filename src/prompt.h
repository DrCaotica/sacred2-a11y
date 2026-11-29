#pragma once
#include <cstdint>
// The game's interaction hint (ingame_InteractPrompt: "Cross / R1: Öffnen"), shown when the hero stands close to
// something to use. Said when it appears or its word changes, with what is closest to the hero ("Öffnen: Truhe").
namespace Prompt
{
    void frame();
    // The hint is shown and the game has something under the mouse pointer: the hint is about that (with the mouse
    // as the input device the game takes what the pointer is on), and a click where the pointer is acts on it.
    bool underPointer();
    // While the hint is shown: the creature it is about (the one under the mouse pointer; when the game has none
    // there, the nearest friendly one close to the hero). False when the hint is not shown or it is about a thing.
    bool subject(uint32_t& creatureRef);
    // Since when the hint shown now has stood (GetTickCount64), 0 when none is shown.
    unsigned long long since();
}
