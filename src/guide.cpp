#include "guide.h"
#include "hud.h"
#include "walls.h"
#include "audio.h"
#include "directions.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "navgraph.h"
#include "speech.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

namespace
{
    // In world units (40 to the metre).
    constexpr double kLookAhead = 160;        // the ping aims this far ahead on the way
    constexpr double kOffWay = 320;           // further from the way: a new one
    constexpr double kTargetMoved = 160;      // a creature that moved this far: a new way
    constexpr double kArrive = 140;           // arrived (3.5 m)
    constexpr double kRearm = 320;            // ... and leads again once this far away
    constexpr ULONGLONG kMinReplan = 1000;    // ms between new ways
    constexpr ULONGLONG kFastest = 160;       // ms between pings, near
    constexpr ULONGLONG kSlowest = 1200;      // ms between pings, far
    constexpr double kFar = 4000;             // the way's length at which the pings are slowest (100 m)

    struct Target
    {
        bool set = false;
        bool creature = false;
        uint32_t ref = 0;
        World::Vec3 at;
        std::string name;
    } g_target;

    std::vector<World::Vec3> g_way;     // empty: no way (yet): straight at the target
    double g_wayLength = 0;
    bool g_noWay = false;
    World::Vec3 g_plannedTo;
    uint32_t g_ticket = 0;
    uint32_t g_waitingFor = 0;          // the ticket asked for (0: none)
    ULONGLONG g_lastPlan = 0;
    ULONGLONG g_lastPing = 0;
    bool g_arrived = false;
    size_t g_segment = 0;               // the part of the way the hero is on

