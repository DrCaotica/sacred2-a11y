#pragma once
#include <cstdint>
// In the game world: a list of the creatures around the hero, read with the arrow keys (free in the world; the game
// walks with W/S/U/O and turns the camera with A/D). Each one is said with its name in the game's language, whether
// it is an enemy, its direction relative to the camera ("rechts vorn": W walks forward) and its distance.
//
// Up / Down: previous / next (nearest first). Left / Right: group (all, enemies, others). End: the current one again.
namespace Nearby
{
    // Once per frame on the game's thread.
    void frame();
    // The creature the list's cursor is on (its ref), false when none was chosen.
    bool selected(uint32_t& ref);
}
