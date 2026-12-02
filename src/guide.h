#pragma once
#include "navgraph.h"
#include "world.h"

#include <cstdint>
#include <string>
#include <vector>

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
    // Forgets the player's target (not what the exploration leads to).
    void clear();
    // The player has set a target (a quest's, one of the list or the map).
    bool active();

    // ---- The exploration guide's own targets (Explore) ------------------------------------------------------------
    // Led to with the same tone and the same ways, but silently: nothing is said when one is set, and the player's
    // own target always comes first (setPlace / setCreature replace it; `active` stays false for it).
    struct Lead
    {
        World::Vec3 at;
        int layer = 0;
        std::string name;
        bool arrive = false;    // true: the chord and "Angekommen" at it; false: a stop on the round, passed in silence
        bool calm = true;       // true: an even, slower tone (the stops of the round lie a few metres apart)
        bool walkInto = false;  // a passage: led right onto it, no arrival
        std::vector<NavGraph::Avoid> avoid;   // places the way must not pass (the other passages' volumes)
    };
    // On the hero's layer only. A new stop while one is led to keeps the old way until the new one is found, so the
    // tone does not jump.
    void lead(const Lead& l);
    void leadCreature(uint32_t ref, const Lead& l);
    void endLead();
    bool leading();
    // How the way to the exploration's target stands.
    struct Progress
    {
        bool settled = false;   // the way search has answered for the target led to now
        bool hasWay = false;
        bool noWay = false;     // ... and found none
        double gap = 0;         // more than 0: the way ends this far before the target
        double endDistance = 0; // from the hero to the way's end
    };
    Progress progress();
    // Changes with every target set or cleared (never 0): to tell whether the target is still the one set.
    uint32_t serial();
    // Says the target: name, direction, distance (the way's length when it is a detour).
    void sayTarget();
    // Once per frame on the game's thread (world only).
    void frame();
    // Where the tone came from in the last frame, along the camera (a unit vector: forward, right). False while
    // nothing is led to or the hero has arrived. (For tests: TestPad walks after it.)
    bool aim(double& forward, double& right);
}
