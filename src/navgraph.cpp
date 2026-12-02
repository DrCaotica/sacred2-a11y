#include "navgraph.h"
#include "log.h"
#include "obstacles.h"
#include "util.h"

#include <miniz.h>

#include <algorithm>
#include <atomic>
#include <map>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <format>
#include <functional>
#include <mutex>
#include <queue>
#include <set>
#include <thread>
#include <unordered_map>

namespace
{
    struct Edge
    {
        uint32_t to;
        float cost;
    };

    struct Node
    {
        World::Vec3 p;
        std::vector<Edge> edges;
    };

    // ---- Worker state (only the worker thread touches these) --------------------------------------------------
    mz_zip_archive g_zip{};
    bool g_zipOpen = false;
    bool g_zipFailed = false;
    // The graph of each layer by itself: a cave lies under the surface in the same coordinates, and a search that
    // mixed the two led a hero in a cave along the roads above it.
    std::unordered_map<int, std::unordered_map<uint32_t, Node>> g_byLayer;
    std::set<std::tuple<int, int, int>> g_loaded;
    // The obstacle outlines per sector and layer (Mesh IObs / OObs), for straight lines off the graph.
    std::map<std::tuple<int, int, int>, std::vector<Obstacles::Seg>> g_obstacles;

    constexpr uint32_t kIdMask = 0x7fffffff;
    constexpr uint32_t kGoalId = 0xffffffff;    // the target itself in the graph search

    // In world units (40 to the metre).
    constexpr double kCell = 25.0;              // the fine grid's cell (about 0.6 m)
    constexpr double kLocal = 1200.0;           // a target this near (30 m) is searched on the fine grid first
    constexpr double kLocalMargin = 600.0;      // ... which reaches this far beyond the hero and the target
    constexpr double kOwn = 50.0;               // a target's own outline (a chest, a sarcophagus) reaches this far
    constexpr double kTouch = 130.0;            // from this far a cell with a free line to the target has reached it
    constexpr double kTight = 30.0;             // a cell this near an obstacle is walked only when there is no room
    constexpr double kWide = 18.0;              // half the width kept free when the way is straightened
    constexpr double kJoin = 1600.0;            // the graph is joined at a node at most this far (40 m)
    constexpr double kHeight = 150.0;           // obstacles further above or below are another floor
    constexpr double kTrim = 600.0;             // the way's ends are straightened up to this far (15 m)
    // Floors: a house with an upper floor, a wall's walk and a bridge lie over other ground in the same coordinates.
    // What is more than this higher or lower than a point (2.5 m) is not the ground it stands on.
    constexpr double kFloor = 100.0;
    constexpr double kStacked = 300.0;          // ground of another floor this near a point (flat): floors lie over each other there

    // A straight line between two points stays on one floor: no more of a rise than a slope has.
    bool sameFloor(const World::Vec3& a, const World::Vec3& b)
    {
        return std::abs(a.z - b.z) <= 40.0 + 0.05 * std::hypot(a.x - b.x, a.y - b.y);
    }

    std::string layerName(int layer)
    {
        return layer == 0 ? "B0" : std::format("D{}", std::abs(layer));   // the caves are the layers -1, -2: D1, D2
    }

    bool openZip()
    {
        if (g_zipOpen || g_zipFailed)
        {
            return g_zipOpen;
        }
        const std::string path = Util::utf8(Util::gameDir() + L"\\pak\\navidata.zip");
        g_zipOpen = mz_zip_reader_init_file(&g_zip, path.c_str(), 0);
        g_zipFailed = !g_zipOpen;
        LOG("NavGraph: {} {}", path, g_zipOpen ? "opened" : "NOT readable");
        return g_zipOpen;
    }

    template <class T>
    T rd(const uint8_t* p)
    {
        T v;
        std::memcpy(&v, p, sizeof v);
        return v;
    }

    const uint8_t* findTag(const uint8_t* data, size_t size, const char* tag)
    {
        for (size_t i = 0; i + 16 <= size; ++i)
        {
            if (std::memcmp(data + i, tag, 4) == 0)
            {
                return data + i;
            }
        }
        return nullptr;
    }

    void loadSector(int sx, int sy, int layer)
    {
        if (!g_loaded.insert({sx, sy, layer}).second || sx < 0 || sy < 0 || !openZip())
        {
            return;
        }
        auto& g_nodes = g_byLayer[layer];
        const std::string name = std::format("{:03}_{:03}_{}_navi.obj", sx, sy, layerName(layer));
        size_t size = 0;
        auto* data = static_cast<uint8_t*>(mz_zip_reader_extract_file_to_heap(&g_zip, name.c_str(), &size, 0));
        if (!data)
        {
            return;   // no ground there (sea, outside the world)
        }
        if (const uint8_t* nd = findTag(data, size, "GrNd"))
        {
            const uint32_t count = rd<uint32_t>(nd + 12);
            const uint8_t* p = nd + 16;
            for (uint32_t i = 0; i < count && p + 16 <= data + size; ++i, p += 16)
            {
                Node& n = g_nodes[rd<uint32_t>(p) & kIdMask];
                // (The files' heights lie above the ground the figures stand on: Obstacles::kAboveGround.)
                n.p = {rd<float>(p + 4), rd<float>(p + 12), rd<float>(p + 8) - Obstacles::kAboveGround};
            }
        }
        if (const uint8_t* ed = findTag(data, size, "GrEd"))
        {
            const uint32_t count = rd<uint32_t>(ed + 12);
            const uint8_t* p = ed + 16;
            for (uint32_t i = 0; i < count && p + 12 <= data + size; ++i, p += 12)
            {
                const uint32_t from = rd<uint32_t>(p) & kIdMask;
                const uint32_t to = rd<uint32_t>(p + 4) & kIdMask;
                const float cost = static_cast<float>(rd<uint32_t>(p + 8) & kIdMask) / 16.0f;
                // Walked both ways: one edge in sixteen is stored in one direction only (mostly across a sector's
                // border), and a search that may only follow it one way finds no way back.
                g_nodes[from].edges.push_back({to, cost});
                g_nodes[to].edges.push_back({from, cost});
            }
        }
        Obstacles::read(data, size, g_obstacles[{sx, sy, layer}]);
        mz_free(data);
    }

    std::pair<int, int> sectorOf(const World::Vec3& p)
    {
        return {static_cast<int>(std::floor(p.x / World::kSector)), static_cast<int>(std::floor(p.y / World::kSector))};
    }

