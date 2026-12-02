// Offline test of the way search: the mod's own navgraph.cpp against the game's navidata.zip.
#include "navgraph.h"
#include "explore_tour.h"
#include "log.h"
#include "util.h"
#include <algorithm>
#include <chrono>
#include <set>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

static bool g_quiet = false;
void Log::write(std::string_view line)
{
    if (!g_quiet)
    {
        std::printf("   | %.*s\n", (int)line.size(), line.data());
    }
}
std::string Fmt::vformat(std::string_view fmt, std::format_args args) { return std::vformat(fmt, args); }
std::wstring Fmt::vformat(std::wstring_view fmt, std::wformat_args args) { return std::vformat(fmt, args); }
std::string Util::utf8(std::wstring_view t)
{
    std::string s;
    for (wchar_t c : t)
    {
        s.push_back(static_cast<char>(c));
    }
    return s;
}
const std::wstring& Util::gameDir()
{
    static std::wstring d = L"A:/SteamLibrary/steamapps/common/Sacred 2 Remaster";
    return d;
}

// ---- Caves (the exploration guide) ----------------------------------------------------------------------------------
// triggervolumes.txt as GameData::loadPassages reads it.
static std::vector<NavGraph::PassageEnd> loadPassages()
{
    std::vector<NavGraph::PassageEnd> out;
    FILE* f = std::fopen("A:/SteamLibrary/steamapps/common/Sacred 2 Remaster/scripts/server/triggervolumes.txt", "rb");
    if (!f)
    {
        std::printf("triggervolumes.txt not readable\n");
        return out;
    }
    std::string t;
    char buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
    {
        t.append(buf, n);
    }
    std::fclose(f);
    const std::string mark = "mgr.addTriggerVolume(";
    for (size_t at = t.find(mark); at != std::string::npos; at = t.find(mark, at + mark.size()))
    {
        const size_t open = t.find('{', at);
        if (open == std::string::npos)
        {
            break;
        }
        size_t end = open;
        for (int depth = 0; end < t.size(); ++end)
        {
            if (t[end] == '{') ++depth;
            else if (t[end] == '}' && --depth == 0) break;
        }
        const size_t pos = t.find("pos=\"", open);
        const size_t tele = t.find("teleport:sector(", open);
        if (pos == std::string::npos || pos > end || tele == std::string::npos || tele > end)
        {
            continue;
        }
        double px = 0, py = 0, pz = 0, dx = 0, dy = 0, dz = 0;
        int sx = 0, sy = 0, sl = 0, tx = 0, ty = 0, tl = 0;
        if (std::sscanf(t.c_str() + pos, "pos=\"%lf,%lf,%lf", &px, &py, &pz) != 3 ||
            std::sscanf(t.c_str() + tele, "teleport:sector(%d,%d,%d);dest(%lf,%lf,%lf)", &tx, &ty, &tl, &dx, &dy, &dz) != 6 ||
            std::sscanf(t.c_str() + end, "} , %d , %d , %d", &sx, &sy, &sl) != 3)
        {
            continue;
        }
        double ex = 0, ey = 0, ez = 0, rad = 0;
        if (const size_t e = t.find("ext=\"", open); e != std::string::npos && e < end &&
            std::sscanf(t.c_str() + e, "ext=\"%lf,%lf,%lf", &ex, &ey, &ez) == 3)
        {
            rad = std::hypot(ex, ey);
        }
        out.push_back({{sx * 3200.0 + px, sy * 3200.0 + py, pz}, {tx * 3200.0 + dx, ty * 3200.0 + dy, dz}, sl, tl, rad, ez});
    }
    return out;
}

static uint64_t caveId(const NavGraph::Cave& c)
{
    uint64_t id = ~0ull;
    for (const NavGraph::CavePart& p : c.parts)
    {
        id = std::min(id, (static_cast<uint64_t>(p.layer + 64) << 32) | p.key);
    }
    return id;
}

struct TourResult
{
    size_t nodes = 0, seen = 0, skipped = 0, legs = 0, stuck = 0, doors = 0, crossed = 0, through = 0, given = 0, out = 0;
    double walked = 0, edges = 0;
    double ms = 0;
};

