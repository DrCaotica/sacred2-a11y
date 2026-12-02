#pragma once
#include "navgraph.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <queue>
#include <vector>

// The round through a cave, as plain arithmetic on NavGraph::Cave (shared by Explore and the test outside the game,
// tools\navtest): what counts as seen, and which node comes next.
namespace ExploreTour
{
    // In world units (40 to the metre).
    constexpr double kSee = 240.0;          // a node this near the hero, with no wall between, is seen (6 m)
    constexpr double kOn = 80.0;            // ... this near, whatever lies between (2 m)
    constexpr double kSeeHeight = 120.0;    // not what lies on another floor
    constexpr float kFar = 1e30f;           // no way
    constexpr uint32_t kNone = 0xffffffff;

    enum State : uint8_t
    {
        Unseen = 0,
        Seen = 1,
        Skipped = 2,    // cannot be reached; still counts as seen when he passes it after all
    };

    using Blocked = std::function<bool(const World::Vec3&, const World::Vec3&)>;

    inline double flat(const World::Vec3& a, const World::Vec3& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // The cave's node the hero stands at: the nearest of his layer with a free line to it and about his height;
    // without one, the nearest. kNone when none lies within `reach`.
    // `door` (per node, null: none): nodes at a passage, taken only when no other is in sight - the nearest node to a
    // hero who has just come in is often one of the tunnel behind the way out, on the other side of its volume.
    inline uint32_t nodeAt(const NavGraph::Cave& c, int layer, const World::Vec3& p, const Blocked& blocked, double reach,
        const std::vector<uint8_t>* door = nullptr)
    {
        // (In sight counts up to 10 m only: where no node near is in sight - a railing, a pillar's outline between -
        // one far off that happens to be took the hero for standing there, and the round went to and fro.)
        constexpr double kSight = 400.0;
        uint32_t best = kNone;      // in sight, not at a passage
        double bestD = std::min(reach, kSight);
        uint32_t seen = kNone;      // in sight
        double seenD = std::min(reach, kSight);
        uint32_t any = kNone;
        double anyD = reach;
        for (const NavGraph::CavePart& part : c.parts)
        {
            if (part.layer != layer)
            {
                continue;
            }
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                const double d = flat(c.nodes[i].p, p);
                if (d < anyD)
                {
                    anyD = d;
                    any = i;
                }
                const bool atDoor = door && (*door)[i];
                if (d < (atDoor ? seenD : bestD) && std::abs(c.nodes[i].p.z - p.z) <= kSeeHeight + 0.1 * d && !blocked(p, c.nodes[i].p))
                {
                    if (d < seenD)
                    {
                        seenD = d;
                        seen = i;
                    }
                    if (!atDoor)
                    {
                        bestD = d;
                        best = i;
                    }
                }
            }
        }
        return best != kNone ? best : seen != kNone ? seen : any;
    }

    // ---- Passages ---------------------------------------------------------------------------------------------------
    // Stepping into a passage's volume takes the hero away (out of the cave, to another level). In the first test in
    // the game the round led to a node 60 units beside a way out, and the hero stood outside after five seconds.
    constexpr double kDoorMargin = 80.0;
    // How far around a passage's place the ways keep out: the box's half side and a little for the hero's own width
    // (the tables give the half diagonal on the ground, `radius`); 45 when they give no size.
    inline double volumeReach(double radius)
    {
        return radius > 0 ? radius * 0.85 : 45.0;
    }
    // A figure standing at height z (its feet; it is about 73 high) is at the volume's height.
    inline bool volumeHeight(const NavGraph::CaveLink& l, double z, double slack)
    {
        return std::abs(z + 36 - l.from.z) <= (l.height > 0 ? l.height : 65.0) + 36 + slack;
    }
    // The straight line between two points on the ground passes through the volume.
    inline bool throughVolume(const NavGraph::CaveLink& l, const World::Vec3& a, const World::Vec3& b)
    {
        if (!volumeHeight(l, (a.z + b.z) / 2, 20))
        {
            return false;
        }
        const double vx = b.x - a.x;
        const double vy = b.y - a.y;
        const double len2 = vx * vx + vy * vy;
        const double t = len2 > 0 ? std::clamp(((l.from.x - a.x) * vx + (l.from.y - a.y) * vy) / len2, 0.0, 1.0) : 0.0;
        return std::hypot(a.x + vx * t - l.from.x, a.y + vy * t - l.from.y) < volumeReach(l.radius);
    }