    void loadAround(const World::Vec3& p, int layer)
    {
        const auto [sx, sy] = sectorOf(p);
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                loadSector(sx + dx, sy + dy, layer);
            }
        }
    }

    double flat(const World::Vec3& a, const World::Vec3& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    bool known(const Node& n)
    {
        return n.p.x != 0 || n.p.y != 0;   // else only an edge's end so far
    }

    // Places no way may pass in the search that runs now (NavGraph::Avoid): circles on the ground.
    std::vector<NavGraph::Avoid> g_avoid;

    // True when the straight line between two points passes through one of them.
    bool touchesAvoided(const World::Vec3& a, const World::Vec3& b)
    {
        for (const NavGraph::Avoid& c : g_avoid)
        {
            // (A figure is about 73 high: its middle against the volume's.)
            if (std::abs((a.z + b.z) / 2 + 36 - c.at.z) > c.height + 56)
            {
                continue;
            }
            const double vx = b.x - a.x;
            const double vy = b.y - a.y;
            const double len2 = vx * vx + vy * vy;
            const double t = len2 > 0 ? std::clamp(((c.at.x - a.x) * vx + (c.at.y - a.y) * vy) / len2, 0.0, 1.0) : 0.0;
            if (std::hypot(a.x + vx * t - c.at.x, a.y + vy * t - c.at.y) < c.radius)
            {
                return true;
            }
        }
        return false;
    }

    // True when an obstacle lies on the straight line between two points.
    bool blocked(const World::Vec3& a, const World::Vec3& b, int layer)
    {
        if (!g_avoid.empty() && touchesAvoided(a, b))
        {
            return true;
        }
        const int x0 = static_cast<int>(std::floor(std::min(a.x, b.x) / World::kSector));
        const int x1 = static_cast<int>(std::floor(std::max(a.x, b.x) / World::kSector));
        const int y0 = static_cast<int>(std::floor(std::min(a.y, b.y) / World::kSector));
        const int y1 = static_cast<int>(std::floor(std::max(a.y, b.y) / World::kSector));
        for (int sx = x0; sx <= x1 && sx - x0 < 3; ++sx)
        {
            for (int sy = y0; sy <= y1 && sy - y0 < 3; ++sy)
            {
                const auto it = g_obstacles.find({sx, sy, layer});
                if (it != g_obstacles.end() && Obstacles::crosses(it->second, a.x, a.y, b.x, b.y, (a.z + b.z) / 2))
                {
                    return true;
                }
            }
        }
        return false;
    }

    // The same with room at both sides (three lines side by side): a way that only just passes a corner is one the
    // player walks into.
    bool blockedWide(const World::Vec3& a, const World::Vec3& b, int layer)
    {
        const double len = flat(a, b);
        if (len < 1)
        {
            return false;
        }
        const double nx = -(b.y - a.y) / len * kWide;
        const double ny = (b.x - a.x) / len * kWide;
        return blocked(a, b, layer) || blocked({a.x + nx, a.y + ny, a.z}, {b.x + nx, b.y + ny, b.z}, layer) ||
               blocked({a.x - nx, a.y - ny, a.z}, {b.x - nx, b.y - ny, b.z}, layer);
    }

    // The point kOwn before the target on the line from `a`: what the target itself blocks (a chest, a jug and a
    // sarcophagus have outlines of their own) does not count as a wall before it.
    World::Vec3 shortOf(const World::Vec3& a, const World::Vec3& target)
    {
        const double d = flat(a, target);
        if (d <= kOwn)
        {
            return a;
        }
        const double t = (d - kOwn) / d;
        return {a.x + (target.x - a.x) * t, a.y + (target.y - a.y) * t, a.z + (target.z - a.z) * t};
    }

    // ---- The fine grid ------------------------------------------------------------------------------------------
    // The obstacles of a rectangle of the world, in buckets, for the many short lines of a search on the fine grid.
    class Field
    {
    public:
        Field(double x0, double y0, double x1, double y1, int layer)
            : m_x0(x0), m_y0(y0), m_w(std::max(1, static_cast<int>((x1 - x0) / kBucket) + 1)),
              m_h(std::max(1, static_cast<int>((y1 - y0) / kBucket) + 1))
        {
            m_buckets.resize(static_cast<size_t>(m_w) * m_h);
            const auto add = [&](const Obstacles::Seg& s) {
                const int bx0 = bucket(std::min(s.ax, s.bx), m_x0, m_w);
                const int bx1 = bucket(std::max(s.ax, s.bx), m_x0, m_w);
                const int by0 = bucket(std::min(s.ay, s.by), m_y0, m_h);
                const int by1 = bucket(std::max(s.ay, s.by), m_y0, m_h);
                if (std::max(s.ax, s.bx) < x0 || std::min(s.ax, s.bx) > x1 || std::max(s.ay, s.by) < y0 || std::min(s.ay, s.by) > y1)
                {
                    return;
                }
                const auto index = static_cast<uint32_t>(m_segs.size());
                m_segs.push_back(s);
                for (int by = by0; by <= by1; ++by)
                {
                    for (int bx = bx0; bx <= bx1; ++bx)
                    {
                        m_buckets[static_cast<size_t>(by) * m_w + bx].push_back(index);
                    }
                }
            };
            for (const auto& [key, list] : g_obstacles)
            {
                if (std::get<2>(key) != layer)
                {
                    continue;
                }
                const double sx0 = std::get<0>(key) * World::kSector;
                const double sy0 = std::get<1>(key) * World::kSector;
                if (sx0 > x1 + 400 || sx0 + World::kSector < x0 - 400 || sy0 > y1 + 400 || sy0 + World::kSector < y0 - 400)
                {
                    continue;   // (an outline may reach a little over its sector's border)
                }
                for (const Obstacles::Seg& s : list)
                {
                    add(s);
                }
            }
            // The places to keep away from, each as an outline of eight sides.
            for (const NavGraph::Avoid& c : g_avoid)
            {
                for (int k = 0; k < 8; ++k)
                {
                    const double a0 = k * 0.7853981633974483;
                    const double a1 = (k + 1) * 0.7853981633974483;
                    add({c.at.x + std::cos(a0) * c.radius, c.at.y + std::sin(a0) * c.radius, c.at.z, c.at.x + std::cos(a1) * c.radius,
                        c.at.y + std::sin(a1) * c.radius, c.at.z});
                }
            }
        }

        size_t size() const { return m_segs.size(); }

        // No obstacle on the line, its ends included (a line that ends on a wall and the next that starts there
        // would else pass through it).
        bool clear(double ax, double ay, double bx, double by, double z) const
        {
            const double dx = bx - ax;
            const double dy = by - ay;
            const int x0 = bucket(std::min(ax, bx), m_x0, m_w), x1 = bucket(std::max(ax, bx), m_x0, m_w);
            const int y0 = bucket(std::min(ay, by), m_y0, m_h), y1 = bucket(std::max(ay, by), m_y0, m_h);
            for (int cy = y0; cy <= y1; ++cy)
            {
                for (int cx = x0; cx <= x1; ++cx)
                {
                    for (uint32_t i : m_buckets[static_cast<size_t>(cy) * m_w + cx])
                    {
                        const Obstacles::Seg& s = m_segs[i];
                        if (std::abs((s.az + s.bz) / 2 - z) > kHeight)
                        {
                            continue;
                        }
                        const double ex = s.bx - s.ax;
                        const double ey = s.by - s.ay;
                        const double den = dx * ey - dy * ex;
                        if (std::abs(den) < 1e-9)
                        {
                            continue;   // parallel
                        }
                        const double qx = s.ax - ax;
                        const double qy = s.ay - ay;
                        const double t = (qx * ey - qy * ex) / den;   // along the line
                        const double u = (qx * dy - qy * dx) / den;   // along the obstacle
                        if (t >= 0 && t <= 1 && u >= -0.001 && u <= 1.001)
                        {
                            return false;
                        }
                    }
                }
            }
            return true;
        }

        // With room at both sides.
        bool clearWide(double ax, double ay, double bx, double by, double z) const
        {
            const double len = std::hypot(bx - ax, by - ay);
            if (len < 1)
            {
                return true;
            }
            const double nx = -(by - ay) / len * kWide;
            const double ny = (bx - ax) / len * kWide;
            return clear(ax, ay, bx, by, z) && clear(ax + nx, ay + ny, bx + nx, by + ny, z) &&
                   clear(ax - nx, ay - ny, bx - nx, by - ny, z);
        }

        // An obstacle within `r` of the point.
        bool near(double x, double y, double z, double r) const
        {
            const int x0 = bucket(x - r, m_x0, m_w), x1 = bucket(x + r, m_x0, m_w);
            const int y0 = bucket(y - r, m_y0, m_h), y1 = bucket(y + r, m_y0, m_h);
            for (int cy = y0; cy <= y1; ++cy)
            {
                for (int cx = x0; cx <= x1; ++cx)
                {
                    for (uint32_t i : m_buckets[static_cast<size_t>(cy) * m_w + cx])
                    {
                        const Obstacles::Seg& s = m_segs[i];
                        if (std::abs((s.az + s.bz) / 2 - z) > kHeight)
                        {
                            continue;
                        }
                        const double ex = s.bx - s.ax;
                        const double ey = s.by - s.ay;
                        const double len2 = ex * ex + ey * ey;
                        const double t = len2 > 0 ? std::clamp(((x - s.ax) * ex + (y - s.ay) * ey) / len2, 0.0, 1.0) : 0.0;
                        if (std::hypot(s.ax + ex * t - x, s.ay + ey * t - y) < r)
                        {
                            return true;
                        }
                    }
                }
            }
            return false;
        }

    private:
        static constexpr double kBucket = 100.0;
        static int bucket(double v, double origin, int count)
        {
            return std::clamp(static_cast<int>(std::floor((v - origin) / kBucket)), 0, count - 1);
        }
        double m_x0, m_y0;
        int m_w, m_h;
        std::vector<Obstacles::Seg> m_segs;
        std::vector<std::vector<uint32_t>> m_buckets;
    };

    // A search over the cells of a fine grid laid from `origin` (cell 0,0) over the rectangle x0..x1, y0..y1, around
    // the obstacles; cells close to an obstacle cost three times their length, so the way keeps to the middle of a
    // door or a lane where there is room. `goal(place, cost)` ends it; `ahead(place)` is the least that is left from a
    // place (0: none known). `path` gets the cells from the origin (left out) to the goal's. Not found: `closest` is the
    // cell reached that `rank` puts lowest, with its way.
    struct Grid
    {
        const Field& field;
        World::Vec3 origin;
        double x0, y0, x1, y1;
        std::function<double(double, double)> heightAt;

        bool search(const std::function<bool(const World::Vec3&)>& goal, const std::function<double(const World::Vec3&)>& ahead,
            const std::function<double(const World::Vec3&)>& rank, std::vector<World::Vec3>& path, bool& reached) const
        {
            const int ix0 = static_cast<int>(std::floor((x0 - origin.x) / kCell));
            const int iy0 = static_cast<int>(std::floor((y0 - origin.y) / kCell));
            const int w = static_cast<int>(std::ceil((x1 - origin.x) / kCell)) - ix0 + 1;
            const int h = static_cast<int>(std::ceil((y1 - origin.y) / kCell)) - iy0 + 1;
            if (w <= 0 || h <= 0 || ix0 > 0 || iy0 > 0 || ix0 + w <= 0 || iy0 + h <= 0 || static_cast<int64_t>(w) * h > 400000)
            {
                return false;
            }
            const auto at = [&](int i) {
                const double x = origin.x + (i % w + ix0) * kCell;
                const double y = origin.y + (i / w + iy0) * kCell;
                return World::Vec3{x, y, heightAt(x, y)};
            };
            std::vector<float> cost(static_cast<size_t>(w) * h, -1.0f);
            std::vector<int> came(static_cast<size_t>(w) * h, -1);
            std::vector<int8_t> tight(static_cast<size_t>(w) * h, -1);
            using Q = std::pair<double, int>;
            std::priority_queue<Q, std::vector<Q>, std::greater<Q>> open;
            const int first = -iy0 * w - ix0;
            cost[first] = 0;
            open.push({ahead(origin), first});
            static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
            static const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
            int end = -1;
            int best = first;
            double bestRank = rank(origin);
            reached = false;
            while (!open.empty())
            {
                const auto [f, i] = open.top();
                open.pop();
                const World::Vec3 here = at(i);
                const double c = cost[i];
                if (f > c + ahead(here) + 0.01)
                {
                    continue;   // an older entry
                }
                if (goal(here))
                {
                    end = i;
                    reached = true;
                    break;
                }
                if (const double r = rank(here); r < bestRank)
                {
                    bestRank = r;
                    best = i;
                }
                const int cx = i % w;
                const int cy = i / w;
                for (int d = 0; d < 8; ++d)
                {
                    const int nx = cx + dx[d];
                    const int ny = cy + dy[d];
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h)
                    {
                        continue;
                    }
                    const int j = ny * w + nx;
                    const World::Vec3 there = at(j);
                    if (tight[j] < 0)
                    {
                        tight[j] = field.near(there.x, there.y, there.z, kTight) ? 1 : 0;
                    }
                    const double step = (d < 4 ? kCell : kCell * 1.41421356) * (tight[j] ? 3.0 : 1.0);
                    if (cost[j] >= 0 && cost[j] <= c + step)
                    {
                        continue;
                    }
                    if (!field.clear(here.x, here.y, there.x, there.y, (here.z + there.z) / 2))
                    {
                        continue;
                    }
                    cost[j] = static_cast<float>(c + step);
                    came[j] = i;
                    open.push({c + step + ahead(there), j});
                }
            }
            if (end < 0)
            {
                end = best;
            }
            std::vector<World::Vec3> cells;
            for (int i = end; i != first && i >= 0; i = came[i])
            {
                cells.push_back(at(i));
            }
            std::reverse(cells.begin(), cells.end());
            // Straighten: from each kept point on to the farthest cell still in plain sight, with room at both sides.
            World::Vec3 from = origin;
            size_t k = 0;
            while (k < cells.size())
            {
                size_t far = k;
                for (size_t m = cells.size(); m-- > k + 1;)
                {
                    if (field.clearWide(from.x, from.y, cells[m].x, cells[m].y, (from.z + cells[m].z) / 2))
                    {
                        far = m;
                        break;
                    }
                }
                path.push_back(cells[far]);
                from = cells[far];
                k = far + 1;
            }
            return true;
        }
    };

    // A target near the hero: the way to it on the fine grid, around whatever stands between - no need to go to a
    // node of the graph (they lie about 5 m apart, often behind the hero) and back. `gap`: how far before the target
    // the way ends when the target cannot be reached (it stands on something, behind a fence without a gate near).
    bool local(const World::Vec3& from, const World::Vec3& to, int layer, std::vector<World::Vec3>& path, double& gap)
    {
        const double x0 = std::min(from.x, to.x) - kLocalMargin, x1 = std::max(from.x, to.x) + kLocalMargin;
        const double y0 = std::min(from.y, to.y) - kLocalMargin, y1 = std::max(from.y, to.y) + kLocalMargin;
        const Field field(x0 - 100, y0 - 100, x1 + 100, y1 + 100, layer);
        const double span = std::max(1.0, flat(from, to));
        // The ground's height between the two (obstacles of another floor do not count).
        const auto heightAt = [&](double x, double y) {
            const double t = std::clamp(((x - from.x) * (to.x - from.x) + (y - from.y) * (to.y - from.y)) / (span * span), 0.0, 1.0);
            return from.z + (to.z - from.z) * t;
        };
        const Grid grid{field, from, x0, y0, x1, y1, heightAt};
        const auto goal = [&](const World::Vec3& p) {
            const double d = flat(p, to);
            if (d <= kOwn)
            {
                return true;
            }
            if (d > kTouch)
            {
                return false;
            }
            const World::Vec3 e = shortOf(p, to);
            return field.clear(p.x, p.y, e.x, e.y, (p.z + to.z) / 2);
        };
        const auto ahead = [&](const World::Vec3& p) { return std::max(0.0, flat(p, to) - kTouch); };
        const auto rank = [&](const World::Vec3& p) { return flat(p, to); };
        bool reached = false;
        std::vector<World::Vec3> cells;
        if (!grid.search(goal, ahead, rank, cells, reached))
        {
            return false;
        }
        const double left = cells.empty() ? flat(from, to) : flat(cells.back(), to);
        if (!reached && left > std::min(320.0, flat(from, to) * 0.6))
        {
            LOG("NavGraph: no way on the fine grid from ({:.0f},{:.0f}) to ({:.0f},{:.0f}): {:.0f} short ({} obstacles near)",
                from.x, from.y, to.x, to.y, left, field.size());
            return false;   // not even close: try the graph
        }
        gap = reached ? 0.0 : left;
        path = std::move(cells);
        LOG("NavGraph: fine grid from ({:.0f},{:.0f}) to ({:.0f},{:.0f}): {} points{} ({} obstacles near)", from.x, from.y,
            to.x, to.y, path.size(), reached ? "" : std::format(", ends {:.0f} before the target", left), field.size());
        return true;
    }

    // Where a point can join the graph: a node and the way's length to it.
    struct Join
    {
        uint32_t node = 0;
        double cost = 0;
    };

    // The nodes near a point reached from it in a straight line without an obstacle between: of the nearest few
    // (preferring about the same height: a cellar or a bridge lies over other ground). `target`: the point is a
    // target, whose own outline does not count.
    std::vector<Join> joins(const World::Vec3& p, int layer, bool target, double& nearestDistance, std::vector<Join>& all)
    {
        auto& g_nodes = g_byLayer[layer];
        constexpr size_t kCandidates = 16;
        // Of the point's own floor (a figure on an upper floor is not reached from the node under it); only where
        // there is none of it near, any.
        std::vector<std::pair<double, uint32_t>> near;
        for (const bool anyFloor : {false, true})
        {
            for (const auto& [id, n] : g_nodes)
            {
                if (!known(n) || n.edges.empty())
                {
                    continue;   // (a node without an edge leads nowhere)
                }
                const double d = flat(n.p, p);
                if (d < kJoin && (anyFloor || std::abs(n.p.z - p.z) <= kFloor + 0.1 * d))
                {
                    near.push_back({d + std::abs(n.p.z - p.z) * 2, id});
                }
            }
            if (!near.empty())
            {
                break;
            }
        }
        std::vector<Join> out;
        nearestDistance = -1;
        if (near.empty())
        {
            return out;
        }
        const size_t n = std::min(kCandidates, near.size());
        std::partial_sort(near.begin(), near.begin() + static_cast<ptrdiff_t>(n), near.end());
        nearestDistance = flat(g_nodes[near.front().second].p, p);
        for (size_t i = 0; i < n; ++i)
        {
            const World::Vec3& q = g_nodes[near[i].second].p;
            const bool free = target ? !blocked(q, shortOf(q, p), layer) : !blocked(p, q, layer);
            if (free)
            {
                out.push_back({near[i].second, flat(q, p)});
            }
            all.push_back({near[i].second, flat(q, p) * (free ? 1.0 : 2.0)});
        }
        return out;
    }

    // Out of a room: no node of the graph in plain sight (inside a house the graph has none, and the straight line to
    // the nearest crosses walls). A search on the fine grid around the point, around the obstacles, to the first cell
    // from which a node is in plain sight. `path` gets the way from the point (left out) to that cell.
    bool escape(const World::Vec3& p, int layer, std::vector<World::Vec3>& path, Join& join)
    {
        auto& g_nodes = g_byLayer[layer];
        constexpr double kRadius = 1000.0;   // 25 m
        constexpr double kSee = 600.0;       // a node this near a cell, in plain sight, ends the search
        const Field field(p.x - kRadius - kSee - 100, p.y - kRadius - kSee - 100, p.x + kRadius + kSee + 100,
            p.y + kRadius + kSee + 100, layer);
        std::vector<std::pair<uint32_t, World::Vec3>> nodes;
        for (const auto& [id, n] : g_nodes)
        {
            if (known(n) && flat(n.p, p) < kRadius + kSee && std::abs(n.p.z - p.z) < kFloor + 20)
            {
                nodes.push_back({id, n.p});
            }
        }
        if (nodes.empty())
        {
            return false;
        }
        uint32_t seen = 0;
        double seenAt = 0;
        const auto goal = [&](const World::Vec3& here) {
            double best = kSee;
            for (const auto& [id, q] : nodes)
            {
                const double d = flat(q, here);
                if (d < best && field.clear(here.x, here.y, q.x, q.y, (here.z + q.z) / 2))
                {
                    best = d;
                    seen = id;
                }
            }
            seenAt = best;
            return seen != 0;
        };
        const Grid grid{field, p, p.x - kRadius, p.y - kRadius, p.x + kRadius, p.y + kRadius, [&](double, double) { return p.z; }};
        bool reached = false;
        std::vector<World::Vec3> cells;
        if (!grid.search(goal, [](const World::Vec3&) { return 0.0; }, [](const World::Vec3&) { return 0.0; }, cells, reached) ||
            !reached)
        {
            LOG("NavGraph: no way out of the enclosed place at ({:.0f},{:.0f}) ({} obstacles near)", p.x, p.y, field.size());
            return false;
        }
        double length = seenAt;
        World::Vec3 last = p;
        for (const World::Vec3& c : cells)
        {
            length += flat(last, c);
            last = c;
        }
        path = std::move(cells);
        join = {seen, length};
        LOG("NavGraph: way out of the enclosed place at ({:.0f},{:.0f}): {} points, {:.0f} long, {} obstacles near", p.x, p.y,
            path.size(), length, field.size());
        return true;
    }

    NavGraph::Result search(const World::Vec3& from, const World::Vec3& target, int layer, bool fineFirst)
    {
        NavGraph::Result r;
        World::Vec3 to = target;
        loadAround(from, layer);
        loadAround(to, layer);
        auto& g_nodes = g_byLayer[layer];
        // A target whose height is not known (a place of the map or the tables carries the hero's) gets the ground's:
        // the height of the node nearest to it.
        {
            double best = 400.0;
            double z = to.z;
            bool level = false;
            for (const auto& [id, n] : g_nodes)
            {
                if (!known(n))
                {
                    continue;
                }
                const double d = flat(n.p, to);
                if (d < 400.0 && std::abs(n.p.z - to.z) < kHeight)
                {
                    level = true;   // ground at about its height: the height is right
                    break;
                }
                if (d < best)
                {
                    best = d;
                    z = n.p.z;
                }
            }
            if (!level)
            {
                to.z = z;
            }
        }
        // 1. Near: straight there on the fine grid. Not to another floor: the grid is flat, and its way to a figure on
        // the upper floor of a house ended on the ground under it ("arrived", with nobody there). Another floor: the
        // target is higher or lower than the hero, and at one of the two there is ground at both heights. The game's
        // waypoints know the stairs.
        const double straight = flat(from, to);
        bool floors = false;
        if (std::abs(from.z - to.z) > kFloor)
        {
            for (const auto& [id, n] : g_nodes)
            {
                if (!known(n))
                {
                    continue;
                }
                if ((flat(n.p, to) < kStacked && std::abs(n.p.z - from.z) <= kFloor) ||
                    (flat(n.p, from) < kStacked && std::abs(n.p.z - to.z) <= kFloor))
                {
                    floors = true;
                    break;
                }
            }
            if (floors)
            {
                LOG("NavGraph: the target at ({:.0f},{:.0f},{:.0f}) is on another floor than ({:.0f},{:.0f},{:.0f}): through the waypoints",
                    to.x, to.y, to.z, from.x, from.y, from.z);
            }
        }
        r.floors = floors;
        if (fineFirst && straight <= kLocal && !floors)
        {
            std::vector<World::Vec3> cells;
            double gap = 0;
            if (local(from, to, layer, cells, gap))
            {
                r.points.push_back(from);
                r.points.insert(r.points.end(), cells.begin(), cells.end());
                if (gap == 0)
                {
                    r.points.push_back(to);
                }
                for (size_t i = 1; i < r.points.size(); ++i)
                {
                    r.length += flat(r.points[i - 1], r.points[i]);
                }
                r.gap = gap;
                r.found = true;
                return r;
            }
        }
        // 2. Through the graph, joined at the nodes that make the shortest way in all (not simply the nearest: that
        // one is as often behind the hero as ahead of him).
        double ds = -1;
        double dg = -1;
        std::vector<Join> allStarts;
        std::vector<Join> allGoals;
        std::vector<Join> starts = joins(from, layer, false, ds, allStarts);
        std::vector<Join> goals = joins(to, layer, true, dg, allGoals);
        if (ds < 0 || dg < 0)
        {
            LOG("NavGraph: no node of the graph within {:.0f} of {} ({:.0f},{:.0f})", kJoin, ds < 0 ? "the hero" : "the target",
                ds < 0 ? from.x : to.x, ds < 0 ? from.y : to.y);
            return r;
        }
        // In a house: first out of it (and at the other end into it).
        std::vector<World::Vec3> out;
        std::vector<World::Vec3> in;
        if (starts.empty())
        {
            Join j;
            if (escape(from, layer, out, j))
            {
                starts.push_back(j);
            }
        }
        if (goals.empty())
        {
            Join j;
            if (escape(to, layer, in, j))
            {
                goals.push_back(j);
                std::reverse(in.begin(), in.end());   // from the cell in sight of the node towards the goal
            }
        }
        // Still none: the nearest nodes, through whatever lies between.
        if (starts.empty())
        {
            starts = allStarts;
        }
        if (goals.empty())
        {
            goals = allGoals;
        }
        struct Open
        {
            double f;
            double g;
            uint32_t id;
            bool operator>(const Open& o) const { return f > o.f; }
        };
        std::unordered_map<uint32_t, double> cost;
        std::unordered_map<uint32_t, uint32_t> came;
        size_t expanded = 0;
        bool found = false;
        // No way is looked for further than this: a search that finds none would else read the whole world (it took
        // a minute and a half once, with the guide silent about it).
        const double limit = straight * 4 + 12000;
        const auto run = [&]() {
        cost.clear();
        came.clear();
        expanded = 0;
        found = false;
        std::unordered_map<uint32_t, double> goalCost;
        for (const Join& j : goals)
        {
            goalCost[j.node] = j.cost;
        }
        std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
        for (const Join& j : starts)
        {
            open.push({j.cost + flat(g_nodes[j.node].p, to), j.cost, j.node});
            cost[j.node] = j.cost;
            came[j.node] = j.node;
        }
        while (!open.empty() && expanded < 150000)
        {
            const Open cur = open.top();
            open.pop();
            if (cur.g > cost[cur.id])
            {
                continue;
            }
            if (cur.id == kGoalId)
            {
                found = true;
                break;
            }
            ++expanded;
            if (const auto gc = goalCost.find(cur.id); gc != goalCost.end())
            {
                const double g = cur.g + gc->second;
                const auto c = cost.find(kGoalId);
                if (c == cost.end() || g < c->second)
                {
                    cost[kGoalId] = g;
                    came[kGoalId] = cur.id;
                    open.push({g, g, kGoalId});
                }
            }
            // Some edges across a sector's border are stored only in the neighbour's file: read the sectors
            // around every node reached (each file once).
            loadAround(g_nodes[cur.id].p, layer);
            // Copy: loading a sector may add nodes and move the map's storage.
            const World::Vec3 here = g_nodes[cur.id].p;
            const std::vector<Edge> edges = g_nodes[cur.id].edges;
            for (const Edge& e : edges)
            {
                const auto it = g_nodes.find(e.to);
                if (it == g_nodes.end() || !known(it->second))
                {
                    continue;
                }
                const World::Vec3 there = it->second.p;
                if (!g_avoid.empty() && touchesAvoided(here, there))
                {
                    continue;
                }
                const double step = std::max<double>(e.cost, flat(here, there));
                const double g = cur.g + step;
                const double f = g + flat(there, to);
                if (f > limit)
                {
                    continue;
                }
                const auto c = cost.find(e.to);
                if (c == cost.end() || g < c->second)
                {
                    cost[e.to] = g;
                    came[e.to] = cur.id;
                    open.push({f, g, e.to});
                }
            }
        }
        LOG("NavGraph: search from ({:.0f},{:.0f}) to ({:.0f},{:.0f}) layer {}: {} after {} nodes ({} known); {} / {} joins, nearest nodes {:.0f} / {:.0f}",
            from.x, from.y, to.x, to.y, layer, found ? "found" : "NO WAY", expanded, g_nodes.size(), starts.size(), goals.size(), ds, dg);
        };
        run();
        if (!found && (starts.size() < allStarts.size() || goals.size() < allGoals.size()))
        {
            // The nodes in plain sight were of a part of the graph that leads nowhere (a few nodes on a wall or a
            // rock have no edge to the rest): once more from all the nodes near, through what lies between.
            if (out.empty())
            {
                starts = allStarts;
            }
            if (in.empty())
            {
                goals = allGoals;
            }
            run();
        }
        if (!found)
        {
            return r;
        }
        std::vector<World::Vec3> back;
        for (uint32_t id = came[kGoalId];; id = came[id])
        {
            back.push_back(g_nodes[id].p);
            if (came[id] == id)
            {
                break;
            }
        }
        std::vector<World::Vec3> pts;
        pts.push_back(from);
        pts.insert(pts.end(), out.begin(), out.end());
        const size_t firstNode = pts.size();
        pts.insert(pts.end(), back.rbegin(), back.rend());
        const size_t afterNodes = pts.size();
        pts.insert(pts.end(), in.begin(), in.end());
        pts.push_back(to);
        // Straighten the ends: from the hero to the farthest node of the first stretch in plain sight (with room at
        // both sides), and the same from the target back. The middle stays on the game's own waypoints.
        size_t skipTo = firstNode;
        if (out.empty())
        {
            double along = 0;
            for (size_t i = firstNode; i < afterNodes; ++i)
            {
                along += flat(pts[i - 1], pts[i]);
                if (along > kTrim * 1.5)
                {
                    break;
                }
                if (flat(from, pts[i]) < kTrim && sameFloor(from, pts[i]) && !blockedWide(from, pts[i], layer))
                {
                    skipTo = i;
                }
            }
        }
        size_t keepTo = afterNodes;   // one past the last node kept
        if (in.empty())
        {
            double along = 0;
            for (size_t i = afterNodes; i-- > skipTo + 1;)
            {
                along += flat(pts[i], pts[i + 1]);
                if (along > kTrim * 1.5)
                {
                    break;
                }
                if (flat(pts[i - 1], to) < kTrim && sameFloor(pts[i - 1], to) && !blockedWide(pts[i - 1], shortOf(pts[i - 1], to), layer))
                {
                    keepTo = i;
                }
            }
        }
        r.points.push_back(from);
        r.points.insert(r.points.end(), out.begin(), out.end());
        r.points.insert(r.points.end(), pts.begin() + static_cast<ptrdiff_t>(skipTo), pts.begin() + static_cast<ptrdiff_t>(std::max(keepTo, skipTo + 1)));
        r.points.insert(r.points.end(), in.begin(), in.end());
        r.points.push_back(to);
        for (size_t i = 1; i < r.points.size(); ++i)
        {
            r.length += flat(r.points[i - 1], r.points[i]);
        }
        r.found = true;
        return r;
    }

    // The fine grid's cells are 0.6 m apart and do not get into a passage narrower than that: a chest in a cave stood
    // at the end of a nook half a metre wide, the grid's way ended at the wall 2.4 m before it, and the guide led
    // into the wall. The game's own waypoints go into such a nook, so when the grid ends short of the target the
    // graph is asked as well, and its way taken when its last waypoint lies nearer to the target.
    NavGraph::Result searchBoth(const World::Vec3& from, const World::Vec3& target, int layer);
    uint32_t nearestNode(const World::Vec3& p, int layer, double reach, double height);

    // `avoid`: places the way must not pass. Not one the start lies in (the hero has to get out of it), and not
    // one around the target itself.
    NavGraph::Result search(const World::Vec3& from, const World::Vec3& target, int layer, const std::vector<NavGraph::Avoid>& avoid)
    {
        g_avoid.clear();
        // (Nor one well above or below both ends: a passage at the top of stairs is not in the way of the corridor
        // under it. The fine grid knows no heights but those between the ends.)
        const double low = std::min(from.z, target.z) - 100;
        const double high = std::max(from.z, target.z) + 100;
        for (const NavGraph::Avoid& c : avoid)
        {
            if (flat(c.at, from) > c.radius && flat(c.at, target) > c.radius + 20 && high + 36 > c.at.z - c.height - 56 &&
                low + 36 < c.at.z + c.height + 56)
            {
                g_avoid.push_back(c);
            }
        }
        NavGraph::Result r = searchBoth(from, target, layer);
        g_avoid.clear();
        return r;
    }

    NavGraph::Result searchBoth(const World::Vec3& from, const World::Vec3& target, int layer)
    {
        NavGraph::Result near = search(from, target, layer, true);
        if (!near.found || near.gap < 60)
        {
            return near;
        }
        NavGraph::Result far = search(from, target, layer, false);
        // The target is one of the game's own waypoints (a stop of the exploration's round): the graph's way gets
        // right to it, whatever its last corner before it is.
        if (far.found && nearestNode(target, layer, 5.0, kHeight) != 0xffffffff)
        {
            LOG("NavGraph: the fine grid ends {:.0f} before the target, which is a waypoint: the graph's way", near.gap);
            return far;
        }
        if (far.found && far.points.size() >= 3)
        {
            const double left = flat(far.points[far.points.size() - 2], far.points.back());
            if (left < near.gap - 20)
            {
                LOG("NavGraph: the fine grid ends {:.0f} before the target, the graph's last waypoint {:.0f}: the graph's way",
                    near.gap, left);
                return far;
            }
        }
        return near;
    }

    // ---- A whole cave ---------------------------------------------------------------------------------------------
    constexpr size_t kMaxCaveNodes = 8000;      // the largest cave of the game has about 3500 over all its levels
    constexpr size_t kMaxCaveParts = 16;
    constexpr double kPassageNear = 300.0;      // a passage belongs to the part whose node lies this near it
    constexpr double kPassageHeight = 250.0;
    constexpr size_t kSmallPart = 16;           // fewer nodes: a few stray ones on a rock or a wall, not a cave

    uint64_t caveKey(int layer, uint32_t id)
    {
        return (static_cast<uint64_t>(static_cast<uint32_t>(layer + 64)) << 32) | id;
    }

    // The node of a layer's graph nearest to a point (one with edges), within `reach` on the ground; 0xffffffff: none.
    uint32_t nearestNode(const World::Vec3& p, int layer, double reach, double height)
    {
        auto& g_nodes = g_byLayer[layer];
        uint32_t best = 0xffffffff;
        double bestD = reach;
        for (const auto& [id, n] : g_nodes)
        {
            if (!known(n) || n.edges.empty() || std::abs(n.p.z - p.z) > height)
            {
                continue;
            }
            const double d = flat(n.p, p);
            if (d < bestD)
            {
                bestD = d;
                best = id;
            }
        }
        return best;
    }

    // Every node reached from `start` over the graph's edges, in the order found (at most `room` of them; `cut`: there
    // were more). The sectors around each node are read on the way: some edges are stored only in a neighbour's file.
    std::vector<uint32_t> flood(uint32_t start, int layer, size_t room, bool& cut)
    {
        auto& g_nodes = g_byLayer[layer];
        std::vector<uint32_t> order;
        std::unordered_map<uint32_t, bool> seen;
        std::queue<uint32_t> open;
        open.push(start);
        seen[start] = true;
        while (!open.empty())
        {
            const uint32_t id = open.front();
            open.pop();
            if (order.size() >= room)
            {
                cut = true;
                break;
            }
            order.push_back(id);
            loadAround(g_nodes[id].p, layer);
            // Copy: loading a sector may add nodes and move the map's storage.
            const std::vector<Edge> edges = g_nodes[id].edges;
            for (const Edge& e : edges)
            {
                const auto it = g_nodes.find(e.to);
                if (it == g_nodes.end() || !known(it->second) || seen[e.to])
                {
                    continue;
                }
                seen[e.to] = true;
                open.push(e.to);
            }
        }
        return order;
    }

    NavGraph::Cave buildCave(const World::Vec3& hero, int layer, const std::vector<NavGraph::PassageEnd>& passages)
    {
        NavGraph::Cave cave;
        std::unordered_map<uint64_t, uint32_t> index;   // layer and node id -> index into cave.nodes
        // Adds the part a node belongs to (unless it is there already); the node's index, 0xffffffff when there was
        // no room for it.
        const auto addPart = [&](uint32_t start, int partLayer) -> uint32_t {
            if (const auto it = index.find(caveKey(partLayer, start)); it != index.end())
            {
                return it->second;
            }
            if (cave.parts.size() >= kMaxCaveParts || cave.nodes.size() >= kMaxCaveNodes)
            {
                cave.truncated = true;
                return 0xffffffff;
            }
            bool cut = false;
            const std::vector<uint32_t> ids = flood(start, partLayer, kMaxCaveNodes - cave.nodes.size(), cut);
            cave.truncated |= cut;
            auto& g_nodes = g_byLayer[partLayer];
            NavGraph::CavePart part;
            part.layer = partLayer;
            part.firstNode = static_cast<uint32_t>(cave.nodes.size());
            part.nodes = static_cast<uint32_t>(ids.size());
            part.key = 0xffffffff;
            const int partIndex = static_cast<int>(cave.parts.size());
            for (uint32_t id : ids)
            {
                part.key = std::min(part.key, id);
                index[caveKey(partLayer, id)] = static_cast<uint32_t>(cave.nodes.size());
                NavGraph::CaveNode n;
                n.id = id;
                n.p = g_nodes[id].p;
                n.part = partIndex;
                cave.nodes.push_back(n);
            }
            // The edges, each neighbour once (an edge stored both ways in the files is twice in the graph).
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                NavGraph::CaveNode& n = cave.nodes[i];
                n.firstEdge = static_cast<uint32_t>(cave.edges.size());
                for (const Edge& e : g_nodes[n.id].edges)
                {
                    const auto to = index.find(caveKey(partLayer, e.to));
                    if (to == index.end() || to->second == i)
                    {
                        continue;
                    }
                    const float cost = static_cast<float>(std::max<double>(e.cost, flat(n.p, cave.nodes[to->second].p)));
                    bool had = false;
                    for (uint32_t k = n.firstEdge; k < cave.edges.size(); ++k)
                    {
                        if (cave.edges[k].to == to->second)
                        {
                            cave.edges[k].cost = std::min(cave.edges[k].cost, cost);
                            had = true;
                        }
                    }
                    if (!had)
                    {
                        cave.edges.push_back({to->second, cost});
                    }
                }
                n.edges = static_cast<uint32_t>(cave.edges.size()) - n.firstEdge;
            }
            cave.parts.push_back(part);
            return index[caveKey(partLayer, start)];
        };

        // The hero's part: of the nodes he can join the graph at, the first that belongs to a real cave (a few nodes
        // on a rock beside him are a part of their own, with no edge to the rest).
        loadAround(hero, layer);
        double nearest = -1;
        std::vector<Join> all;
        std::vector<Join> starts = joins(hero, layer, false, nearest, all);
        if (starts.empty())
        {
            std::vector<World::Vec3> out;
            Join j;
            if (escape(hero, layer, out, j))
            {
                starts.push_back(j);
            }
        }
        std::sort(starts.begin(), starts.end(), [](const Join& a, const Join& b) { return a.cost < b.cost; });
        std::sort(all.begin(), all.end(), [](const Join& a, const Join& b) { return a.cost < b.cost; });
        starts.insert(starts.end(), all.begin(), all.end());
        uint32_t heroStart = 0xffffffff;
        size_t heroSize = 0;
        {
            std::set<uint32_t> tried;
            for (const Join& j : starts)
            {
                if (!tried.insert(j.node).second)
                {
                    continue;
                }
                bool cut = false;
                const std::vector<uint32_t> ids = flood(j.node, layer, kSmallPart, cut);
                tried.insert(ids.begin(), ids.end());
                if (ids.size() > heroSize)
                {
                    heroSize = ids.size();
                    heroStart = j.node;
                }
                if (ids.size() >= kSmallPart)
                {
                    break;
                }
            }
        }
        if (heroStart == 0xffffffff)
        {
            LOG("NavGraph: no cave at ({:.0f},{:.0f},{:.0f}) layer {}: no node of the graph near", hero.x, hero.y, hero.z, layer);
            return cave;
        }
        cave.heroNode = addPart(heroStart, layer);
        cave.found = cave.heroNode != 0xffffffff;
        if (!cave.found)
        {
            return cave;
        }
        // The passages out of each part, and the parts they lead to (which are looked through in their turn).
        for (size_t p = 0; p < cave.parts.size(); ++p)
        {
            const int partLayer = cave.parts[p].layer;
            for (const NavGraph::PassageEnd& pass : passages)
            {
                if (pass.fromLayer != partLayer)
                {
                    continue;
                }
                // The node of the whole layer nearest to it must be one of this part: another cave may lie a few
                // metres away behind a wall.
                const uint32_t at = nearestNode(pass.from, partLayer, kPassageNear, kPassageHeight);
                if (at == 0xffffffff)
                {
                    continue;
                }
                const auto mine = index.find(caveKey(partLayer, at));
                if (mine == index.end() || cave.nodes[mine->second].part != static_cast<int>(p))
                {
                    continue;
                }
                NavGraph::CaveLink link;
                link.from = pass.from;
                link.to = pass.to;
                link.part = static_cast<int>(p);
                link.node = mine->second;
                link.toLayer = pass.toLayer;
                link.radius = pass.radius;
                link.height = pass.height;
                if (pass.toLayer != 0)
                {
                    loadAround(pass.to, pass.toLayer);
                    const uint32_t there = nearestNode(pass.to, pass.toLayer, kPassageNear, kPassageHeight);
                    if (there != 0xffffffff)
                    {
                        const uint32_t node = addPart(there, pass.toLayer);
                        if (node != 0xffffffff)
                        {
                            link.toPart = cave.nodes[node].part;
                            link.toNode = node;
                        }
                    }
                }
                cave.links.push_back(link);
            }
        }
        size_t exits = 0;
        for (const NavGraph::CaveLink& l : cave.links)
        {
            exits += l.toLayer == 0;
        }
        LOG("NavGraph: the cave at ({:.0f},{:.0f}) layer {}: {} parts, {} nodes, {} passages ({} to the surface){}", hero.x, hero.y,
            layer, cave.parts.size(), cave.nodes.size(), cave.links.size(), exits, cave.truncated ? ", CUT at the limit" : "");
        return cave;
    }

    // ---- The worker ---------------------------------------------------------------------------------------------
    struct Request
    {
        World::Vec3 from;
        World::Vec3 to;
        int layer = 0;
        uint32_t ticket = 0;
        std::vector<NavGraph::Avoid> avoid;
    };
    struct CaveRequest
    {
        World::Vec3 hero;
        int layer = 0;
        std::vector<NavGraph::PassageEnd> passages;
        uint32_t ticket = 0;
    };

    std::mutex g_mutex;
    std::condition_variable g_wake;
    bool g_hasRequest = false;
    Request g_request;
    bool g_hasResult = false;
    NavGraph::Result g_result;
    bool g_hasCaveRequest = false;
    CaveRequest g_caveRequest;
    bool g_hasCave = false;
    NavGraph::Cave g_cave;
    std::once_flag g_started;

    void worker()
    {
        for (;;)
        {
            Request req;
            CaveRequest caveReq;
            bool way = false;
            {
                std::unique_lock lock(g_mutex);
                g_wake.wait(lock, [] { return g_hasRequest || g_hasCaveRequest; });
                // A way first: the guide waits for it with its tone.
                way = g_hasRequest;
                if (way)
                {
                    req = g_request;
                    g_hasRequest = false;
                }
                else
                {
                    caveReq = std::move(g_caveRequest);
                    g_hasCaveRequest = false;
                }
            }
            if (way)
            {
                NavGraph::Result r = search(req.from, req.to, req.layer, req.avoid);
                r.ticket = req.ticket;
                std::lock_guard lock(g_mutex);
                g_result = std::move(r);
                g_hasResult = true;
            }
            else
            {
                NavGraph::Cave c = buildCave(caveReq.hero, caveReq.layer, caveReq.passages);
                c.ticket = caveReq.ticket;
                std::lock_guard lock(g_mutex);
                g_cave = std::move(c);
                g_hasCave = true;
            }
        }
    }
}