// Walks the round as the mod leads it: the next stop by ExploreTour::choose, the way by the mod's own search, the hero
// 40 units at a time along it, looking around after every step. `trace`: every leg is printed.
static TourResult tour(const NavGraph::Cave& cave, World::Vec3 hero, int layer, bool trace)
{
    using namespace ExploreTour;
    TourResult r;
    r.nodes = cave.nodes.size();
    for (const NavGraph::CaveNode& n : cave.nodes)
    {
        for (uint32_t k = n.firstEdge; k < n.firstEdge + n.edges; ++k)
        {
            r.edges += cave.edges[k].cost / 2;   // (each edge is there from both its ends)
        }
    }
    std::vector<uint8_t> state(cave.nodes.size(), Unseen);
    // The stops at the passages are none (the hero would be taken away), and no way leads through them.
    const std::vector<uint8_t> shut = shutEdges(cave);
    std::vector<uint8_t> door = doors(cave);
    markStubs(cave, shut, door);
    for (size_t i = 0; i < door.size(); ++i)
    {
        if (door[i])
        {
            state[i] = Seen;
            ++r.doors;
        }
    }
    const auto t0 = std::chrono::steady_clock::now();
    const auto lookNow = [&] {
        const Blocked blocked = [&](const World::Vec3& a, const World::Vec3& b) { return !NavGraph::clearNow(a, b, layer); };
        look(cave, layer, hero, state, blocked, [](uint32_t) {});
    };
    const auto skip = [&](uint32_t target) {
        for (uint32_t i = 0; i < cave.nodes.size(); ++i)
        {
            if (state[i] == Unseen && cave.nodes[i].part == cave.nodes[target].part && flat(cave.nodes[i].p, cave.nodes[target].p) < 200)
            {
                state[i] = Skipped;
                ++r.skipped;
            }
        }
    };
    // The passages' volumes on a layer, for the way search to keep out of (as Explore gives them to the guide).
    const auto volumes = [&](int onLayer, int except) {
        std::vector<NavGraph::Avoid> out;
        for (size_t l = 0; l < cave.links.size(); ++l)
        {
            const NavGraph::CaveLink& link = cave.links[l];
            if (cave.parts[static_cast<size_t>(link.part)].layer != onLayer || static_cast<int>(l) == except ||
                (except >= 0 && flat(link.from, cave.links[static_cast<size_t>(except)].from) < 100))
            {
                continue;
            }
            out.push_back({link.from, volumeReach(link.radius), link.height > 0 ? link.height : 65.0});
        }
        return out;
    };
    lookNow();
    uint32_t target = kNone;
    uint32_t wayTo = kNone;                 // the node `points` leads to
    uint32_t legTarget = kNone;             // the stop the leg's length was measured for
    bool leftStart = false;                 // he has been outside every passage's volume
    bool risky = false;                     // the stop led to lies behind a passage's volume
    uint32_t riskTarget = kNone;
    std::vector<World::Vec3> points;        // the way left, from the hero on
    double legWalked = 0;
    double legLength = 0;
    for (int guard = 0; guard < 200000; ++guard)
    {
        const Blocked blocked = [&](const World::Vec3& a, const World::Vec3& b) { return !NavGraph::clearNow(a, b, layer); };
        const uint32_t here = nodeAt(cave, layer, hero, blocked, 1600, &door);
        if (here == kNone)
        {
            std::printf("  the hero at (%.0f,%.0f) layer %d is at no node of the cave\n", hero.x, hero.y, layer);
            ++r.stuck;
            break;
        }
        std::vector<float> dist = distances(cave, here, nullptr, &shut);
        // The round ends at the part's way out (the first one), as in the mod.
        std::vector<float> fromEnd;
        for (const NavGraph::CaveLink& l : cave.links)
        {
            if (l.toLayer == 0 && l.part == cave.nodes[here].part)
            {
                fromEnd = distances(cave, l.node);
                break;
            }
        }
        target = choose(cave, state, dist, fromEnd.empty() ? nullptr : &fromEnd, target);
        risky = false;
        if (target == kNone)
        {
            // No stop left without passing a passage's volume: from here on the ways through the volumes count (as in
            // the mod). First what lies behind a volume in this part: led to through the volume.
            dist = distances(cave, here);
            target = choose(cave, state, dist, fromEnd.empty() ? nullptr : &fromEnd, riskTarget);
            if (target != kNone)
            {
                risky = true;
                if (target != riskTarget)
                {
                    ++r.through;
                    riskTarget = target;
                }
            }
        }
        if (target == kNone)
        {
            // Nothing left in this part: on through a passage to a part with something left.
            int via = -1;
            for (size_t l = 0; l < cave.links.size() && via < 0; ++l)
            {
                const NavGraph::CaveLink& link = cave.links[l];
                if (link.part != cave.nodes[here].part || link.toPart < 0 || dist[link.node] >= kFar)
                {
                    continue;   // (no way to this passage: as the mod sees it)
                }
                // (One step of passages is enough for the test: the game's caves hang together level by level.)
                std::vector<bool> done(cave.parts.size(), false);
                std::vector<int> open{link.toPart};
                done[cave.nodes[here].part] = true;
                while (!open.empty() && via < 0)
                {
                    const int part = open.back();
                    open.pop_back();
                    if (done[part])
                    {
                        continue;
                    }
                    done[part] = true;
                    for (uint32_t i = cave.parts[part].firstNode; i < cave.parts[part].firstNode + cave.parts[part].nodes; ++i)
                    {
                        if (state[i] == Unseen)
                        {
                            via = static_cast<int>(l);
                            break;
                        }
                    }
                    for (const NavGraph::CaveLink& onward : cave.links)
                    {
                        if (onward.part == part && onward.toPart >= 0)
                        {
                            open.push_back(onward.toPart);
                        }
                    }
                }
            }
            if (via >= 0)
            {
                const NavGraph::CaveLink& link = cave.links[static_cast<size_t>(via)];
                const NavGraph::Result way = NavGraph::searchNow(hero, link.from, layer, volumes(layer, via));
                r.walked += way.found ? way.length : flat(hero, link.from);
                if (trace)
                {
                    std::printf("  through the passage at (%.0f,%.0f) to layer %d (%.0f,%.0f)%s\n", link.from.x, link.from.y, link.toLayer,
                        link.to.x, link.to.y, way.found ? "" : " NO WAY to it");
                }
                hero = link.to;   // where the game puts him down
                layer = link.toLayer;
                leftStart = false;
                wayTo = kNone;
                lookNow();
                continue;
            }
            // Unseen nodes no way leads to.
            for (uint32_t i = 0; i < cave.nodes.size(); ++i)
            {
                if (state[i] == Unseen)
                {
                    state[i] = Skipped;
                    ++r.skipped;
                }
            }
            break;
        }
        // A new stop: a new way. The way to a stop is kept while it is led to, as the guide keeps it.
        // A stop far off is led to a stretch at a time, along the cave's own ways (as the mod does).
        const uint32_t lead = toward(cave, dist, target, 2400.0f);
        if (lead != wayTo)
        {
            const World::Vec3 goal = cave.nodes[lead].p;
            const NavGraph::Result way = NavGraph::searchNow(hero, goal, layer, risky ? std::vector<NavGraph::Avoid>{} : volumes(layer, -1));
            ++r.legs;
            if (trace)
            {
                std::printf("  leg %zu: (%.0f,%.0f,%.0f) at node %u (%.0f,%.0f,%.0f)%s -> node %u (%.0f,%.0f)%s%s, %.0f over the graph, way %s %.0f, gap %.0f; %d%% seen\n",
                    r.legs, hero.x, hero.y, hero.z, cave.nodes[here].id, cave.nodes[here].p.x, cave.nodes[here].p.y, cave.nodes[here].p.z,
                    door[here] ? " (at a passage)" : "", cave.nodes[target].id, cave.nodes[target].p.x, cave.nodes[target].p.y,
                    lead != target ? " by a node on the way" : "", risky ? " BEHIND a passage" : "", dist[target], way.found ? "found" : "NONE",
                    way.length, way.gap, percent(state));
            }
            if (!way.found)
            {
                skip(target);
                target = kNone;
                wayTo = kNone;
                continue;
            }
            points = way.points;
            wayTo = lead;
            if (target != legTarget)
            {
                legTarget = target;
                legWalked = 0;
                legLength = dist[target];
            }
        }
        // Along the way until the stop is seen, at most 2 s of walking (400 units) before the choice is looked at again.
        double gone = 0;
        const NavGraph::CaveLink* taken = nullptr;
        while (points.size() > 1 && state[target] == Unseen && gone < 400)
        {
            const World::Vec3 b = points[1];
            const double len = flat(hero, b);
            if (len <= 40)
            {
                gone += len;
                hero = b;
                points.erase(points.begin());
            }
            else
            {
                hero = {hero.x + (b.x - hero.x) * 40 / len, hero.y + (b.y - hero.y) * 40 / len, hero.z + (b.z - hero.z) * 40 / len};
                gone += 40;
            }
            points[0] = hero;
            lookNow();
            // Did the way lead him onto a passage (certainly inside its box: nearer than its half side)? He would be
            // gone from the cave.
            // (Not while he still stands where he came in: the test starts him at a node, which may lie in the volume
            // beside it; the game puts him down outside.)
            bool inAny = false;
            for (const NavGraph::CaveLink& l : cave.links)
            {
                if (cave.parts[static_cast<size_t>(l.part)].layer == layer && flat(hero, l.from) < l.radius / 1.4142 &&
                    std::abs(hero.z + 36 - l.from.z) < (l.height > 0 ? l.height : 65.0) + 36)
                {
                    inAny = true;
                    if (leftStart && risky)
                    {
                        // The volume does take him away: what is left behind it in this part is given up.
                        const NavGraph::CavePart& part = cave.parts[static_cast<size_t>(l.part)];
                        for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
                        {
                            if (state[i] == Unseen)
                            {
                                state[i] = Skipped;
                                ++r.given;
                            }
                        }
                        if (trace)
                        {
                            std::printf("  TAKEN AWAY by the passage at (%.0f,%.0f) on the way to node %u behind it: to layer %d\n", l.from.x,
                                l.from.y, cave.nodes[target].id, l.toLayer);
                        }
                        taken = &l;
                        break;
                    }
                    if (leftStart)
                    {
                        ++r.crossed;
                        if (trace)
                        {
                            std::printf("  ON THE PASSAGE at (%.0f,%.0f): hero (%.0f,%.0f,%.0f) on the way to node %u\n", l.from.x, l.from.y, hero.x,
                                hero.y, hero.z, cave.nodes[target].id);
                        }
                    }
                }
            }
            leftStart = leftStart || !inAny;
            if (taken)
            {
                break;
            }
        }
        r.walked += gone;
        legWalked += gone;
        if (taken)
        {
            target = kNone;
            wayTo = kNone;
            riskTarget = kNone;
            if (taken->toPart < 0)
            {
                ++r.out;   // out of the cave: the round ends here
                break;
            }
            hero = taken->to;
            layer = taken->toLayer;
            leftStart = false;
            lookNow();
            continue;
        }
        if (state[target] == Unseen && points.size() <= 1 && lead != target)
        {
            wayTo = kNone;   // at the node on the way: the next stretch
        }
        else if (state[target] == Unseen && (points.size() <= 1 || legWalked > 4 * legLength + 2400))
        {
            // At the way's end and the stop is not seen (or walked far more than it was away): it cannot be reached.
            // Right beside it (a nook the fine grid does not get into) counts as seen, as in the mod.
            if (points.size() <= 1 && flat(hero, cave.nodes[target].p) <= 150)
            {
                state[target] = Seen;
            }
            else
            {
                skip(target);
            }
            target = kNone;
            wayTo = kNone;
        }
    }
    for (uint8_t s : state)
    {
        r.seen += s == Seen;
        r.stuck += s == Unseen;
    }
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

static int caves(int argc, char** argv)
{
    const std::vector<NavGraph::PassageEnd> passages = loadPassages();
    std::printf("%zu passages\n", passages.size());
    if (argc >= 6 && std::strcmp(argv[1], "explore") == 0)
    {
        // explore x y z layer: the round through the cave at that place, leg by leg.
        const World::Vec3 at{atof(argv[2]), atof(argv[3]), atof(argv[4])};
        const int layer = atoi(argv[5]);
        g_quiet = true;
        const NavGraph::Cave cave = NavGraph::caveNow(at, layer, passages);
        if (!cave.found)
        {
            std::printf("no cave there\n");
            return 1;
        }
        std::printf("cave: %zu parts, %zu nodes, %zu passages%s\n", cave.parts.size(), cave.nodes.size(), cave.links.size(),
            cave.truncated ? " (CUT)" : "");
        for (const NavGraph::CaveLink& l : cave.links)
        {
            std::printf("  passage of part %d at (%.0f,%.0f,%.0f) -> layer %d (%.0f,%.0f), part %d\n", l.part, l.from.x, l.from.y, l.from.z,
                l.toLayer, l.to.x, l.to.y, l.toPart);
        }
        // (From the place given; at the node's height when none was given.)
        const TourResult r = tour(cave, {at.x, at.y, at.z != 0 ? at.z : cave.nodes[cave.heroNode].p.z}, layer, true);
        std::printf("%zu nodes: %zu seen (%zu at passages), %zu skipped, %zu left; %zu steps on a passage; %zu stops behind a passage led to, %zu given up there, %zu times out of the cave; %zu legs, walked %.0f m, the edges are %.0f m (ratio %.2f), %.0f ms\n",
            r.nodes, r.seen, r.doors, r.skipped, r.stuck, r.crossed, r.through, r.given, r.out, r.legs, r.walked / 40, r.edges / 40,
            r.walked / std::max(1.0, r.edges), r.ms);
        return 0;
    }
    // caves [tour [maxNodes]]: every cave a passage leads into; with "tour" the round through each (up to maxNodes).
    const bool withTour = argc >= 3 && std::strcmp(argv[2], "tour") == 0;
    const size_t maxNodes = argc >= 4 ? static_cast<size_t>(atoi(argv[3])) : 400;
    g_quiet = true;
    std::set<uint64_t> seenCaves;
    size_t count = 0, multi = 0, cut = 0, noExit = 0, twoExits = 0, largest = 0, toured = 0, bad = 0;
    double worstRatio = 0, ratioSum = 0;
    for (const NavGraph::PassageEnd& p : passages)
    {
        if (p.toLayer == 0)
        {
            continue;
        }
        const NavGraph::Cave cave = NavGraph::caveNow(p.to, p.toLayer, passages);
        if (!cave.found)
        {
            std::printf("NO CAVE at the end of the passage to (%.0f,%.0f,%.0f) layer %d\n", p.to.x, p.to.y, p.to.z, p.toLayer);
            ++bad;
            continue;
        }
        if (!seenCaves.insert(caveId(cave)).second)
        {
            continue;
        }
        ++count;
        size_t exits = 0;
        for (const NavGraph::CaveLink& l : cave.links)
        {
            exits += l.toLayer == 0;
        }
        multi += cave.parts.size() > 1;
        cut += cave.truncated;
        noExit += exits == 0;
        twoExits += exits >= 2;
        largest = std::max(largest, cave.nodes.size());
        std::printf("cave at (%.0f,%.0f) layer %d: %zu parts, %zu nodes, %zu exits%s", p.to.x, p.to.y, p.toLayer, cave.parts.size(),
            cave.nodes.size(), exits, cave.truncated ? " CUT" : "");
        if (withTour && cave.nodes.size() <= maxNodes)
        {
            const TourResult r = tour(cave, p.to, p.toLayer, false);   // from where the game puts him down
            const double ratio = r.walked / std::max(1.0, r.edges);
            ++toured;
            ratioSum += ratio;
            worstRatio = std::max(worstRatio, ratio);
            bad += r.stuck > 0 || r.crossed > 0;
            std::printf(": %zu seen, %zu skipped, %zu LEFT, %zu ONPASSAGE, %zu BEHIND, %zu GIVENUP, %zu OUT, %zu legs, %.0f m walked, ratio %.2f, %.0f ms",
                r.seen, r.skipped, r.stuck, r.crossed, r.through, r.given, r.out, r.legs, r.walked / 40, ratio, r.ms);
        }
        std::printf("\n");
        std::fflush(stdout);
    }
    std::printf("%zu caves:%zu with several parts, %zu cut, %zu without an exit, %zu with two or more, the largest %zu nodes; %zu problems\n", count,
        multi, cut, noExit, twoExits, largest, bad);
    if (toured)
    {
        std::printf("%zu rounds: walked / edges mean %.2f, worst %.2f\n", toured, ratioSum / static_cast<double>(toured), worstRatio);
    }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc >= 2 && (std::strcmp(argv[1], "caves") == 0 || std::strcmp(argv[1], "explore") == 0))
    {
        return caves(argc, argv);
    }
    if (argc >= 3 && std::strcmp(argv[1], "rand") == 0)
    {
        // rand N maxDistance: random pairs in the starting region; a summary.
        g_quiet = true;
        const int n = atoi(argv[2]);
        const double maxD = argc > 3 ? atof(argv[3]) : 1500;
        std::mt19937 rng(7);
        std::uniform_real_distribution<double> ux(55000, 72000), uy(78000, 90000), ud(-maxD, maxD), uz(0, 600);
        int found = 0, gaps = 0;
        double worst = 0, sum = 0, ratioSum = 0, worstRatio = 0;
        for (int i = 0; i < n; ++i)
        {
            World::Vec3 a{ux(rng), uy(rng), uz(rng)};
            World::Vec3 b{a.x + ud(rng), a.y + ud(rng), a.z};
            const auto t0 = std::chrono::steady_clock::now();
            NavGraph::Result r = NavGraph::searchNow(a, b, std::getenv("NAVLAYER") ? atoi(std::getenv("NAVLAYER")) : 0);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            worst = std::max(worst, ms);
            sum += ms;
            if (r.found)
            {
                ++found;
                gaps += r.gap > 0;
                const double straight = std::max(1.0, std::hypot(a.x - b.x, a.y - b.y));
                const double ratio = (r.length + r.gap) / straight;
                ratioSum += ratio;
                if (ratio > worstRatio && straight > 200)
                {
                    worstRatio = ratio;
                }
                // Every point must be a number and the way must start at the hero.
                for (const auto& p : r.points)
                {
                    if (!std::isfinite(p.x) || !std::isfinite(p.y))
                    {
                        std::printf("BAD POINT in pair %d\n", i);
                    }
                }
            }
        }
        std::printf("%d pairs up to %.0f: %d found (%d not quite reached), mean %.1f ms, worst %.0f ms, mean length/straight %.2f, worst %.1f\n",
            n, maxD, found, gaps, sum / n, worst, ratioSum / std::max(1, found), worstRatio);
        return 0;
    }
    for (int i = 1; i + 5 < argc; i += 6)
    {
        World::Vec3 a{atof(argv[i]), atof(argv[i + 1]), atof(argv[i + 2])};
        World::Vec3 b{atof(argv[i + 3]), atof(argv[i + 4]), atof(argv[i + 5])};
        const auto t0 = std::chrono::steady_clock::now();
        NavGraph::Result r = NavGraph::searchNow(a, b, std::getenv("NAVLAYER") ? atoi(std::getenv("NAVLAYER")) : 0);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const double straight = std::hypot(a.x - b.x, a.y - b.y);
        std::printf("(%.0f,%.0f) -> (%.0f,%.0f): straight %.0f, %s, length %.0f, gap %.0f, %zu points, %.0f ms\n", a.x, a.y, b.x, b.y,
            straight, r.found ? "found" : "NO WAY", r.length, r.gap, r.points.size(), ms);
        for (size_t k = 0; k < r.points.size() && k < 40; ++k)
        {
            const auto& p = r.points[k];
            std::printf("     (%.0f,%.0f,%.0f)  to target %.0f\n", p.x, p.y, p.z, std::hypot(p.x - b.x, p.y - b.y));
        }
    }
}
