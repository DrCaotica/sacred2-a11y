#pragma once
#include "world.h"

#include <cstdint>
#include <vector>

// The game's waypoint graph (pak\navidata.zip, one file per sector and layer: "018_027_B0_navi.obj"), searched on a
// thread of its own. Sections of a file: Sect, Graf, GrNd (nodes: uint32 id, float x, height, y in world
// coordinates), GrEd (edges: uint32 from, to, cost = length * 16), Mesh (the walkable surface, not read yet). The top
// bit of an id marks a node of a neighbouring sector; it is not part of the id.
// A target within 30 m is first searched on a fine grid (0.6 m) around the obstacle outlines, straight from the hero:
// the graph's nodes lie about 5 m apart, and a way through them to a chest 4 m away went back to a node first. Farther
// targets go through the graph, joined at the nodes that make the way shortest in all, its ends straightened.
namespace NavGraph
{
    // Asks for a way from `from` to `to` on `layer` (the hero position's layer; 0 is the surface, file "B0"). A
    // newer request replaces one still waiting. The answer comes through `result`.
    void request(const World::Vec3& from, const World::Vec3& to, int layer, uint32_t ticket);

    struct Result
    {
        uint32_t ticket = 0;
        bool found = false;
        std::vector<World::Vec3> points;   // from the start to the goal, start and goal included
        double length = 0;
        // More than 0: the goal itself cannot be reached (it stands on something, behind a fence); the way ends
        // this far before it, at the nearest place that can.
        double gap = 0;
        // The goal lies on another floor than the start (an upper floor, a wall's walk): the way leads up or down.
        bool floors = false;
    };
    // The newest answer not taken yet (false: none).
    bool result(Result& out);
    // The search itself, at once on the calling thread (for tests outside the game).
    Result searchNow(const World::Vec3& from, const World::Vec3& to, int layer);
}