void NavGraph::requestCave(const World::Vec3& hero, int layer, std::vector<PassageEnd> passages, uint32_t ticket)
{
    std::call_once(g_started, [] { std::thread(worker).detach(); });
    std::lock_guard lock(g_mutex);
    g_caveRequest = {hero, layer, std::move(passages), ticket};
    g_hasCaveRequest = true;
    g_wake.notify_one();
}

bool NavGraph::caveResult(Cave& out)
{
    std::lock_guard lock(g_mutex);
    if (!g_hasCave)
    {
        return false;
    }
    out = std::move(g_cave);
    g_hasCave = false;
    return true;
}

NavGraph::Cave NavGraph::caveNow(const World::Vec3& hero, int layer, const std::vector<PassageEnd>& passages)
{
    return buildCave(hero, layer, passages);
}

bool NavGraph::clearNow(const World::Vec3& a, const World::Vec3& b, int layer)
{
    return !blocked(a, b, layer);
}

NavGraph::Result NavGraph::searchNow(const World::Vec3& from, const World::Vec3& to, int layer, const std::vector<Avoid>& avoid)
{
    return search(from, to, layer, avoid);
}

void NavGraph::request(const World::Vec3& from, const World::Vec3& to, int layer, uint32_t ticket, std::vector<Avoid> avoid)
{
    std::call_once(g_started, [] { std::thread(worker).detach(); });
    std::lock_guard lock(g_mutex);
    g_request = {from, to, layer, ticket, std::move(avoid)};
    g_hasRequest = true;
    g_wake.notify_one();
}

bool NavGraph::result(Result& out)
{
    std::lock_guard lock(g_mutex);
    if (!g_hasResult)
    {
        return false;
    }
    out = std::move(g_result);
    g_hasResult = false;
    return true;
}
