#pragma once
#include "world.h"

#include <cstdint>
#include <string>

// Leading the hero to a target with a tone, along a way through the game's waypoint graph: the ping comes from where
// the way goes on (a few metres ahead on it), faster the shorter the way left, lower when it lies behind. The
// player walks himself (W/S/U/O); the mod only shows the way. Arrived: a chord and the name.
//
// Targets: a creature from the nearby list (Enter; it is followed when it moves), a marker of the world map (Enter).
// Backspace: forget the target. Shift+End: the target with direction, distance and the way's length.
namespace Guide
{
    // A fixed place.
    void setPlace(const World::Vec3& at, const std::string& name);
    // A creature (followed while it lives).
    void setCreature(uint32_t ref, const World::Vec3& at, const std::string& name);
    void clear();
    bool active();
    // Says the target: name, direction, distance (the way's length when it is a detour).
    void sayTarget();
    // Once per frame on the game's thread (world only).
    void frame();
}
