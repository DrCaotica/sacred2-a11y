#pragma once
#include "world.h"

#include <cstdint>
#include <vector>

// The game's waypoint graph (pak\navidata.zip, one file per sector and layer: "018_027_B0_navi.obj"), searched on a
// thread of its own. Sections of a file: Sect, Graf, GrNd (nodes: uint32 id, float x, height, y in world
// coordinates), GrEd (edges: uint32 from, to, cost = length * 16), Mesh (the walkable surface, not read yet). The top
// bit of an id marks a node of a neighbouring sector; it is not part of the id.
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
    };
    // The newest answer not taken yet (false: none).
    bool result(Result& out);
}
