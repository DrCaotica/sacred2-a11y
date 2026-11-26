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
    std::unordered_map<uint32_t, Node> g_nodes;
    std::set<std::tuple<int, int, int>> g_loaded;
    // The obstacle outlines per sector and layer (Mesh IObs / OObs), for straight lines off the graph.
    std::map<std::tuple<int, int, int>, std::vector<Obstacles::Seg>> g_obstacles;

    constexpr uint32_t kIdMask = 0x7fffffff;

    std::string layerName(int layer)
    {
        return layer == 0 ? "B0" : std::format("D{}", layer);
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
        const std::string name = std::format("{:03}_{:03}_{}_navi.obj", sx, sy, layerName(layer));
        size_t size = 0;
        auto* data = static_cast<uint8_t*>(mz_zip_reader_extract_file_to_heap(&g_zip, name.c_str(), &size, 0));
        if (!data)
        {
            return;   // no ground there (sea, outside the world)
        }
        size_t nodes = 0;
        size_t edges = 0;
        if (const uint8_t* nd = findTag(data, size, "GrNd"))
        {
            const uint32_t count = rd<uint32_t>(nd + 12);
            const uint8_t* p = nd + 16;
            for (uint32_t i = 0; i < count && p + 16 <= data + size; ++i, p += 16)
            {
                Node& n = g_nodes[rd<uint32_t>(p) & kIdMask];
                n.p = {rd<float>(p + 4), rd<float>(p + 12), rd<float>(p + 8)};
                ++nodes;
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
                g_nodes[from].edges.push_back({to, cost});
                ++edges;
            }
        }
        Obstacles::read(data, size, g_obstacles[{sx, sy, layer}]);
        mz_free(data);
        (void)nodes;
        (void)edges;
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

    // True when an obstacle lies on the straight line between two points (both near each other).
    bool blocked(const World::Vec3& a, const World::Vec3& b, int layer)
    {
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

    // The node to join the graph at: of the nearest few (preferring about the same height: a cellar or a bridge lies
    // over other ground) the first one reached in a straight line without an obstacle between; else the nearest.
    uint32_t nearest(const World::Vec3& p, int layer, double& distance, bool& clear)
    {
        clear = true;
        constexpr size_t kCandidates = 12;
        constexpr double kReach = 1600.0;   // 40 m
        std::vector<std::pair<double, uint32_t>> near;
        for (const auto& [id, n] : g_nodes)
        {
            if (n.p.x == 0 && n.p.y == 0)
            {
                continue;   // only known as an edge's end so far
            }
            const double d = flat(n.p, p);
            if (d < kReach || near.empty())
            {
                near.push_back({d + std::abs(n.p.z - p.z) * 2, id});
            }
        }
        if (near.empty())
        {
            return 0;
        }
        const size_t n = std::min(kCandidates, near.size());
        std::partial_sort(near.begin(), near.begin() + static_cast<ptrdiff_t>(n), near.end());
        for (size_t i = 0; i < n; ++i)
        {
            const World::Vec3& q = g_nodes[near[i].second].p;
            if (!blocked(p, q, layer))
            {
                distance = flat(q, p);
                return near[i].second;
            }
        }
        distance = flat(g_nodes[near.front().second].p, p);
        clear = false;
        return near.front().second;
    }

    // Out of a room: no node of the graph in plain sight (inside a house the graph has none, and the straight line to
    // the nearest crosses walls). A search on a fine grid around the point, around the obstacles, to the first cell from
    // which a node is in plain sight. `path` gets the way from the point (left out) to that cell; `node` the node.
    bool escape(const World::Vec3& p, int layer, std::vector<World::Vec3>& path, uint32_t& node)
    {
        constexpr double kCell = 25.0;      // about 0.6 m
        constexpr int kHalf = 40;           // 40 cells each way: about 25 m
        constexpr double kRadius = kCell * kHalf;
        // The obstacles and nodes close by, once.
        std::vector<Obstacles::Seg> segs;
        for (const auto& [key, list] : g_obstacles)
        {
            if (std::get<2>(key) != layer)
            {
                continue;
            }
            for (const Obstacles::Seg& sg : list)
            {
                const double mx = std::min(sg.ax, sg.bx), Mx = std::max(sg.ax, sg.bx);
                const double my = std::min(sg.ay, sg.by), My = std::max(sg.ay, sg.by);
                if (Mx > p.x - kRadius - 100 && mx < p.x + kRadius + 100 && My > p.y - kRadius - 100 && my < p.y + kRadius + 100)
                {
                    segs.push_back(sg);
                }
            }
        }
        std::vector<std::pair<uint32_t, World::Vec3>> nodes;
        for (const auto& [id, n] : g_nodes)
        {
            if ((n.p.x != 0 || n.p.y != 0) && flat(n.p, p) < kRadius + 1600 && std::abs(n.p.z - p.z) < 400)
            {
                nodes.push_back({id, n.p});
            }
        }
        if (nodes.empty())
        {
            return false;
        }
        auto clearLine = [&](double ax, double ay, double bx, double by) { return !Obstacles::crosses(segs, ax, ay, bx, by, p.z); };
        constexpr int kSide = 2 * kHalf + 1;
        std::vector<double> cost(kSide * kSide, -1);
        std::vector<int> came(kSide * kSide, -1);
        auto at = [&](int i) { return World::Vec3{p.x + (i % kSide - kHalf) * kCell, p.y + (i / kSide - kHalf) * kCell, p.z}; };
        using Q = std::pair<double, int>;
        std::priority_queue<Q, std::vector<Q>, std::greater<Q>> open;
        const int first = kHalf * kSide + kHalf;
        cost[first] = 0;
        open.push({0, first});
        static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
        static const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        int reached = -1;
        uint32_t seen = 0;
        std::vector<std::pair<double, size_t>> near;
        while (!open.empty())
        {
            const auto [c, i] = open.top();
            open.pop();
            if (c > cost[i])
            {
                continue;
            }
            const World::Vec3 here = at(i);
            // A node in plain sight (the nearest few to this cell).
            near.clear();
            for (size_t k = 0; k < nodes.size(); ++k)
            {
                near.push_back({flat(nodes[k].second, here), k});
            }
            const size_t n = std::min<size_t>(4, near.size());
            std::partial_sort(near.begin(), near.begin() + static_cast<ptrdiff_t>(n), near.end());
            for (size_t k = 0; k < n && reached < 0; ++k)
            {
                const World::Vec3& q = nodes[near[k].second].second;
                if (near[k].first < 1600 && clearLine(here.x, here.y, q.x, q.y))
                {
                    reached = i;
                    seen = nodes[near[k].second].first;
                }
            }
            if (reached >= 0)
            {
                break;
            }
            const int cx = i % kSide;
            const int cy = i / kSide;
            for (int d = 0; d < 8; ++d)
            {
                const int nx = cx + dx[d];
                const int ny = cy + dy[d];
                if (nx < 0 || ny < 0 || nx >= kSide || ny >= kSide)
                {
                    continue;
                }
                const int j = ny * kSide + nx;
                const double step = d < 4 ? kCell : kCell * 1.41421356;
                if (cost[j] >= 0 && cost[j] <= c + step)
                {
                    continue;
                }
                const World::Vec3 there = at(j);
                if (!clearLine(here.x, here.y, there.x, there.y))
                {
                    continue;
                }
                cost[j] = c + step;
                came[j] = i;
                open.push({c + step, j});
            }
        }
        if (reached < 0)
        {
            LOG("NavGraph: no way out of the enclosed place at ({:.0f},{:.0f}) ({} obstacles near)", p.x, p.y, segs.size());
            return false;
        }
        std::vector<World::Vec3> cells;
        for (int i = reached; i != first && i >= 0; i = came[i])
        {
            cells.push_back(at(i));
        }
        std::reverse(cells.begin(), cells.end());
        // Straighten: from each kept point on to the farthest cell still in plain sight.
        World::Vec3 from = p;
        size_t k = 0;
        while (k < cells.size())
        {
            size_t far = k;
            for (size_t m = k; m < cells.size(); ++m)
            {
                if (clearLine(from.x, from.y, cells[m].x, cells[m].y))
                {
                    far = m;
                }
            }
            path.push_back(cells[far]);
            from = cells[far];
            k = far + 1;
        }
        node = seen;
        LOG("NavGraph: way out of the enclosed place at ({:.0f},{:.0f}): {} grid cells, {} points, {} obstacles near",
            p.x, p.y, cells.size(), path.size(), segs.size());
        return true;
    }

    NavGraph::Result search(const World::Vec3& from, const World::Vec3& to, int layer)
    {
        NavGraph::Result r;
        loadAround(from, layer);
        loadAround(to, layer);
        double ds = 0;
        double dg = 0;
        bool clearStart = true;
        bool clearGoal = true;
        uint32_t start = nearest(from, layer, ds, clearStart);
        uint32_t goal = nearest(to, layer, dg, clearGoal);
        if (!start || !goal)
        {
            return r;
        }
        // In a house: first out of it (and at the other end into it).
        std::vector<World::Vec3> out;
        std::vector<World::Vec3> in;
        uint32_t joined = 0;
        if (!clearStart && escape(from, layer, out, joined))
        {
            start = joined;
        }
        if (!clearGoal && escape(to, layer, in, joined))
        {
            goal = joined;
            std::reverse(in.begin(), in.end());   // from the cell in sight of the node towards the goal
        }
        const World::Vec3 goalPos = g_nodes[goal].p;
        struct Open
        {
            double f;
            double g;
            uint32_t id;
            bool operator>(const Open& o) const { return f > o.f; }
        };
        std::priority_queue<Open, std::vector<Open>, std::greater<Open>> open;
        std::unordered_map<uint32_t, double> cost;
        std::unordered_map<uint32_t, uint32_t> came;
        open.push({flat(g_nodes[start].p, goalPos), 0, start});
        cost[start] = 0;
        came[start] = start;
        size_t expanded = 0;
        bool found = false;
        while (!open.empty() && expanded < 400000)
        {
            const Open cur = open.top();
            open.pop();
            if (cur.g > cost[cur.id])
            {
                continue;
            }
            ++expanded;
            if (cur.id == goal)
            {
                found = true;
                break;
            }
            // Some edges across a sector's border are stored only in the neighbour's file: read the sectors
            // around every node reached (each file once).
            loadAround(g_nodes[cur.id].p, layer);
            // Copy: loading a sector may add nodes and move the map's storage.
            const World::Vec3 here = g_nodes[cur.id].p;
            const std::vector<Edge> edges = g_nodes[cur.id].edges;
            for (const Edge& e : edges)
            {
                auto it = g_nodes.find(e.to);
                if (it == g_nodes.end() || (it->second.p.x == 0 && it->second.p.y == 0))
                {
                    loadAround(here, layer);   // an edge into a sector not read yet
                    it = g_nodes.find(e.to);
                    if (it == g_nodes.end() || (it->second.p.x == 0 && it->second.p.y == 0))
                    {
                        continue;
                    }
                }
                const World::Vec3 there = it->second.p;
                const double step = std::max<double>(e.cost, flat(here, there));
                const double g = cur.g + step;
                auto c = cost.find(e.to);
                if (c == cost.end() || g < c->second)
                {
                    cost[e.to] = g;
                    came[e.to] = cur.id;
                    open.push({g + flat(there, goalPos), g, e.to});
                }
            }
        }
        LOG("NavGraph: search from ({:.0f},{:.0f}) to ({:.0f},{:.0f}) layer {}: {} after {} nodes ({} known); ends {:.0f} / {:.0f} from the graph",
            from.x, from.y, to.x, to.y, layer, found ? "found" : "NO WAY", expanded, g_nodes.size(), ds, dg);
        if (!found)
        {
            return r;
        }
        std::vector<World::Vec3> back;
        for (uint32_t id = goal;; id = came[id])
        {
            back.push_back(g_nodes[id].p);
            if (id == start)
            {
                break;
            }
        }
        r.points.push_back(from);
        r.points.insert(r.points.end(), out.begin(), out.end());
        r.points.insert(r.points.end(), back.rbegin(), back.rend());
        r.points.insert(r.points.end(), in.begin(), in.end());
        r.points.push_back(to);
        for (size_t i = 1; i < r.points.size(); ++i)
        {
            r.length += flat(r.points[i - 1], r.points[i]);
        }
        r.found = true;
        return r;
    }

    // ---- The worker ---------------------------------------------------------------------------------------------
    struct Request
    {
        World::Vec3 from;
        World::Vec3 to;
        int layer = 0;
        uint32_t ticket = 0;
    };

    std::mutex g_mutex;
    std::condition_variable g_wake;
    bool g_hasRequest = false;
    Request g_request;
    bool g_hasResult = false;
    NavGraph::Result g_result;
    std::once_flag g_started;

    void worker()
    {
        for (;;)
        {
            Request req;
            {
                std::unique_lock lock(g_mutex);
                g_wake.wait(lock, [] { return g_hasRequest; });
                req = g_request;
                g_hasRequest = false;
            }
            NavGraph::Result r = search(req.from, req.to, req.layer);
            r.ticket = req.ticket;
            std::lock_guard lock(g_mutex);
            g_result = std::move(r);
            g_hasResult = true;
        }
    }
}

void NavGraph::request(const World::Vec3& from, const World::Vec3& to, int layer, uint32_t ticket)
{
    std::call_once(g_started, [] { std::thread(worker).detach(); });
    std::lock_guard lock(g_mutex);
    g_request = {from, to, layer, ticket};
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
