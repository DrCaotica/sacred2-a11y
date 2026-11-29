#pragma once
#include "world.h"

#include <cstdint>
#include <string>
// In the game world: a list of the creatures around the hero, read with the arrow keys (free in the world; the game
// walks with W/S/U/O and turns the camera with A/D). Each one is said with its name in the game's language, whether
// it is an enemy, its direction relative to the camera ("rechts vorn": W walks forward) and its distance.
//
// Up / Down: previous / next (nearest first). Left / Right: group (all, enemies, characters, chests and items). End: the current one again.
namespace Nearby
{
    // Once per frame on the game's thread.
    void frame();
    // What the keys do, for other ways in (the gamepad): next / previous entry, next / previous group, the current
    // entry again, the chosen entry as the guide's target, the camera's facing.
    void step(int delta);
    void switchGroup(int delta);
    void repeat();
    void setTarget();
    void sayFacing();
    // The creature the list's cursor is on (its ref), false when none was chosen.
    bool selected(uint32_t& ref);
    // When the cursor was last put on an entry (GetTickCount64), 0 when nothing is chosen.
    unsigned long long selectedAt();
    // Puts the cursor on a creature (the carrier slave when he comes: J then opens the chest).
    void select(uint32_t ref);
    // The chosen entry when it is a chest or an item: its place and name (false: none, or a creature).
    bool selectedThing(World::Vec3& at, std::string& name);
    // The nearest chest not opened yet or item on the ground within `reach` world units.
    // `key`: as the cursor keeps it (chests carry the bit 0x40000000).
    bool nearestThing(double reach, World::Vec3& at, std::string& name, uint32_t& key);
}
