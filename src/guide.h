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
    // "On the hero's layer" (a marker of the map has none of its own).
    constexpr int kHeroLayer = -100;
    // A fixed place. `layer`: 0 the surface, -1 and -2 the caves below it (in the same coordinates). A target on
    // another layer than the hero's is led to through the passages between them (GameData::passages): first to the
    // cave's mouth, inside on to the target.
    void setPlace(const World::Vec3& at, const std::string& name, int layer = kHeroLayer);
    // A creature (followed while it lives).
    void setCreature(uint32_t ref, const World::Vec3& at, const std::string& name, int layer = kHeroLayer);
    // The place just set has no height of its own (a marker of the map, a place of the tables without one): it
    // counts as being at the hero's height, wherever he goes - never as "on another floor".
    void heightUnknown();
    void clear();
    bool active();
    // Changes with every target set or cleared (never 0): to tell whether the target is still the one set.
    uint32_t serial();
    // Says the target: name, direction, distance (the way's length when it is a detour).
    void sayTarget();
    // Once per frame on the game's thread (world only).
    void frame();
}
