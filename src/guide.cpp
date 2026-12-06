#include "guide.h"
#include "hud.h"
#include "walls.h"
#include "audio.h"
#include "config.h"
#include "cues.h"
#include "directions.h"
#include "explore.h"
#include "gamedata.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "navgraph.h"
#include "rml.h"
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
    constexpr ULONGLONG kLostReplan = 1500;   // ... when the way's next corner is behind a wall
    constexpr ULONGLONG kFastest = 160;       // ms between pings, near
    constexpr ULONGLONG kSlowest = 1200;      // ms between pings, far
    constexpr double kFar = 4000;             // the way's length at which the pings are slowest (100 m)
    constexpr double kFloor = 120;            // higher or lower than this (3 m): another floor, not "here"

    struct Target
    {
        bool set = false;
        bool creature = false;
        uint32_t ref = 0;
        World::Vec3 at;
        std::string name;
        int layer = 0;
        bool placed = true;             // a creature: the game has given it its real height (World::Creature::active);
                                        // a place: its height is known (not: the hero's, Guide::heightUnknown)
        bool own = false;               // the exploration guide's (Guide::lead), not the player's
        bool arrive = true;             // (own) arriving is said
        bool calm = false;              // (own) an even tone
        bool walkInto = false;          // (own) a passage to step on
    } g_target;
    uint32_t g_lead = 0;                // counts the exploration's targets
    uint32_t g_plannedLead = 0;         // ... the one the way asked for last is to
    uint32_t g_answeredLead = 0;        // ... and the one the last answer was for
    bool g_forcePlan = false;           // a new way at once (a new stop of the exploration)
    std::vector<NavGraph::Avoid> g_avoid;   // (own) places the way must not pass
    // Gaps of the game's way net the hero does not fit through, found on the way to this target: the net's edge
    // passes between a fence's end and a rock (camp of the robbers in "Das beste Omelette", 5.12.2026), the
    // obstacle outlines close it. Avoided by the next ways to the same target.
    std::vector<NavGraph::Avoid> g_narrow;
    constexpr size_t kMaxNarrow = 12;
    constexpr double kNarrowRadius = 45;
    constexpr ULONGLONG kNarrowWait = 3000;   // so long without getting on before a gap counts (a corner at a bridge's end
                                              // is passed in a moment)
    ULONGLONG g_narrowSince = 0;              // since then the hero stands before such a corner (0: not)
    World::Vec3 g_narrowHero{};               // ... here
    bool g_aimKnown = false;            // where the tone comes from in this frame, along the camera (Guide::aim)
    double g_aimForward = 0;
    double g_aimRight = 0;
    constexpr ULONGLONG kCalmPing = 600;      // ms between the pings of the exploration's round

    // Where the guide leads now: the target, or - while it lies on another layer - the passage to step on.
    World::Vec3 g_goal;
    bool g_via = false;                 // g_goal is a passage
    bool g_down = false;                // ... that leads down (a cave's mouth), else up or out
    bool g_noPassage = false;           // another layer, and no passage known
    int g_resolvedFor = Guide::kHeroLayer;   // the hero's layer g_goal was worked out for
    int g_resolvedTo = Guide::kHeroLayer;    // ... and the target's
    std::vector<World::Vec3> g_deadEnds;     // passages of this layer no way leads to (another cave's)

    std::vector<World::Vec3> g_way;     // empty: no way (yet): straight at the target
    double g_wayLength = 0;
    bool g_noWay = false;
    World::Vec3 g_plannedTo;
    uint32_t g_ticket = 0;
    uint32_t g_waitingFor = 0;          // the ticket asked for (0: none)
    ULONGLONG g_lastPlan = 0;
    ULONGLONG g_lastPing = 0;
    bool g_arrived = false;
    double g_gap = 0;                   // more than 0: the way ends this far before the target (it cannot be reached)
    double g_rearm = 0;                 // arrived: leads again once this far from the target
    size_t g_segment = 0;               // the part of the way the hero is on
    bool g_floors = false;              // the way leads to another floor (up the stairs of a house, onto a wall)
    bool g_floorsSaid = false;          // ... and that was said for this target
    uint32_t g_serial = 1;              // changes with every target set or cleared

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
        if (Config::settings.logLevel >= 2)
        {
            LOG("Guide: a new way from ({:.0f},{:.0f},{:.0f}) to '{}'", hero.x, hero.y, hero.z, g_target.name);
        }
        g_waitingFor = ++g_ticket;
        g_lastPlan = GetTickCount64();
        g_plannedTo = g_goal;
        g_plannedLead = g_lead;
        std::vector<NavGraph::Avoid> avoid = g_target.own ? g_avoid : std::vector<NavGraph::Avoid>{};
        avoid.insert(avoid.end(), g_narrow.begin(), g_narrow.end());
        NavGraph::request(hero, g_goal, layer, g_waitingFor, std::move(avoid));
    }

    // The target lies on another layer: the first passage of the shortest chain of passages to it (measured in
    // straight lines: hero - passage, where it comes out - the next one, ... - target).
    bool firstPassage(const World::Vec3& hero, int layer, GameData::Passage& out)
    {
        const std::vector<GameData::Passage>& all = GameData::passages();
        const size_t n = all.size();
        std::vector<double> cost(n, 1e18);
        std::vector<int> first(n, -1);
        std::vector<bool> done(n, false);
        for (size_t i = 0; i < n; ++i)
        {
            bool deadEnd = false;
            for (const World::Vec3& d : g_deadEnds)
            {
                deadEnd |= std::hypot(all[i].from.x - d.x, all[i].from.y - d.y) < 1;
            }
            if (all[i].from.layer == layer && !deadEnd)
            {
                cost[i] = std::hypot(all[i].from.x - hero.x, all[i].from.y - hero.y);
                first[i] = static_cast<int>(i);
            }
        }
        double best = 1e18;
        int bestFirst = -1;
        for (;;)
        {
            size_t cur = n;
            for (size_t i = 0; i < n; ++i)
            {
                if (!done[i] && cost[i] < 1e17 && (cur == n || cost[i] < cost[cur]))
                {
                    cur = i;
                }
            }
            if (cur == n || cost[cur] >= best)
            {
                break;
            }
            done[cur] = true;
            const GameData::Place& here = all[cur].to;
            if (here.layer == g_target.layer)
            {
                const double total = cost[cur] + std::hypot(here.x - g_target.at.x, here.y - g_target.at.y);
                if (total < best)
                {
                    best = total;
                    bestFirst = first[cur];
                }
            }
            for (size_t j = 0; j < n; ++j)
            {
                if (!done[j] && all[j].from.layer == here.layer)
                {
                    const double c = cost[cur] + std::hypot(all[j].from.x - here.x, all[j].from.y - here.y);
                    if (c < cost[j])
                    {
                        cost[j] = c;
                        first[j] = first[cur];
                    }
                }
            }
        }
        if (bestFirst < 0)
        {
            return false;
        }
        out = all[static_cast<size_t>(bestFirst)];
        return true;
    }

    void say(const std::string& text, bool interrupt);

    // Works out g_goal for the layer the hero is on now.
    void resolve(const World::Vec3& hero, int layer)
    {
        g_resolvedFor = layer;
        g_resolvedTo = g_target.layer;
        g_via = false;
        g_noPassage = false;
        g_goal = g_target.at;
        g_way.clear();
        g_noWay = false;
        g_gap = 0;
        g_segment = 0;
        g_lastPlan = 0;
        g_waitingFor = 0;
        g_arrived = false;
        if (layer == g_target.layer)
        {
            return;
        }
        GameData::Passage p;
        if (!firstPassage(hero, layer, p))
        {
            g_noPassage = true;
            LOG("Guide: '{}' is on layer {}, the hero on {}: no passage known", g_target.name, g_target.layer, layer);
            say(Lang::tr("Das Ziel liegt auf einer anderen Ebene, die Mod kennt keinen Durchgang dorthin",
                    "The target is on another level, the mod knows no passage to it"), false);
            return;
        }
        g_via = true;
        g_down = p.to.layer < p.from.layer;
        g_goal = {p.from.x, p.from.y, p.from.z};
        LOG("Guide: '{}' is on layer {}, the hero on {}: first to the passage at ({:.0f},{:.0f},{:.0f}), which leads to ({:.0f},{:.0f}) on layer {}",
            g_target.name, g_target.layer, layer, p.from.x, p.from.y, p.from.z, p.to.x, p.to.y, p.to.layer);
        say(Lang::format(g_down ? Lang::tr("Das Ziel liegt unter der Erde. Zuerst zum Eingang: {}, dort hineingehen",
                                           "The target is underground. First to the way in: {}, walk into it")
                                : Lang::tr("Das Ziel liegt auf einer anderen Ebene. Zuerst zum Ausgang: {}, dort hinausgehen",
                                           "The target is on another level. First to the way out: {}, walk out there"),
                Directions::place(g_goal.x - hero.x, g_goal.y - hero.y)), false);
    }

    // The point kLookAhead along the way from the hero's place on it; the rest of the way's length.
    World::Vec3 lookAhead(const World::Vec3& hero, double& rest, double& off)
    {
        // The hero's place: the nearest point on the parts from the current one on (and one back).
        // Not a part that runs over or under him on another floor (the way up a house's stairs comes back over the
        // ground floor): only when no part is at his height, any.
        double best = 1e300;
        size_t bestSeg = g_segment;
        double bestT = 0;
        const size_t from = g_segment > 0 ? g_segment - 1 : 0;
        for (const bool anyFloor : {false, true})
        {
            for (size_t i = from; i + 1 < g_way.size() && i < g_segment + 6; ++i)
            {
                const World::Vec3& a = g_way[i];
                const World::Vec3& b = g_way[i + 1];
                const double vx = b.x - a.x;
                const double vy = b.y - a.y;
                const double len2 = vx * vx + vy * vy;
                const double t = len2 > 0 ? std::clamp(((hero.x - a.x) * vx + (hero.y - a.y) * vy) / len2, 0.0, 1.0) : 0.0;
                const double d = std::hypot(a.x + vx * t - hero.x, a.y + vy * t - hero.y);
                if (!anyFloor && std::abs(a.z + (b.z - a.z) * t - hero.z) > kFloor)
                {
                    continue;
                }
                if (d < best)
                {
                    best = d;
                    bestSeg = i;
                    bestT = t;
                }
            }
            if (best < 1e299)
            {
                break;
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

    // ", 6 Meter höher" for a target on another floor (its height is known: a figure, or the way search found the
    // floors); empty else.
    std::string floorWords(const World::Vec3& hero)
    {
        const double dz = g_target.at.z - hero.z;
        if (std::abs(dz) <= kFloor || !((g_target.creature && g_target.placed) || g_floors))
        {
            return {};
        }
        const int m = std::max(1, static_cast<int>(std::lround(std::abs(dz) / World::kUnitsPerMetre)));
        return ", " + Lang::format(dz > 0 ? Lang::plural(m, "{} Meter höher", "{} metre higher", "{} Meter höher", "{} metres higher")
                                          : Lang::plural(m, "{} Meter tiefer", "{} metre lower", "{} Meter tiefer", "{} metres lower"), m);
    }

    void announce()
    {
        World::Vec3 h;
        int layer = 0;
        if (!g_target.set || g_target.own)
        {
            // No target of the player's: how the exploration stands, when it runs.
            if (!Explore::sayProgress())
            {
                say(Lang::tr("Kein Ziel", "No target"), true);
            }
            return;
        }
        if (!heroAt(h, layer))
        {
            return;
        }
        std::string s = Lang::format(Lang::tr("Ziel: {}, {}", "Target: {}, {}"), g_target.name,
            Directions::place(g_target.at.x - h.x, g_target.at.y - h.y));
        s += floorWords(h);
        if (g_via)
        {
            s += ", " + Lang::format(g_down ? Lang::tr("unter der Erde. Eingang: {}", "underground. Way in: {}")
                                            : Lang::tr("auf einer anderen Ebene. Ausgang: {}", "on another level. Way out: {}"),
                Directions::place(g_goal.x - h.x, g_goal.y - h.y));
        }
        else if (g_noPassage)
        {
            s += Lang::tr(", auf einer anderen Ebene, kein Durchgang bekannt", ", on another level, no passage known");
        }
        if (!g_way.empty())
        {
            double rest = 0;
            double off = 0;
            const World::Vec3 aim = lookAhead(h, rest, off);
            if (rest > flat(h, g_goal) * 1.3 || (g_floors && rest > 100))
            {
                // A detour: its length and where it starts off ("Weg 60 Meter, zuerst Norden").
                s += ", " + Lang::format(Lang::tr("Weg {}, zuerst {}", "way {}, first {}"), Directions::distance(rest),
                    Directions::of(aim.x - h.x, aim.y - h.y));
            }
            if (g_gap > 0)
            {
                s += Lang::tr(", nicht ganz erreichbar", ", cannot be reached quite");
            }
        }
        else if (g_noWay)
        {
            s += Lang::tr(", kein Weg bekannt", ", no known way");
        }
        say(s, true);
    }
}

void Guide::setPlace(const World::Vec3& at, const std::string& name, int layer)
{
    World::Pos hp;
    if (layer == kHeroLayer)
    {
        layer = World::heroPos(hp) ? hp.sz : 0;
    }
    g_target = {true, false, 0, at, name, layer};
    g_goal = at;
    g_via = false;
    g_noPassage = false;
    g_resolvedFor = kHeroLayer;   // worked out in the next frame
    g_deadEnds.clear();
    g_narrow.clear();
    g_narrowSince = 0;
    ++g_serial;
    g_way.clear();
    g_noWay = false;
    g_arrived = false;
    g_gap = 0;
    g_segment = 0;
    g_floors = false;
    g_floorsSaid = false;
    g_lastPlan = 0;
    g_waitingFor = 0;
    LOG("Guide: target '{}' at ({:.0f},{:.0f},{:.0f}) layer {}", name, at.x, at.y, at.z, layer);
    say(Lang::format(Lang::tr("Ziel gesetzt: {}", "Target set: {}"), name), true);
}

void Guide::setCreature(uint32_t ref, const World::Vec3& at, const std::string& name, int layer)
{
    setPlace(at, name, layer);
    g_target.creature = true;
    g_target.ref = ref;
    // One the game has not placed yet stands at the height 0 or 1: the hero's until it has its own.
    for (const World::Creature& c : World::creatures())
    {
        if (c.ref == ref && !c.active)
        {
            World::Pos hp;
            g_target.placed = false;
            g_target.at.z = World::heroPos(hp) ? World::global(hp).z : at.z;
        }
    }
}

void Guide::heightUnknown()
{
    g_target.placed = false;
}

void Guide::sayTarget()
{
    announce();
}

void Guide::clear()
{
    if (g_target.set && g_target.own)
    {
        return;   // the exploration's: Explore ends it itself
    }
    if (g_target.set)
    {
        say(Lang::tr("Ziel gelöscht", "Target cleared"), true);
    }
    g_target = {};
    ++g_serial;
    g_way.clear();
    g_waitingFor = 0;
}

uint32_t Guide::serial()
{
    return g_serial;
}

bool Guide::active()
{
    return g_target.set && !g_target.own;
}

void Guide::lead(const Lead& l)
{
    if (g_target.set && !g_target.own)
    {
        return;   // the player's target comes first
    }
    // The next stop of a round on the same layer: the way to the last one stays until the new one is found.
    const bool follow = g_target.set && !g_target.creature && g_target.layer == l.layer && g_resolvedFor == l.layer &&
                        g_resolvedTo == l.layer && !g_via && !g_noPassage;
    g_target = {true, false, 0, l.at, l.name, l.layer};
    g_target.own = true;
    g_target.arrive = l.arrive;
    g_target.calm = l.calm;
    g_target.walkInto = l.walkInto;
    g_avoid = l.avoid;
    g_goal = l.at;
    g_arrived = false;
    g_floorsSaid = false;
    g_noWay = false;
    g_gap = 0;
    ++g_lead;
    if (follow)
    {
        g_forcePlan = true;
    }
    else
    {
        g_via = false;
        g_noPassage = false;
        g_resolvedFor = kHeroLayer;   // worked out in the next frame
        g_deadEnds.clear();
        g_narrow.clear();
        g_narrowSince = 0;
        g_way.clear();
        g_segment = 0;
        g_floors = false;
        g_lastPlan = 0;
        g_waitingFor = 0;
        g_forcePlan = false;
    }
    if (Config::settings.logLevel >= 2)
    {
        LOG("Guide: the exploration leads to '{}' at ({:.0f},{:.0f},{:.0f}) layer {}{}", l.name, l.at.x, l.at.y, l.at.z, l.layer,
            follow ? " (the way kept until the new one is there)" : "");
    }
}

void Guide::leadCreature(uint32_t ref, const Lead& l)
{
    if (g_target.set && !g_target.own)
    {
        return;
    }
    g_target = {};   // (a way to a place is not kept for a creature)
    lead(l);
    g_target.creature = true;
    g_target.ref = ref;
}

void Guide::endLead()
{
    if (!g_target.set || !g_target.own)
    {
        return;
    }
    g_target = {};
    g_way.clear();
    g_waitingFor = 0;
    g_forcePlan = false;
}

bool Guide::leading()
{
    return g_target.set && g_target.own;
}

Guide::Progress Guide::progress()
{
    Progress p;
    if (!g_target.set || !g_target.own)
    {
        return p;
    }
    p.settled = !g_waitingFor && !g_forcePlan && g_answeredLead == g_lead;
    p.hasWay = !g_way.empty();
    p.noWay = g_noWay;
    p.gap = g_gap;
    World::Vec3 hero;
    int layer = 0;
    if (p.hasWay && heroAt(hero, layer))
    {
        p.endDistance = flat(hero, g_way.back());
    }
    return p;
}

bool Guide::aim(double& forward, double& right)
{
    forward = g_aimForward;
    right = g_aimRight;
    return g_aimKnown;
}

void Guide::frame()
{
    g_aimKnown = false;
    if (!World::hero())
    {
        // Back in the main menu: the next save loaded may be another one, where the target means nothing (its
        // creature's ref names another entity there). Forgotten silently; a loading screen within the game keeps it.
        if (g_target.set && Rmlx::visibleDocument("mainMenu_main"))
        {
            LOG("Guide: main menu, the target '{}' is forgotten", g_target.name);
            g_target = {};
            ++g_serial;
            g_way.clear();
            g_waitingFor = 0;
        }
        return;
    }
    // Keys (in the world, not in a window).
    if (!Menu::active() && Keys::gameHasFocus() && !Keys::ctrl() && !Keys::alt())
    {
        if (Keys::pressed(VK_BACK))
        {
            // The player's target; without one, the exploration's round is paused.
            if (active() || !Explore::pause())
            {
                clear();
            }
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
                g_target.placed = c.active;
                g_target.at = {c.at.x, c.at.y, c.active ? c.at.z : hero.z};
                g_target.layer = c.layer;
                break;
            }
        }
    }
    // A place without a height of its own is at his height. (It kept the height he had when it was set: he went
    // down into a church's sunken floor, and the mod led him "up" to a target 4 m beside him.)
    if (!g_target.creature && !g_target.placed)
    {
        g_target.at.z = hero.z;
    }
    // The exploration leads on the hero's layer only: he has just left it (Explore gives the next target).
    if (g_target.own && g_target.layer != layer)
    {
        return;
    }
    // The hero came to another layer (through a cave's mouth), or the target is new: where to lead now.
    if (layer != g_resolvedFor || g_target.layer != g_resolvedTo)
    {
        g_deadEnds.clear();
        g_narrow.clear();
        g_narrowSince = 0;
        resolve(hero, layer);
    }
    if (!g_via)
    {
        g_goal = g_target.at;
    }
    // The exploration's next stop: its way at once (the one to the last stop is followed until it is there).
    if (g_forcePlan)
    {
        g_forcePlan = false;
        plan(hero, layer);
    }
    // Answers of the way search.
    NavGraph::Result r;
    if (NavGraph::result(r) && r.ticket == g_waitingFor)
    {
        g_waitingFor = 0;
        g_answeredLead = g_plannedLead;
        if (r.found)
        {
            g_way = std::move(r.points);
            g_wayLength = r.length;
            g_gap = r.gap;
            g_segment = 0;
            g_noWay = false;
            g_floors = r.floors;
            // Up the stairs (or down): said once, with the way's length - the target itself may be right over him.
            if (g_floors && !g_floorsSaid && !g_via && !g_target.own)
            {
                g_floorsSaid = true;
                LOG("Guide: '{}' is on another floor ({:.0f} against the hero's {:.0f}); the way is {:.0f} long", g_target.name,
                    g_target.at.z, hero.z, g_wayLength);
                say(Lang::format(g_target.at.z > hero.z ? Lang::tr("Das Ziel liegt weiter oben, der Weg führt hinauf: {}, zuerst {}",
                                                                   "The target is higher up, the way leads up: {}, first {}")
                                                        : Lang::tr("Das Ziel liegt weiter unten, der Weg führt hinunter: {}, zuerst {}",
                                                                   "The target is lower down, the way leads down: {}, first {}"),
                        Directions::distance(g_wayLength),
                        g_way.size() > 1 ? Directions::of(g_way[1].x - hero.x, g_way[1].y - hero.y) : std::string()), false);
            }
        }
        else
        {
            if (g_via)
            {
                // No way to this passage: it belongs to another cave under the same land. The next best one.
                LOG("Guide: no way to the passage at ({:.0f},{:.0f}): another one", g_goal.x, g_goal.y);
                g_deadEnds.push_back(g_goal);
                resolve(hero, layer);
                return;
            }
            if (!g_noWay)
            {
                LOG("Guide: no way to '{}', straight on", g_target.name);
                if (g_target.creature && g_target.placed && std::abs(g_target.at.z - hero.z) > kFloor && !g_floorsSaid && !g_target.own)
                {
                    g_floorsSaid = true;
                    say(g_target.at.z > hero.z ? Lang::tr("Das Ziel liegt weiter oben, die Mod kennt keinen Weg hinauf", "The target is higher up, the mod knows no way up")
                                               : Lang::tr("Das Ziel liegt weiter unten, die Mod kennt keinen Weg hinunter", "The target is lower down, the mod knows no way down"), false);
                }
            }
            g_way.clear();
            g_gap = 0;
            g_noWay = true;
        }
    }
    const ULONGLONG now = GetTickCount64();
    const double straight = flat(hero, g_goal);
    // Arrived? (Not above or below the target on another layer, and not at a passage: that one is walked into.)
    // Not through a wall either: a chest 2.4 m away behind a cave's wall was "arrived at" while the way to it went
    // on round the corner. Right at the target (1.5 m) its own outline may lie between.
    bool wall = false;
    if (straight >= 60 && straight < kArrive && !g_via)
    {
        const double k = (straight - 30) / straight;   // up to the target's own outline
        wall = Walls::blocked(hero, {hero.x + (g_goal.x - hero.x) * k, hero.y + (g_goal.y - hero.y) * k, g_goal.z}, layer);
    }
    // Not under or over it either: a figure on the upper floor of a house (the village elder of Schlehenfurt, 5.8 m
    // over the ground floor) was "arrived at" below him.
    const bool otherFloor = ((g_target.creature && g_target.placed) || g_floors) && std::abs(hero.z - g_target.at.z) > kFloor;
    // The exploration's stops are passed in silence (Explore sees him pass and gives the next), its passages are
    // walked into like any.
    const bool said = !g_target.own || (g_target.arrive && !g_target.walkInto);
    if (straight < kArrive && !wall && !g_via && !g_noPassage && !otherFloor && said)
    {
        if (!g_arrived)
        {
            g_arrived = true;
            g_rearm = kRearm;
            Audio::arrive(Audio::kArriveLevel * Cues::effective(Cues::Cue::Arrive));
            say(Lang::format(Lang::tr("Angekommen: {}", "Arrived: {}"), g_target.name), true);
        }
        return;
    }
    // The target cannot be reached itself (it stands on something or behind a fence) and the hero is at the end of
    // the way, as near as it gets: said once with where the target is from here, instead of leading round and round.
    if (!g_arrived && !g_via && g_gap > 0 && !g_way.empty() && flat(hero, g_way.back()) < 60 && said)
    {
        g_arrived = true;
        g_rearm = std::max(kRearm, straight + 200);
        Audio::arrive(Audio::kArriveLevel * Cues::effective(Cues::Cue::Arrive));
        say(Lang::format(Lang::tr("Näher geht es nicht: {}, {}", "As near as it gets: {}, {}"), g_target.name,
                Directions::place(g_target.at.x - hero.x, g_target.at.y - hero.y)), true);
        return;
    }
    if (g_arrived && straight < g_rearm)
    {
        return;
    }
    g_arrived = false;
    // Where the ping points.
    World::Vec3 aim = g_goal;
    double rest = straight;
    if (!g_way.empty())
    {
        double off = 0;
        aim = lookAhead(hero, rest, off);
        // An obstacle between the hero and the point ahead (a corner of a wall): aim at the farthest corner of the
        // way still seen in a straight line, so the tone leads round it instead of through it.
        bool lost = false;
        bool before = false;   // before a corner out of sight, the seen ones at his feet
        if (Walls::blocked(hero, aim, layer))
        {
            World::Vec3 seen = g_segment + 1 < g_way.size() ? g_way[g_segment + 1] : aim;
            for (size_t i = g_segment + 1; i < g_way.size() && i < g_segment + 6; ++i)
            {
                if (Walls::blocked(hero, g_way[i], layer))
                {
                    // Not even the way's next corner is in plain sight: the hero got to the wrong side of a wall or
                    // a fence (the tone would lead him into it, round and round): a new way from where he is. Not at
                    // the way's last point: a chest's own outline lies before it.
                    lost = i == g_segment + 1 && i + 1 < g_way.size();
                    // The corners in sight are all at his feet and the next one lies behind an outline: the way
                    // goes through a gap he does not fit through (the tone pointed at the hero himself, and he stood
                    // there). A new way that keeps away from that corner.
                    if (!lost && i + 1 < g_way.size() && flat(hero, seen) < 60 && g_narrow.size() < kMaxNarrow)
                    {
                        before = true;
                        if (!g_narrowSince || flat(hero, g_narrowHero) > 40)
                        {
                            g_narrowSince = now;
                            g_narrowHero = hero;
                        }
                        const World::Vec3& c = g_way[i];
                        const bool known = std::any_of(g_narrow.begin(), g_narrow.end(),
                            [&](const NavGraph::Avoid& a) { return flat(a.at, c) < kNarrowRadius; });
                        if (!known && now - g_narrowSince >= kNarrowWait)
                        {
                            g_narrowSince = 0;
                            // The circle must not hold the hero (the search drops one round its start): moved on
                            // from him through the corner, 30 wide, its edge 10 before him.
                            const double d = std::max(1.0, flat(hero, c));
                            const double radius = std::min(kNarrowRadius, std::max(30.0, d - 10));
                            const double k = std::max(d, radius + 10) / d;
                            g_narrow.push_back({{hero.x + (c.x - hero.x) * k, hero.y + (c.y - hero.y) * k, c.z}, radius, 120});
                            LOG("Guide: hero ({:.0f},{:.0f}) does not see the way's corner ({:.0f},{:.0f}) past the one at his feet: a narrow "
                                "gap, avoided ({} now)", hero.x, hero.y, c.x, c.y, g_narrow.size());
                            lost = true;
                        }
                    }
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
        if (!before)
        {
            g_narrowSince = 0;
        }
        const bool moved = flat(g_plannedTo, g_goal) > kTargetMoved;
        if ((off > kOffWay || moved || lost) && !g_waitingFor && now - g_lastPlan > (off > kOffWay || moved ? kMinReplan : kLostReplan))
        {
            plan(hero, layer);
        }
    }
    else if (!g_waitingFor && now - g_lastPlan > (g_noWay ? 2000 : kMinReplan))
    {
        plan(hero, layer);
    }
    // Where the hero is on the way, every few seconds: to follow in the log afterwards how he was led.
    static ULONGLONG lastTrace = 0;
    if (now - lastTrace > 4000)
    {
        lastTrace = now;
        LOG("Guide: hero ({:.0f},{:.0f},{:.0f}) layer {} -> '{}'{} straight {:.0f}, way left {:.0f}{}, part {} of {}, aim ({:.0f},{:.0f})", hero.x,
            hero.y, hero.z, layer, g_target.name, g_via ? " (passage)" : "", straight, rest, g_way.empty() ? (g_noWay ? " (no way)" : " (waiting)") : "",
            g_segment, g_way.size(), aim.x, aim.y);
    }
    // The ping.
    const double t = std::clamp(rest / kFar, 0.0, 1.0);
    // The stops of the exploration's round lie a few metres apart: an even tone instead of one that is always fast.
    const ULONGLONG interval = g_target.own && g_target.calm ? kCalmPing : kFastest + static_cast<ULONGLONG>((kSlowest - kFastest) * t);
    double forward = 0;
    double right = 0;
    Directions::relative(aim.x - hero.x, aim.y - hero.y, forward, right);
    const double len = std::hypot(forward, right);
    if (len < 1)
    {
        return;
    }
    g_aimKnown = true;
    g_aimForward = forward / len;
    g_aimRight = right / len;
    if (now - g_lastPing < interval)
    {
        return;
    }
    g_lastPing = now;
    const float pan = static_cast<float>(right / len);
    // Ahead as made; behind up to a fourth lower (clearly, even in plain stereo).
    const float ratio = static_cast<float>(0.875 + 0.125 * (forward / len));
    if (!Hud::quiet())
    {
        Audio::ping(pan, static_cast<float>(forward / len), ratio, Audio::kPingLevel * Cues::effective(Cues::Cue::Guide));   // not during cut scenes
    }
}