    double flat(const World::Vec3& a, const World::Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

    bool heroAt(World::Vec3& out, int& layer)
    {
        World::Pos p;
        if (!World::heroPos(p))
        {
            return false;
        }
        out = World::global(p);
        layer = p.sz;
        return true;
    }

    void plan(const World::Vec3& hero, int layer)
    {
        g_waitingFor = ++g_ticket;
        g_lastPlan = GetTickCount64();
        g_plannedTo = g_target.at;
        NavGraph::request(hero, g_target.at, layer, g_waitingFor);
    }

    // The point kLookAhead along the way from the hero's place on it; the rest of the way's length.
    World::Vec3 lookAhead(const World::Vec3& hero, double& rest, double& off)
    {
        // The hero's place: the nearest point on the parts from the current one on (and one back).
        double best = 1e300;
        size_t bestSeg = g_segment;
        double bestT = 0;
        const size_t from = g_segment > 0 ? g_segment - 1 : 0;
        for (size_t i = from; i + 1 < g_way.size() && i < g_segment + 6; ++i)
        {
            const World::Vec3& a = g_way[i];
            const World::Vec3& b = g_way[i + 1];
            const double vx = b.x - a.x;
            const double vy = b.y - a.y;
            const double len2 = vx * vx + vy * vy;
            const double t = len2 > 0 ? std::clamp(((hero.x - a.x) * vx + (hero.y - a.y) * vy) / len2, 0.0, 1.0) : 0.0;
            const double d = std::hypot(a.x + vx * t - hero.x, a.y + vy * t - hero.y);
            if (d < best)
            {
                best = d;
                bestSeg = i;
                bestT = t;
            }
        }
        g_segment = bestSeg;
        off = best;
        // Walk kLookAhead on from there.
        double left = kLookAhead;
        World::Vec3 at{};
        bool placed = false;
        rest = 0;
        for (size_t i = bestSeg; i + 1 < g_way.size(); ++i)
        {
            const World::Vec3& a = g_way[i];
            const World::Vec3& b = g_way[i + 1];
            const double len = flat(a, b);
            const double start = i == bestSeg ? bestT * len : 0.0;
            const double avail = len - start;
            rest += avail;
            if (!placed)
            {
                if (avail >= left && len > 0)
                {
                    const double t = (start + left) / len;
                    at = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                    placed = true;
                }
                else
                {
                    left -= avail;
                }
            }
        }
        return placed ? at : g_way.back();
    }

    void say(const std::string& text, bool interrupt)
    {
        Speech::say(text, interrupt, "guide");
    }

    void announce()
    {
        World::Vec3 h;
        int layer = 0;
        if (!g_target.set)
        {
            say(Lang::tr("Kein Ziel", "No target"), true);
            return;
        }
        if (!heroAt(h, layer))
        {
            return;
        }
        std::string s = std::format("{}: {}, {}", Lang::tr("Ziel", "Target"), g_target.name,
            Directions::place(g_target.at.x - h.x, g_target.at.y - h.y));
        if (!g_way.empty())
        {
            double rest = 0;
            double off = 0;
            lookAhead(h, rest, off);
            if (rest > flat(h, g_target.at) * 1.3)
            {
                s += std::format(", {} {}", Lang::tr("Weg", "way"), Directions::distance(rest));
            }
        }
        else if (g_noWay)
        {
            s += Lang::tr(", kein Weg bekannt", ", no known way");
        }
        say(s, true);
    }
}

void Guide::setPlace(const World::Vec3& at, const std::string& name)
{
    g_target = {true, false, 0, at, name};
    g_way.clear();
    g_noWay = false;
    g_arrived = false;
    g_segment = 0;
    g_lastPlan = 0;
    g_waitingFor = 0;
    LOG("Guide: target '{}' at ({:.0f},{:.0f},{:.0f})", name, at.x, at.y, at.z);
    say(std::format("{}: {}", Lang::tr("Ziel gesetzt", "Target set"), name), true);
}

void Guide::setCreature(uint32_t ref, const World::Vec3& at, const std::string& name)
{
    setPlace(at, name);
    g_target.creature = true;
    g_target.ref = ref;
}

void Guide::sayTarget()
{
    announce();
}

void Guide::clear()
{
    if (g_target.set)
    {
        say(Lang::tr("Ziel gelöscht", "Target cleared"), true);
    }
    g_target = {};
    g_way.clear();
    g_waitingFor = 0;
}

bool Guide::active()
{
    return g_target.set;
}

void Guide::frame()
{
    if (!World::hero())
    {
        return;
    }
    // Keys (in the world, not in a window).
    if (!Menu::active() && Keys::gameHasFocus() && !Keys::ctrl() && !Keys::alt())
    {
        if (Keys::pressed(VK_BACK))
        {
            clear();
        }
        else if (Keys::pressed(VK_END) && Keys::shift())
        {
            announce();
        }
    }
    if (!g_target.set)
    {
        return;
    }
    World::Vec3 hero;
    int layer = 0;
    if (!heroAt(hero, layer))
    {
        return;
    }
    // A creature moves: follow it; gone (dead, out of reach of the list): keep its last place.
    if (g_target.creature)
    {
        for (const World::Creature& c : World::creatures())
        {
            if (c.ref == g_target.ref)
            {
                g_target.at = c.at;
                break;
            }
        }
    }
    // Answers of the way search.
    NavGraph::Result r;
    if (NavGraph::result(r) && r.ticket == g_waitingFor)
    {
        g_waitingFor = 0;
        if (r.found)
        {
            g_way = std::move(r.points);
            g_wayLength = r.length;
            g_segment = 0;
            g_noWay = false;
        }
        else
        {
            if (!g_noWay)
            {
                LOG("Guide: no way to '{}', straight on", g_target.name);
            }
            g_way.clear();
            g_noWay = true;
        }
    }
    const ULONGLONG now = GetTickCount64();
    const double straight = flat(hero, g_target.at);
    // Arrived?
    if (straight < kArrive && (!g_target.creature || std::abs(hero.z - g_target.at.z) < 200))
    {
        if (!g_arrived)
        {
            g_arrived = true;
            Audio::arrive();
            say(std::format("{}: {}", Lang::tr("Angekommen", "Arrived"), g_target.name), true);
        }
        return;
    }
    if (g_arrived && straight < kRearm)
    {
        return;
    }
    g_arrived = false;
    // Where the ping points.
    World::Vec3 aim = g_target.at;
    double rest = straight;
    if (!g_way.empty())
    {
        double off = 0;
        aim = lookAhead(hero, rest, off);
        // An obstacle between the hero and the point ahead (a corner of a wall): aim at the farthest corner of the
        // way still seen in a straight line, so the tone leads round it instead of through it.
        if (Walls::blocked(hero, aim, layer))
        {
            World::Vec3 seen = g_segment + 1 < g_way.size() ? g_way[g_segment + 1] : aim;
            for (size_t i = g_segment + 1; i < g_way.size() && i < g_segment + 6; ++i)
            {
                if (Walls::blocked(hero, g_way[i], layer))
                {
                    break;
                }
                seen = g_way[i];
                if (flat(hero, g_way[i]) > kLookAhead)
                {
                    break;
                }
            }
            aim = seen;
        }
        const bool moved = g_target.creature && flat(g_plannedTo, g_target.at) > kTargetMoved;
        if ((off > kOffWay || moved) && !g_waitingFor && now - g_lastPlan > kMinReplan)
        {
            plan(hero, layer);
        }
    }
    else if (!g_waitingFor && now - g_lastPlan > (g_noWay ? 2000 : kMinReplan))
    {
        plan(hero, layer);
    }
    // The ping.
    const double t = std::clamp(rest / kFar, 0.0, 1.0);
    const ULONGLONG interval = kFastest + static_cast<ULONGLONG>((kSlowest - kFastest) * t);
    if (now - g_lastPing < interval)
    {
        return;
    }
    g_lastPing = now;
    double forward = 0;
    double right = 0;
    Directions::relative(aim.x - hero.x, aim.y - hero.y, forward, right);
    const double len = std::hypot(forward, right);
    if (len < 1)
    {
        return;
    }
    const float pan = static_cast<float>(right / len);
    // Ahead as made; behind up to a fourth lower (clearly, even in plain stereo).
    const float ratio = static_cast<float>(0.875 + 0.125 * (forward / len));
    if (!Hud::quiet())
    {
        Audio::ping(pan, static_cast<float>(forward / len), ratio, 0.7f);   // not during cut scenes
    }
}