    // The nodes at a passage (within its volume's reach and a step more, and the one nearest to it): never stops of
    // the round. 1 for those, 0 for the others.
    inline std::vector<uint8_t> doors(const NavGraph::Cave& c)
    {
        std::vector<uint8_t> door(c.nodes.size(), 0);
        for (const NavGraph::CaveLink& l : c.links)
        {
            const NavGraph::CavePart& part = c.parts[static_cast<size_t>(l.part)];
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                if (flat(c.nodes[i].p, l.from) <= l.radius + kDoorMargin && volumeHeight(l, c.nodes[i].p.z, 100))
                {
                    door[i] = 1;
                }
            }
            door[l.node] = 1;
        }
        return door;
    }

    // The edges that pass through a passage's volume (per entry of Cave::edges, 1: shut): walking along one takes
    // the hero away, so the round does not count on them. What lies behind a volume in a corridor is not part of
    // the round: it is reached from the other side, if at all.
    inline std::vector<uint8_t> shutEdges(const NavGraph::Cave& c)
    {
        std::vector<uint8_t> shut(c.edges.size(), 0);
        for (const NavGraph::CaveLink& l : c.links)
        {
            const NavGraph::CavePart& part = c.parts[static_cast<size_t>(l.part)];
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                const NavGraph::CaveNode& n = c.nodes[i];
                for (uint32_t k = n.firstEdge; k < n.firstEdge + n.edges; ++k)
                {
                    if (throughVolume(l, n.p, c.nodes[c.edges[k].to].p))
                    {
                        shut[k] = 1;
                    }
                }
            }
        }
        return shut;
    }

    // What lies behind a passage's volume in a few nodes: the end of the tunnel behind a cave's mouth. The shut edges
    // cut a part into pieces; every piece of at most kStub nodes that is not the part's largest is marked in `door`
    // (no stops). A larger piece behind a volume stays: it may be a real part of the cave (the volumes' size is only
    // estimated), and the round goes there last (see Explore).
    constexpr uint32_t kStub = 12;
    inline void markStubs(const NavGraph::Cave& c, const std::vector<uint8_t>& shut, std::vector<uint8_t>& door)
    {
        std::vector<int> piece(c.nodes.size(), -1);
        std::vector<uint32_t> sizes;
        std::vector<uint32_t> open;
        for (uint32_t start = 0; start < c.nodes.size(); ++start)
        {
            if (piece[start] >= 0)
            {
                continue;
            }
            const int id = static_cast<int>(sizes.size());
            uint32_t size = 0;
            open.assign(1, start);
            piece[start] = id;
            while (!open.empty())
            {
                const uint32_t i = open.back();
                open.pop_back();
                ++size;
                const NavGraph::CaveNode& n = c.nodes[i];
                for (uint32_t k = n.firstEdge; k < n.firstEdge + n.edges; ++k)
                {
                    const uint32_t to = c.edges[k].to;
                    if (!shut[k] && piece[to] < 0)
                    {
                        piece[to] = id;
                        open.push_back(to);
                    }
                }
            }
            sizes.push_back(size);
        }
        for (const NavGraph::CavePart& part : c.parts)
        {
            uint32_t largest = 0;
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                largest = std::max(largest, sizes[static_cast<size_t>(piece[i])]);
            }
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                const uint32_t size = sizes[static_cast<size_t>(piece[i])];
                if (size <= kStub && size < largest)
                {
                    door[i] = 1;
                }
            }
        }
    }

    // The way's length over the cave's edges from a node to every node of its part (kFar: none). `closed`: nodes not
    // walked through and not reached; `shut`: edges not walked (shutEdges); null: none.
    inline std::vector<float> distances(const NavGraph::Cave& c, uint32_t from, const std::vector<uint8_t>* closed = nullptr,
        const std::vector<uint8_t>* shut = nullptr)
    {
        std::vector<float> dist(c.nodes.size(), kFar);
        if (from >= c.nodes.size())
        {
            return dist;
        }
        using Q = std::pair<float, uint32_t>;
        std::priority_queue<Q, std::vector<Q>, std::greater<Q>> open;
        dist[from] = 0;
        open.push({0.0f, from});
        while (!open.empty())
        {
            const auto [d, i] = open.top();
            open.pop();
            if (d > dist[i])
            {
                continue;
            }
            const NavGraph::CaveNode& n = c.nodes[i];
            for (uint32_t k = n.firstEdge; k < n.firstEdge + n.edges; ++k)
            {
                const NavGraph::CaveEdge& e = c.edges[k];
                if ((closed && (*closed)[e.to]) || (shut && (*shut)[k]))
                {
                    continue;
                }
                const float nd = d + e.cost;
                if (nd < dist[e.to])
                {
                    dist[e.to] = nd;
                    open.push({nd, e.to});
                }
            }
        }
        return dist;
    }
    // Marks what the hero sees from where he stands; `seen(index)` is called for every node newly seen.
    inline void look(const NavGraph::Cave& c, int layer, const World::Vec3& hero, std::vector<uint8_t>& state, const Blocked& blocked,
        const std::function<void(uint32_t)>& seen)
    {
        for (const NavGraph::CavePart& part : c.parts)
        {
            if (part.layer != layer)
            {
                continue;
            }
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                if (state[i] == Seen)
                {
                    continue;
                }
                const World::Vec3& p = c.nodes[i].p;
                const double d = flat(p, hero);
                if (d > kSee || std::abs(p.z - hero.z) > kSeeHeight)
                {
                    continue;
                }
                if (d <= kOn || !blocked(hero, p))
                {
                    state[i] = Seen;
                    seen(i);
                }
            }
        }
    }

    // The node to lead to next: of the unseen ones reached (`fromHero`), the nearest - with what lies far from where
    // the round is to end (`fromEnd`, null: nowhere in particular) counted nearer by `weight` of that distance, so a
    // far corner is done before the round comes back past it. kNone: nothing left that can be reached.
    inline uint32_t next(const NavGraph::Cave& c, const std::vector<uint8_t>& state, const std::vector<float>& fromHero,
        const std::vector<float>* fromEnd, double weight = 0.3)
    {
        uint32_t best = kNone;
        double bestScore = 0;
        for (uint32_t i = 0; i < c.nodes.size(); ++i)
        {
            if (state[i] != Unseen || fromHero[i] >= kFar)
            {
                continue;
            }
            double score = fromHero[i];
            if (fromEnd && (*fromEnd)[i] < kFar)
            {
                score -= weight * (*fromEnd)[i];
            }
            if (best == kNone || score < bestScore)
            {
                best = i;
                bestScore = score;
            }
        }
        return best;
    }

    // The same, staying with the stop led to now (`current`, kNone: none) unless it is seen or the new one is less
    // than half as far: a target that changes with every step leads nowhere.
    inline uint32_t choose(const NavGraph::Cave& c, const std::vector<uint8_t>& state, const std::vector<float>& fromHero,
        const std::vector<float>* fromEnd, uint32_t current)
    {
        const uint32_t best = next(c, state, fromHero, fromEnd);
        if (best == kNone)
        {
            return kNone;
        }
        if (current < c.nodes.size() && state[current] == Unseen && fromHero[current] < kFar &&
            fromHero[best] >= 0.5f * fromHero[current])
        {
            return current;
        }
        return best;
    }

    // Where to lead on the way to a node far off: the node of the shortest way to it (by `fromHero`) that lies at most
    // `reach` from the hero - the way search does not look further than a few hundred metres, and a cave's ways
    // wind. The node itself when it is that near (or no way to it is known).
    inline uint32_t toward(const NavGraph::Cave& c, const std::vector<float>& fromHero, uint32_t target, float reach)
    {
        uint32_t at = target;
        for (size_t guard = 0; guard < c.nodes.size() && at < c.nodes.size() && fromHero[at] > reach && fromHero[at] < kFar; ++guard)
        {
            // One node back towards the hero: the neighbour the shortest way comes from.
            const NavGraph::CaveNode& n = c.nodes[at];
            uint32_t prev = kNone;
            float best = fromHero[at];
            for (uint32_t k = n.firstEdge; k < n.firstEdge + n.edges; ++k)
            {
                const uint32_t from = c.edges[k].to;
                if (fromHero[from] < best)
                {
                    best = fromHero[from];
                    prev = from;
                }
            }
            if (prev == kNone)
            {
                break;
            }
            at = prev;
        }
        return at;
    }

    // How much of the cave is seen, in percent of what can be reached.
    inline int percent(const std::vector<uint8_t>& state)
    {
        size_t seen = 0;
        size_t all = 0;
        for (uint8_t s : state)
        {
            seen += s == Seen;
            all += s != Skipped;
        }
        return all ? static_cast<int>(seen * 100 / all) : 100;
    }
}
