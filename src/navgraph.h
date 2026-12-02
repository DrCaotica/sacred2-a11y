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
    // A place no way may pass: a circle on the ground (the volume of a passage, which would take the hero away -
    // out of the cave the exploration leads him through). One the start or the target lies in does not count.
    struct Avoid
    {
        World::Vec3 at;         // its middle (also in height)
        double radius = 0;
        double height = 65;     // it reaches this far up and down from its middle
    };
    // Asks for a way from `from` to `to` on `layer` (the hero position's layer; 0 is the surface, file "B0"). A
    // newer request replaces one still waiting. The answer comes through `result`.
    void request(const World::Vec3& from, const World::Vec3& to, int layer, uint32_t ticket, std::vector<Avoid> avoid = {});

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
    Result searchNow(const World::Vec3& from, const World::Vec3& to, int layer, const std::vector<Avoid>& avoid = {});

    // ---- A whole cave (the exploration guide, Explore) ------------------------------------------------------------
    // The caves of a layer are parts of its graph without an edge between them: the cave the hero is in is the part
    // his nearest node belongs to, together with the parts the passages from it lead to (deeper levels, D1 and D2),
    // and theirs. All of it is in the game's files, whatever the hero has seen of it.
    struct CaveNode
    {
        uint32_t id = 0;            // the node's id in the layer's files
        World::Vec3 p;              // the ground there
        int part = 0;
        uint32_t firstEdge = 0;     // its edges: Cave::edges[firstEdge .. firstEdge + edges)
        uint32_t edges = 0;
    };
    struct CaveEdge
    {
        uint32_t to = 0;            // index into Cave::nodes
        float cost = 0;
    };
    struct CavePart
    {
        int layer = 0;
        uint32_t key = 0;           // the smallest node id: the same whenever this part is built
        uint32_t firstNode = 0;     // its nodes: Cave::nodes[firstNode .. firstNode + nodes)
        uint32_t nodes = 0;
    };
    // A passage out of a part: stepping on `from` puts the hero at `to`.
    struct CaveLink
    {
        World::Vec3 from;
        World::Vec3 to;
        int part = 0;               // the part it leaves
        uint32_t node = 0;          // ... at this node (index)
        int toLayer = 0;            // 0: out to the surface
        int toPart = -1;            // the part it leads to; -1: the surface (or a part beyond the limits)
        uint32_t toNode = 0;        // the node it comes out at (when toPart >= 0)
        double radius = 0;          // how far around `from` stepping takes the hero away
        double height = 0;          // ... and how far up and down from it (0: not known)
    };
    struct PassageEnd
    {
        World::Vec3 from;
        World::Vec3 to;
        int fromLayer = 0;
        int toLayer = 0;
        double radius = 0;
        double height = 0;
    };
    struct Cave
    {
        uint32_t ticket = 0;
        bool found = false;         // false: no node of the graph near the hero
        bool truncated = false;     // a limit was reached: the cave is larger than what is here
        std::vector<CavePart> parts;    // parts[0] is the hero's
        std::vector<CaveNode> nodes;
        std::vector<CaveEdge> edges;
        std::vector<CaveLink> links;
        uint32_t heroNode = 0;
    };
    // Asks for the cave around `hero` on `layer` (not 0); `passages`: all the game's passages between layers. Built
    // on the search's thread, between two way searches. A newer request replaces one still waiting.
    void requestCave(const World::Vec3& hero, int layer, std::vector<PassageEnd> passages, uint32_t ticket);
    bool caveResult(Cave& out);
    // The same at once on the calling thread, and a free line between two points (for tests outside the game).
    Cave caveNow(const World::Vec3& hero, int layer, const std::vector<PassageEnd>& passages);
    bool clearNow(const World::Vec3& a, const World::Vec3& b, int layer);
}
