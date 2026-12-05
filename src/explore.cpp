#include "explore.h"
#include "config.h"
#include "cues.h"
#include "directions.h"
#include "explore_tour.h"
#include "gamedata.h"
#include "guide.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "navgraph.h"
#include "rml.h"
#include "speech.h"
#include "walls.h"
#include "world.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    using ExploreTour::kNone;
    using ExploreTour::Seen;
    using ExploreTour::Skipped;
    using ExploreTour::Unseen;

    constexpr int kToggleKey = 'G';             // with Shift
    constexpr ULONGLONG kTick = 200;            // ms between two looks around
    constexpr ULONGLONG kChoice = 2000;         // ms after which the stop led to is thought over
    constexpr ULONGLONG kAskAgain = 3000;       // ms after which a cave not found is asked for again
    // In world units (40 to the metre).
    constexpr double kInCave = 1600.0;          // the hero is in the cave known while a node of it lies this near
    constexpr double kJump = 400.0;             // further than this between two looks: he was put somewhere else
    constexpr float kLeg = 2400.0f;             // led at most this far ahead along the ways (60 m): see ExploreTour::toward
    constexpr double kBossRoom = 600.0;         // what lies this near a boss (along the ways) is left for the end
    constexpr double kBossNear = 1600.0;        // a boss first seen this near is said at once
    constexpr double kBossGone = 1200.0;        // a boss no longer listed with the hero this near his place is dead
    constexpr double kBossNode = 400.0;         // a boss belongs to the cave when a node of it lies this near him
    constexpr double kEntryNear = 250.0;        // the hero came in through a passage that puts him this near
    constexpr double kEntryExit = 1200.0;       // the way out that belongs to the way in lies this near it
    constexpr double kSkipAround = 200.0;       // with a stop that cannot be reached, the unseen ones this near it go too
    constexpr double kBeside = 150.0;           // at the end of a way that stops this near its stop, the stop is seen
    constexpr double kBack = 600.0;             // a next stop this far: the branch is done, the round turns back (a tone)
    constexpr int kNoLayer = 127;

    bool g_on = false;
    bool g_configRead = false;
    bool g_toggle = false;      // asked for from outside (the gamepad)
    bool g_paused = false;      // by Backspace, until the toggle or the cave is left
    bool g_yielded = false;     // the player's own target is led to

    enum class Phase
    {
        Round,      // from stop to stop
        ToPart,     // through a passage to a part with stops left
        ToBoss,
        ToExit,
        Done,       // nothing to lead to
    };
    Phase g_phase = Phase::Round;

    // What is kept of a cave until the game is closed.
    struct Memo
    {
        bool hasEntry = false;      // where the hero came in last
        World::Vec3 entry;
        int entryLayer = 0;
        bool skippedSaid = false;
        bool finished = false;      // left with nothing unseen
        int endSaid = 0;            // which "All explored ..." was said in this visit: 1 to the boss, 2 to the way out
    };
    std::unordered_map<uint64_t, uint8_t> g_memory;     // layer and node id -> ExploreTour::State
    std::unordered_map<uint64_t, Memo> g_memos;         // by the cave's id

    NavGraph::Cave g_cave;
    bool g_haveCave = false;
    uint64_t g_caveId = 0;
    std::vector<uint8_t> g_state;       // per node of g_cave
    uint32_t g_ticket = 0;
    uint32_t g_waiting = 0;             // the cave asked for (0: none)
    ULONGLONG g_asked = 0;
    bool g_notFoundSaid = false;

    std::vector<int> g_exits;           // the links that lead to the surface
    int g_entryLink = -1;               // ... the one beside the way in (-1: unknown)
    int g_exitLink = -1;                // the one the round ends at (-1: the way in itself), chosen when it ends

    // What the guide's tone leads to now.
    enum class Led
    {
        Nothing,
        Node,       // a stop of the round, or a node on the way to something far off
        Link,       // a passage, to step on
        Entry,      // the place the hero came in at
        Boss,
    };
    struct
    {
        Led kind = Led::Nothing;
        uint32_t id = 0;
        int layer = kNoLayer;
    } g_led;

    uint32_t g_target = kNone;          // the stop the round goes to
    bool g_hadTarget = false;
    double g_walked = 0;                // how far the hero has walked in this cave
    double g_legStart = 0;              // ... when the stop was chosen
    double g_legLength = 0;             // how far it was then
    ULONGLONG g_lastChoice = 0;
    ULONGLONG g_lastTick = 0;
    ULONGLONG g_lastBossScan = 0;
    ULONGLONG g_lastTrace = 0;

    World::Vec3 g_prev;
    bool g_hasPrev = false;
    int g_lastLayer = kNoLayer;
    ULONGLONG g_heroGone = 0;           // since when there is no hero (0: there is one)
    bool g_sayEnter = false;            // the cave is to be said once it is known
    bool g_arrival = false;             // the hero has just come in from the surface
    World::Vec3 g_arrivalAt;

    struct Boss
    {
        bool alive = false;
        uint32_t ref = 0;
        World::Vec3 at;
        int layer = 0;
        std::string name;
        uint32_t node = kNone;
    } g_boss;
    std::vector<uint32_t> g_bossSeeds;  // nodes at the places the tables put a boss
    bool g_zoneOpen = false;            // ... no boss was there: they are stops like any
    std::vector<uint8_t> g_closed;      // per node: left for the end
    bool g_anyClosed = false;
    std::vector<uint8_t> g_door;        // per node: at a passage, never a stop (ExploreTour::doors)
    std::vector<uint8_t> g_shut;        // per edge: it passes through a passage's volume (ExploreTour::shutEdges)
    bool g_risky = false;               // the stop led to lies behind a passage's volume (it may take the hero away)
    int g_riskPart = -1;                // ... in this part

    std::vector<float> g_fromEnd;       // the ways' lengths from where the round ends (empty: nowhere in particular)
    uint32_t g_fromEndNode = kNone;

    uint64_t memoryKey(int layer, uint32_t id)
    {
        return (static_cast<uint64_t>(static_cast<uint32_t>(layer + 64)) << 32) | id;
    }

    void say(const std::string& text, bool interrupt)
    {
        Speech::say(text, interrupt, "explore");
    }

    bool speaking()
    {
        return g_on && !g_paused && !Guide::active();
    }

    ExploreTour::Blocked wallsOf(int layer)
    {
        return [layer](const World::Vec3& a, const World::Vec3& b) { return Walls::blocked(a, b, layer); };
    }

    int layerOf(uint32_t node)
    {
        return g_cave.parts[static_cast<size_t>(g_cave.nodes[node].part)].layer;
    }

    void remember(uint32_t node)
    {
        g_memory[memoryKey(layerOf(node), g_cave.nodes[node].id)] = g_state[node];
    }

    size_t unseenLeft()
    {
        return static_cast<size_t>(std::count(g_state.begin(), g_state.end(), static_cast<uint8_t>(Unseen)));
    }

    // How much of the cave is seen, in percent of what can be reached (the stops at the passages do not count).
    int percentSeen()
    {
        size_t seen = 0;
        size_t all = 0;
        for (size_t i = 0; i < g_state.size(); ++i)
        {
            if (i < g_door.size() && g_door[i])
            {
                continue;
            }
            seen += g_state[i] == Seen;
            all += g_state[i] != Skipped;
        }
        return all ? static_cast<int>(seen * 100 / all) : 100;
    }

    int levels()
    {
        std::vector<int> layers;
        for (const NavGraph::CavePart& p : g_cave.parts)
        {
            if (std::find(layers.begin(), layers.end(), p.layer) == layers.end())
            {
                layers.push_back(p.layer);
            }
        }
        return static_cast<int>(layers.size());
    }

    // ---- What the tone leads to -------------------------------------------------------------------------------------
    bool ledIs(Led kind, uint32_t id, int layer)
    {
        return Guide::leading() && g_led.kind == kind && g_led.id == id && g_led.layer == layer;
    }

    void stopLeading()
    {
        Guide::endLead();
        g_led = {};
    }

    // The passages' volumes on a layer, for the way search to keep out of: stepping into one takes the hero away.
    // `except`: the passage led to itself (-1: none).
    std::vector<NavGraph::Avoid> volumes(int layer, int except)
    {
        std::vector<NavGraph::Avoid> out;
        for (size_t l = 0; l < g_cave.links.size(); ++l)
        {
            const NavGraph::CaveLink& link = g_cave.links[l];
            if (g_cave.parts[static_cast<size_t>(link.part)].layer != layer || static_cast<int>(l) == except)
            {
                continue;
            }
            if (except >= 0 && ExploreTour::flat(link.from, g_cave.links[static_cast<size_t>(except)].from) < 100)
            {
                continue;   // (another volume at the same door)
            }
            out.push_back({link.from, ExploreTour::volumeReach(link.radius), link.height > 0 ? link.height : 65.0});
        }
        return out;
    }

    constexpr int kThroughVolumes = -2;     // for `exceptLink`: the way may pass any volume (a stop behind one)

    // A stop of the round (`calm`: its even tone), or a node on the way to something far off.
    void leadNode(uint32_t node, int layer, const std::string& name, bool calm, int exceptLink = -1)
    {
        if (ledIs(Led::Node, node, layer))
        {
            return;
        }
        Guide::Lead lead;
        lead.at = g_cave.nodes[node].p;
        lead.layer = layer;
        lead.name = name;
        lead.arrive = false;
        lead.calm = calm;
        if (exceptLink != kThroughVolumes)
        {
            lead.avoid = volumes(layer, exceptLink);
        }
        Guide::lead(lead);
        g_led = {Led::Node, node, layer};
    }

    // Something far off is led to along the cave's own ways, a stretch at a time. True when `node` is near enough
    // to be led to itself (the caller does that); false: the tone leads to a node on the way there.
    bool nearEnough(const std::vector<float>& dist, uint32_t node, int layer, const std::string& name, bool calm, int exceptLink = -1)
    {
        const uint32_t via = ExploreTour::toward(g_cave, dist, node, kLeg);
        if (via == node)
        {
            return true;
        }
        leadNode(via, layer, name, calm, exceptLink);
        return false;
    }

    void leadLink(int link, int layer, const std::string& name, const std::vector<float>& dist)
    {
        const NavGraph::CaveLink& l = g_cave.links[static_cast<size_t>(link)];
        if (!nearEnough(dist, l.node, layer, name, false, link) || ledIs(Led::Link, static_cast<uint32_t>(link), layer))
        {
            return;
        }
        Guide::Lead lead;
        lead.at = l.from;
        lead.layer = layer;
        lead.name = name;
        lead.arrive = false;
        lead.calm = false;
        lead.walkInto = true;
        lead.avoid = volumes(layer, link);
        Guide::lead(lead);
        g_led = {Led::Link, static_cast<uint32_t>(link), layer};
    }

    // ---- The boss ---------------------------------------------------------------------------------------------------
    // What is left for the end: the ways' surroundings of a boss seen, and of the places the tables put one.
    void closeBossRooms()
    {
        g_closed.assign(g_cave.nodes.size(), 0);
        g_anyClosed = false;
        std::vector<uint32_t> seeds;
        if (!g_zoneOpen)
        {
            seeds = g_bossSeeds;
        }
        if (g_boss.alive && g_boss.node != kNone)
        {
            seeds.push_back(g_boss.node);
        }
        for (uint32_t seed : seeds)
        {
            const std::vector<float> d = ExploreTour::distances(g_cave, seed);
            for (size_t i = 0; i < d.size(); ++i)
            {
                if (d[i] <= kBossRoom)
                {
                    g_closed[i] = 1;
                    g_anyClosed = true;
                }
            }
        }
    }

    // The cave's node nearest to a place of the tables or a creature (their heights are not to be trusted).
    uint32_t nodeNear(double x, double y, int layer, double reach)
    {
        uint32_t best = kNone;
        double bestD = reach;
        for (const NavGraph::CavePart& part : g_cave.parts)
        {
            if (part.layer != layer)
            {
                continue;
            }
            for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
            {
                const double d = std::hypot(g_cave.nodes[i].p.x - x, g_cave.nodes[i].p.y - y);
                if (d < bestD)
                {
                    bestD = d;
                    best = i;
                }
            }
        }
        return best;
    }

    // The first passage of the shortest chain of passages from `part` to a part `wanted` says yes to; of several
    // that lead on equally, the one nearest to the hero (`dist`: the ways' lengths from him). -1: none.
    template <class Wanted>
    int linkToward(int part, const std::vector<float>& dist, Wanted&& wanted)
    {
        const size_t n = g_cave.parts.size();
        std::vector<int> hops(n, -1);
        std::vector<int> first(n, -1);      // the passage out of `part` the chain starts with
        std::vector<int> open{part};
        hops[static_cast<size_t>(part)] = 0;
        for (size_t at = 0; at < open.size(); ++at)
        {
            const int cur = open[at];
            for (size_t l = 0; l < g_cave.links.size(); ++l)
            {
                const NavGraph::CaveLink& link = g_cave.links[l];
                if (link.part != cur || link.toPart < 0 || link.toPart == cur || link.toPart == part)
                {
                    continue;
                }
                if (cur == part && dist[link.node] >= ExploreTour::kFar)
                {
                    continue;   // no way to this passage
                }
                const int start = cur == part ? static_cast<int>(l) : first[static_cast<size_t>(cur)];
                const size_t to = static_cast<size_t>(link.toPart);
                if (hops[to] < 0)
                {
                    hops[to] = hops[static_cast<size_t>(cur)] + 1;
                    first[to] = start;
                    open.push_back(link.toPart);
                }
                else if (cur == part && hops[to] == 1 && dist[link.node] < dist[g_cave.links[static_cast<size_t>(first[to])].node])
                {
                    first[to] = start;   // a nearer passage to the same part
                }
            }
        }
        int best = -1;
        int bestHops = 0;
        for (size_t p = 0; p < n; ++p)
        {
            if (static_cast<int>(p) == part || hops[p] < 0 || !wanted(static_cast<int>(p)))
            {
                continue;
            }
            if (best < 0 || hops[p] < bestHops ||
                (hops[p] == bestHops && dist[g_cave.links[static_cast<size_t>(first[p])].node] < dist[g_cave.links[static_cast<size_t>(best)].node]))
            {
                best = first[p];
                bestHops = hops[p];
            }
        }
        return best;
    }

    void skipAround(uint32_t target, const char* why)
    {
        int count = 0;
        for (uint32_t i = 0; i < g_cave.nodes.size(); ++i)
        {
            if (g_state[i] == Unseen && g_cave.nodes[i].part == g_cave.nodes[target].part &&
                ExploreTour::flat(g_cave.nodes[i].p, g_cave.nodes[target].p) < kSkipAround)
            {
                g_state[i] = Skipped;
                remember(i);
                ++count;
            }
        }
        LOG("Explore: the stop at ({:.0f},{:.0f}) cannot be reached ({}): {} stops skipped", g_cave.nodes[target].p.x,
            g_cave.nodes[target].p.y, why, count);
        Memo& memo = g_memos[g_caveId];
        if (!memo.skippedSaid && speaking())
        {
            memo.skippedSaid = true;
            say(Lang::tr("Ein Teil ist nicht erreichbar, übersprungen", "A part cannot be reached, skipped"), false);
        }
    }

    // The hero was put somewhere else (another level, the surface) while he was led to a stop behind a passage's
    // volume: the volume does take him away, and what lies behind it in that part is not for this round.
    void tookAway()
    {
        if (!g_risky || !g_haveCave || g_riskPart < 0 || g_riskPart >= static_cast<int>(g_cave.parts.size()))
        {
            g_risky = false;
            return;
        }
        g_risky = false;
        const NavGraph::CavePart& part = g_cave.parts[static_cast<size_t>(g_riskPart)];
        int count = 0;
        for (uint32_t i = part.firstNode; i < part.firstNode + part.nodes; ++i)
        {
            if (g_state[i] == Unseen)
            {
                g_state[i] = Skipped;
                remember(i);
                ++count;
            }
        }
        g_target = kNone;
        LOG("Explore: a passage took the hero away on the way to a stop behind its volume: {} stops behind it given up", count);
    }

    // Ways out that come up within this of each other are one: the sewers of Thylysium have two volumes at one flight
    // of stairs, and the "second way out" of the first test came up where the hero had gone in.
    constexpr double kSameMouth = 1200.0;

    // The way out comes up where the hero came in.
    bool atEntry(int l)
    {
        if (g_entryLink < 0)
        {
            return false;
        }
        return l == g_entryLink ||
               ExploreTour::flat(g_cave.links[static_cast<size_t>(l)].to, g_cave.links[static_cast<size_t>(g_entryLink)].to) < kSameMouth;
    }

    // There is a way out that comes up somewhere else than where he came in.
    bool otherWayOut()
    {
        if (g_entryLink < 0)
        {
            return false;
        }
        for (int l : g_exits)
        {
            if (!atEntry(l))
            {
                return true;
            }
        }
        return false;
    }

    // The places at the surface the ways out come up at.
    int mouths()
    {
        int count = 0;
        for (size_t i = 0; i < g_exits.size(); ++i)
        {
            bool fresh = true;
            for (size_t k = 0; k < i && fresh; ++k)
            {
                fresh = ExploreTour::flat(g_cave.links[static_cast<size_t>(g_exits[i])].to, g_cave.links[static_cast<size_t>(g_exits[k])].to) >= kSameMouth;
            }
            count += fresh;
        }
        return count;
    }

    std::string exitsWords()
    {
        const int n = mouths();
        if (n == 0)
        {
            return {};
        }
        return n == 1 ? std::string(Lang::tr("ein Ausgang", "one way out"))
                      : Lang::format(Lang::plural(n, "{} Ausgang", "{} way out", "{} Ausgänge", "{} ways out"), n);
    }

    // The cave is known (again): what is said on coming in.
    void sayCave()
    {
        g_sayEnter = false;
        if (!speaking())
        {
            return;
        }
        const Memo& memo = g_memos[g_caveId];
        if (unseenLeft() == 0 && memo.finished)
        {
            say(Lang::tr("Höhle schon erkundet", "Cave already explored"), false);
            return;
        }
        const int percent = percentSeen();
        if (percent > 0)
        {
            say(Lang::format(Lang::plural(percent, "Erkundung: {} Prozent erkundet", "Exploration: {} percent explored", "Erkundung: {} Prozent erkundet",
                                 "Exploration: {} percent explored"), percent), false);
            return;
        }
        std::string s = Lang::tr("Erkundung: Höhle", "Exploration: cave");
        if (const std::string e = exitsWords(); !e.empty())
        {
            s += ", " + e;
        }
        if (const int n = levels(); n > 1)
        {
            s += ", " + Lang::format(Lang::plural(n, "{} Ebene", "{} level", "{} Ebenen", "{} levels"), n);
        }
        say(s, false);
    }

    void install(NavGraph::Cave&& cave, const World::Vec3& hero, int layer)
    {
        g_cave = std::move(cave);
        g_haveCave = g_cave.found;
        g_target = kNone;
        g_hadTarget = false;
        g_phase = Phase::Round;
        g_exitLink = -1;
        g_fromEnd.clear();
        g_fromEndNode = kNone;
        g_boss = {};
        g_zoneOpen = false;
        g_exits.clear();
        g_entryLink = -1;
        g_bossSeeds.clear();
        g_closed.clear();
        g_anyClosed = false;
        g_legStart = g_walked;
        g_lastChoice = 0;
        stopLeading();
        if (!g_haveCave)
        {
            if (!g_notFoundSaid)
            {
                g_notFoundSaid = true;
                LOG("Explore: no cave known at ({:.0f},{:.0f},{:.0f}) layer {}", hero.x, hero.y, hero.z, layer);
            }
            return;
        }
        g_notFoundSaid = false;
        const uint64_t before = g_caveId;
        g_caveId = ~0ull;
        for (const NavGraph::CavePart& p : g_cave.parts)
        {
            g_caveId = std::min(g_caveId, memoryKey(p.layer, p.key));
        }
        g_sayEnter = g_sayEnter || g_caveId != before;   // (another cave than the one he was in: said as well)
        // What was seen before. What could not be reached then is tried again when he comes in anew.
        g_state.assign(g_cave.nodes.size(), Unseen);
        for (uint32_t i = 0; i < g_cave.nodes.size(); ++i)
        {
            const auto it = g_memory.find(memoryKey(layerOf(i), g_cave.nodes[i].id));
            if (it != g_memory.end())
            {
                g_state[i] = it->second == Skipped && g_arrival ? static_cast<uint8_t>(Unseen) : it->second;
            }
        }
        // The stops at a passage are none (it would take him away): they do not count, seen from the start.
        g_door = ExploreTour::doors(g_cave);
        g_shut = ExploreTour::shutEdges(g_cave);
        ExploreTour::markStubs(g_cave, g_shut, g_door);
        g_risky = false;
        for (uint32_t i = 0; i < g_cave.nodes.size(); ++i)
        {
            if (g_door[i])
            {
                g_state[i] = Seen;
            }
        }
        Memo& memo = g_memos[g_caveId];
        if (g_arrival)
        {
            g_arrival = false;
            memo.hasEntry = true;
            memo.entry = g_arrivalAt;
            memo.entryLayer = layer;
        }
        for (size_t l = 0; l < g_cave.links.size(); ++l)
        {
            if (g_cave.links[l].toLayer == 0)
            {
                g_exits.push_back(static_cast<int>(l));
            }
        }
        // The way out that belongs to the way in: the one beside it.
        if (memo.hasEntry)
        {
            double best = kEntryExit;
            for (int l : g_exits)
            {
                const NavGraph::CaveLink& link = g_cave.links[static_cast<size_t>(l)];
                const double d = ExploreTour::flat(link.from, memo.entry);
                if (g_cave.parts[static_cast<size_t>(link.part)].layer == memo.entryLayer && d < best)
                {
                    best = d;
                    g_entryLink = l;
                }
            }
        }
        for (const GameData::BossPlace& b : GameData::bossPlaces())
        {
            const uint32_t node = nodeNear(b.at.x, b.at.y, b.at.layer, kBossNode);
            if (node != kNone)
            {
                g_bossSeeds.push_back(node);
            }
        }
        closeBossRooms();
        LOG("Explore: cave {:x}: {} parts on {} levels, {} stops ({} seen before), {} ways out (the one beside the way in: {}), {} places of a boss in the tables{}",
            g_caveId, g_cave.parts.size(), levels(), g_cave.nodes.size(), g_cave.nodes.size() - unseenLeft(), g_exits.size(), g_entryLink,
            g_bossSeeds.size(), g_cave.truncated ? ", CUT at the limit" : "");
        if (g_sayEnter)
        {
            sayCave();
        }
    }

    void leaveCave()
    {
        if (g_haveCave)
        {
            Memo& memo = g_memos[g_caveId];
            memo.finished = unseenLeft() == 0 && !g_cave.truncated;
            memo.endSaid = 0;
            LOG("Explore: the cave {:x} is left, {} percent seen{}", g_caveId, percentSeen(), memo.finished ? " (all of it)" : "");
        }
        stopLeading();
        g_haveCave = false;
        g_waiting = 0;
        g_target = kNone;
        g_paused = false;
        g_yielded = false;
        g_boss = {};
        g_hasPrev = false;
        g_walked = 0;
    }

    void setOn(bool on)
    {
        g_on = on;
        g_paused = false;
        LOG("Explore: {}", on ? "on" : "off");
        say(on ? Lang::tr("Erkundung an", "Exploration on") : Lang::tr("Erkundung aus", "Exploration off"), true);
        if (!on)
        {
            stopLeading();
            g_target = kNone;
        }
        else if (g_haveCave)
        {
            sayCave();
        }
    }

    // The bosses among the creatures the game lists: one in this cave is left for the end and led to last.
    void scanBoss(const World::Vec3& hero, int layer)
    {
        const std::vector<World::Creature> all = World::creatures(true);
        const World::Creature* found = nullptr;
        uint32_t foundNode = kNone;
        double foundD = 1e300;
        int onLayer = 0;
        double farthest = 0;
        for (const World::Creature& c : all)
        {
            if (c.layer == layer)
            {
                ++onLayer;
                farthest = std::max(farthest, std::hypot(c.at.x - hero.x, c.at.y - hero.y));
            }
            if (!c.hostile || c.mine || GameData::monsterType(c.creatureId) != 2)
            {
                continue;
            }
            const uint32_t node = nodeNear(c.at.x, c.at.y, c.layer, kBossNode);
            if (node == kNone)
            {
                continue;
            }
            const double d = c.ref == g_boss.ref && g_boss.alive ? -1.0 : std::hypot(c.at.x - hero.x, c.at.y - hero.y);
            if (d < foundD)
            {
                foundD = d;
                found = &c;
                foundNode = node;
            }
        }
        const ULONGLONG now = GetTickCount64();
        if (Config::settings.logLevel >= 2 && now - g_lastTrace > 5000)
        {
            g_lastTrace = now;
            LOG("Explore: hero ({:.0f},{:.0f},{:.0f}) layer {}; {} creatures listed on it, the farthest {:.0f} away; boss {}; {} percent seen, {} stops left",
                hero.x, hero.y, hero.z, layer, onLayer, farthest, g_boss.alive ? g_boss.name : "none", percentSeen(), unseenLeft());
        }
        if (found)
        {
            const bool fresh = !g_boss.alive || g_boss.ref != found->ref;
            const bool moved = g_boss.node != foundNode;
            g_boss.alive = true;
            g_boss.ref = found->ref;
            g_boss.at = found->at;
            g_boss.layer = found->layer;
            g_boss.node = foundNode;
            g_boss.name = found->name.empty() ? std::string(Lang::tr("Boss", "boss")) : found->name;
            if (fresh)
            {
                LOG("Explore: boss '{}' (creature {}, ref {:x}) at ({:.0f},{:.0f}) layer {}, {:.0f} from the hero", g_boss.name, found->creatureId,
                    found->ref, found->at.x, found->at.y, found->layer, std::hypot(found->at.x - hero.x, found->at.y - hero.y));
                if (speaking() && found->layer == layer && g_phase != Phase::ToBoss && std::hypot(found->at.x - hero.x, found->at.y - hero.y) < kBossNear)
                {
                    say(Lang::format(Lang::tr("Boss in der Nähe: {}, {}", "Boss nearby: {}, {}"), g_boss.name,
                            Directions::place(found->at.x - hero.x, found->at.y - hero.y)), false);
                }
            }
            if (fresh || moved)
            {
                closeBossRooms();
                g_fromEndNode = kNone;
            }
        }
        else if (g_boss.alive && g_boss.layer == layer && std::hypot(g_boss.at.x - hero.x, g_boss.at.y - hero.y) < kBossGone)
        {
            // No longer listed with the hero beside his place: dead. (Out of the list's reach he is only not seen.)
            LOG("Explore: the boss '{}' is gone", g_boss.name);
            g_boss.alive = false;
            g_zoneOpen = true;
            closeBossRooms();
            g_fromEndNode = kNone;
            if (g_phase == Phase::ToBoss)
            {
                stopLeading();
                g_phase = Phase::Round;
                g_target = kNone;
                g_lastChoice = 0;
            }
        }
    }

    // The ways' lengths from where the round is to end in the hero's part: the boss, else the way out.
    const std::vector<float>* fromEnd(int part)
    {
        uint32_t end = kNone;
        if (g_boss.alive && g_boss.node != kNone && g_cave.nodes[g_boss.node].part == part)
        {
            end = g_boss.node;
        }
        else
        {
            const bool others = otherWayOut();
            for (int l : g_exits)
            {
                if (g_cave.links[static_cast<size_t>(l)].part == part && !(others && atEntry(l)))
                {
                    end = g_cave.links[static_cast<size_t>(l)].node;
                    break;
                }
            }
        }
        if (end == kNone)
        {
            return nullptr;
        }
        if (end != g_fromEndNode)
        {
            g_fromEndNode = end;
            g_fromEnd = ExploreTour::distances(g_cave, end);
        }
        return &g_fromEnd;
    }

    // "All explored ...": once per visit of a cave. Going through a passage to another level builds the cave anew and
    // starts the round again, which found everything seen and said it a second time.
    enum EndKind { EndToBoss = 1, EndToExit = 2 };
    void sayEnd(EndKind kind, const std::string& text)
    {
        Memo& memo = g_memos[g_caveId];
        if (memo.endSaid == kind)
        {
            LOG("Explore: '{}' was said in this visit already", text);
            return;
        }
        memo.endSaid = kind;
        say(text, false);
    }

    void toBoss(int layer, uint32_t here)
    {
        if (g_phase != Phase::ToBoss)
        {
            g_phase = Phase::ToBoss;
            g_target = kNone;
            LOG("Explore: all else is seen: to the boss '{}'", g_boss.name);
            sayEnd(EndToBoss, Lang::format(Lang::tr("Alles erkundet. Jetzt zum Boss: {}", "All explored. Now to the boss: {}"), g_boss.name));
        }
        // (Through what was left for the end: that is where he is.)
        const int part = g_cave.nodes[here].part;
        const std::vector<float> dist = ExploreTour::distances(g_cave, here);
        if (g_boss.layer == layer && g_cave.nodes[g_boss.node].part == part)
        {
            if (nearEnough(dist, g_boss.node, layer, g_boss.name, false) && !ledIs(Led::Boss, g_boss.ref, layer))
            {
                Guide::Lead lead;
                lead.at = g_boss.at;
                lead.layer = layer;
                lead.name = g_boss.name;
                lead.arrive = true;
                lead.calm = false;
                lead.avoid = volumes(layer, -1);
                Guide::leadCreature(g_boss.ref, lead);
                g_led = {Led::Boss, g_boss.ref, layer};
            }
            return;
        }
        const int bossPart = g_cave.nodes[g_boss.node].part;
        const int link = linkToward(part, dist, [&](int p) { return p == bossPart; });
        if (link >= 0)
        {
            leadLink(link, layer, std::string(Lang::tr("Durchgang", "passage")), dist);
        }
        else
        {
            stopLeading();   // no known way to his part
        }
    }

    void toExit(const World::Vec3& hero, int layer, int part, const std::vector<float>& dist)
    {
        const Memo& memo = g_memos[g_caveId];
        if (g_phase != Phase::ToExit)
        {
            // Which way out: with two or more, not the one he came in by; of those left the nearest (in this part
            // before any other).
            g_phase = Phase::ToExit;
            g_target = kNone;
            const bool others = otherWayOut();
            g_exitLink = -1;
            double best = 1e300;
            for (int l : g_exits)
            {
                if (others && atEntry(l))
                {
                    continue;
                }
                const NavGraph::CaveLink& link = g_cave.links[static_cast<size_t>(l)];
                double cost = 1e200;
                if (link.part == part)
                {
                    cost = dist[link.node] < ExploreTour::kFar ? dist[link.node] : 1e100;
                }
                else if (linkToward(part, dist, [&](int p) { return p == link.part; }) >= 0)
                {
                    cost = 1e50 + ExploreTour::flat(link.from, hero);
                }
                if (cost < best)
                {
                    best = cost;
                    g_exitLink = l;
                }
            }
            if (g_exitLink >= 0)
            {
                const NavGraph::CaveLink& link = g_cave.links[static_cast<size_t>(g_exitLink)];
                std::string s = others ? std::string(Lang::tr("Alles erkundet. Zum zweiten Ausgang", "All explored. To the second way out"))
                                       : std::string(Lang::tr("Alles erkundet. Zurück zum Ausgang", "All explored. Back to the way out"));
                if (link.part == part && dist[link.node] < ExploreTour::kFar)
                {
                    s += ", " + Directions::distance(dist[link.node]);
                }
                else if (link.part != part)
                {
                    s += Lang::tr(", auf einer anderen Ebene", ", on another level");
                }
                LOG("Explore: all is seen: to the way out at ({:.0f},{:.0f}) of part {}", link.from.x, link.from.y, link.part);
                sayEnd(EndToExit, s);
            }
            else if (memo.hasEntry)
            {
                LOG("Explore: all is seen, no way out in the tables: back to where the hero came in, ({:.0f},{:.0f}) layer {}", memo.entry.x,
                    memo.entry.y, memo.entryLayer);
                sayEnd(EndToExit, Lang::tr("Alles erkundet. Zurück zum Eingang", "All explored. Back to the way in"));
            }
            else
            {
                LOG("Explore: all is seen, no way out known");
                sayEnd(EndToExit, Lang::tr("Alles erkundet. Die Mod kennt keinen Ausgang", "All explored. The mod knows no way out"));
                stopLeading();
                g_phase = Phase::Done;
                return;
            }
        }
        const std::string passage(Lang::tr("Durchgang", "passage"));
        if (g_exitLink >= 0)
        {
            const NavGraph::CaveLink& link = g_cave.links[static_cast<size_t>(g_exitLink)];
            if (link.part == part)
            {
                leadLink(g_exitLink, layer, std::string(Lang::tr("Ausgang", "way out")), dist);
                return;
            }
            const int via = linkToward(part, dist, [&](int p) { return p == link.part; });
            if (via >= 0)
            {
                leadLink(via, layer, passage, dist);
            }
            return;
        }
        // Where he came in.
        if (memo.entryLayer == layer)
        {
            const std::string name(Lang::tr("Eingang der Höhle", "the cave's way in"));
            const uint32_t node = nodeNear(memo.entry.x, memo.entry.y, layer, kInCave);
            if ((node == kNone || g_cave.nodes[node].part != part || nearEnough(dist, node, layer, name, false)) && !ledIs(Led::Entry, 0, layer))
            {
                Guide::Lead lead;
                lead.at = memo.entry;
                lead.layer = layer;
                lead.name = name;
                lead.arrive = true;
                lead.calm = false;
                // (Not past the volumes either - but the place he came in at lies right beside one: NavGraph leaves
                // out those the target lies in.)
                lead.avoid = volumes(layer, -1);
                Guide::lead(lead);
                g_led = {Led::Entry, 0, layer};
            }
            return;
        }
        const int via = linkToward(part, dist, [&](int p) { return g_cave.parts[static_cast<size_t>(p)].layer == memo.entryLayer; });
        if (via >= 0)
        {
            leadLink(via, layer, passage, dist);
        }
    }

    // Where to lead now.
    void steer(const World::Vec3& hero, int layer, uint32_t here, ULONGLONG now)
    {
        if (g_phase == Phase::Done)
        {
            return;
        }
        if (g_phase == Phase::ToBoss)
        {
            if (g_boss.alive)
            {
                toBoss(layer, here);
                return;
            }
            g_phase = Phase::Round;
        }
        const int part = g_cave.nodes[here].part;
        // The ways from where he stands; not through what is left for the end, unless he stands in it.
        const bool around = g_anyClosed && !g_closed[here];
        std::vector<float> dist = ExploreTour::distances(g_cave, here, around ? &g_closed : nullptr, &g_shut);
        // The stop led to cannot be reached: no way to it, or the way ends before it and he stands at its end, or he
        // has walked far more than it was away.
        if (g_target != kNone && g_state[g_target] == Unseen)
        {
            const Guide::Progress p = Guide::progress();
            const bool direct = g_led.kind == Led::Node && g_led.id == g_target;   // (not a node on the way to it)
            if (p.settled && p.noWay)
            {
                skipAround(g_target, "no way");
                g_target = kNone;
            }
            else if (direct && p.settled && p.hasWay && p.gap > 0 && p.endDistance < 60)
            {
                if (ExploreTour::flat(hero, g_cave.nodes[g_target].p) <= kBeside)
                {
                    // As near as it gets, and that is beside it (the stop lies in a nook the fine grid does not
                    // get into): seen.
                    g_state[g_target] = Seen;
                    remember(g_target);
                }
                else
                {
                    skipAround(g_target, "the way ends before it");
                }
                g_target = kNone;
            }
            else if (g_walked - g_legStart > 4 * g_legLength + 2400)
            {
                skipAround(g_target, "walked far more than the way");
                g_target = kNone;
            }
        }
        if (g_target != kNone && g_state[g_target] != Unseen)
        {
            g_target = kNone;
        }
        const bool roundLed = g_phase == Phase::Round && g_target != kNone && Guide::leading();
        if (roundLed && now - g_lastChoice < kChoice)
        {
            return;
        }
        g_lastChoice = now;
        uint32_t pick = ExploreTour::choose(g_cave, g_state, dist, fromEnd(part), g_target);
        if (pick == kNone)
        {
            // No stop left. From here on it is about passages, and those are led to by walking into their volume: the
            // ways through the volumes count (the third test gave up the other levels because the passage to them
            // "could not be reached").
            dist = ExploreTour::distances(g_cave, here, around ? &g_closed : nullptr);
        }
        if (pick != kNone)
        {
            if (pick != g_target)
            {
                // A stop far off after one near: this branch is done, the round turns back.
                if (g_hadTarget && dist[pick] > kBack && g_phase == Phase::Round)
                {
                    Cues::play(Cues::Kind::Bend);
                }
                if (Config::settings.logLevel >= 2)
                {
                    LOG("Explore: next stop node {} at ({:.0f},{:.0f}), {:.0f} along the ways; {} left", g_cave.nodes[pick].id,
                        g_cave.nodes[pick].p.x, g_cave.nodes[pick].p.y, dist[pick], unseenLeft());
                }
                g_target = pick;
                g_hadTarget = true;
                g_legStart = g_walked;
                g_legLength = dist[pick];
            }
            g_phase = Phase::Round;
            g_risky = false;
            const std::string name(Lang::tr("Erkundung", "exploration"));
            if (nearEnough(dist, pick, layer, name, true))
            {
                leadNode(pick, layer, name, true);
            }
            return;
        }
        // What lies behind a passage's volume in this part: a larger piece of the cave that the ways reach only through
        // a volume. The volumes' size is only estimated, so it is tried: when the volume does take the hero away, the
        // piece is given up (tookAway). Before the other parts: a piece left over here would draw the round back
        // from them again and again.
        if (const uint32_t behind = ExploreTour::choose(g_cave, g_state, dist, fromEnd(part), g_target); behind != kNone)
        {
            if (behind != g_target)
            {
                LOG("Explore: next stop node {} at ({:.0f},{:.0f}), {:.0f} along the ways, behind a passage's volume; {} left",
                    g_cave.nodes[behind].id, g_cave.nodes[behind].p.x, g_cave.nodes[behind].p.y, dist[behind], unseenLeft());
                g_target = behind;
                g_hadTarget = true;
                g_legStart = g_walked;
                g_legLength = dist[behind];
            }
            g_phase = Phase::Round;
            g_risky = true;
            g_riskPart = part;
            const std::string name(Lang::tr("Erkundung", "exploration"));
            if (nearEnough(dist, behind, layer, name, true, kThroughVolumes))
            {
                leadNode(behind, layer, name, true, kThroughVolumes);
            }
            return;
        }
        // Nothing left here that can be reached. Another part with stops left?
        const int link = linkToward(part, dist, [&](int p) {
            const NavGraph::CavePart& other = g_cave.parts[static_cast<size_t>(p)];
            for (uint32_t i = other.firstNode; i < other.firstNode + other.nodes; ++i)
            {
                if (g_state[i] == Unseen && !(g_anyClosed && g_closed[i]))
                {
                    return true;
                }
            }
            return false;
        });
        if (link >= 0)
        {
            const NavGraph::CaveLink& l = g_cave.links[static_cast<size_t>(link)];
            if (g_phase != Phase::ToPart)
            {
                LOG("Explore: this part is seen: through the passage at ({:.0f},{:.0f}) to part {} on layer {}", l.from.x, l.from.y, l.toPart,
                    l.toLayer);
                say(l.toLayer != layer ? Lang::tr("Diese Ebene ist erkundet. Weiter zur nächsten Ebene", "This level is explored. On to the next level")
                                       : Lang::tr("Dieser Teil ist erkundet. Weiter zum nächsten Teil", "This part is explored. On to the next part"),
                    false);
            }
            g_phase = Phase::ToPart;
            g_target = kNone;
            leadLink(link, layer, std::string(Lang::tr("Durchgang", "passage")), dist);
            return;
        }
        // What was left for the end.
        if (around)
        {
            if (g_boss.alive)
            {
                toBoss(layer, here);
                return;
            }
            // The tables put a boss here, the game shows none: its place is a stop like any.
            LOG("Explore: no boss seen at the place the tables put one: it is a stop like any");
            g_zoneOpen = true;
            closeBossRooms();
            g_lastChoice = 0;
            return;
        }
        // Stops no way leads to (a part no passage leads to, a cave cut at the limit).
        if (const size_t left = unseenLeft(); left > 0)
        {
            for (uint32_t i = 0; i < g_cave.nodes.size(); ++i)
            {
                if (g_state[i] == Unseen)
                {
                    g_state[i] = Skipped;
                    remember(i);
                }
            }
            LOG("Explore: {} of {} stops are left that no way leads to from part {} (node {} at ({:.0f},{:.0f})): skipped", left,
                g_cave.nodes.size(), part, g_cave.nodes[here].id, g_cave.nodes[here].p.x, g_cave.nodes[here].p.y);
        }
        if (g_boss.alive)
        {
            toBoss(layer, here);
            return;
        }
        toExit(hero, layer, part, dist);
    }
}

void Explore::toggle()
{
    g_toggle = World::hero() != nullptr;
}

bool Explore::pause()
{
    World::Pos hp;
    if (!g_on || g_paused || !g_haveCave || !World::heroPos(hp) || hp.sz == 0)
    {
        return false;
    }
    g_paused = true;
    stopLeading();
    g_target = kNone;
    LOG("Explore: paused");
    say(Lang::tr("Erkundung pausiert", "Exploration paused"), true);
    return true;
}

bool Explore::sayProgress()
{
    World::Pos hp;
    if (!g_on || !g_haveCave || !World::heroPos(hp) || hp.sz == 0)
    {
        return false;
    }
    const World::Vec3 hero = World::global(hp);
    const int percent = percentSeen();
    const bool toBossNow = g_phase == Phase::ToBoss && g_boss.alive && !g_paused;
    std::string s;
    if (g_paused)
    {
        s = Lang::format(Lang::plural(percent, "Erkundung pausiert, {} Prozent erkundet", "Exploration paused, {} percent explored",
                                      "Erkundung pausiert, {} Prozent erkundet", "Exploration paused, {} percent explored"), percent);
    }
    else if (toBossNow)
    {
        s = Lang::format(Lang::tr("Alles erkundet. Boss: {}", "All explored. Boss: {}"), g_boss.name);
        if (g_boss.layer == hp.sz)
        {
            s += ", " + Directions::place(g_boss.at.x - hero.x, g_boss.at.y - hero.y);
        }
    }
    else if (unseenLeft() == 0)
    {
        s = g_phase == Phase::Done && g_memos[g_caveId].finished ? Lang::tr("Höhle schon erkundet", "Cave already explored")
                                                                 : Lang::tr("Alles erkundet", "All explored");
    }
    else
    {
        s = Lang::format(Lang::plural(percent, "Erkundung: {} Prozent erkundet", "Exploration: {} percent explored", "Erkundung: {} Prozent erkundet",
                                      "Exploration: {} percent explored"), percent);
    }
    // The way out of this level: the one the round ends at when it is over, else the nearest.
    if (!toBossNow)
    {
        int nearest = -1;
        double best = 1e300;
        for (int l : g_exits)
        {
            const NavGraph::CaveLink& link = g_cave.links[static_cast<size_t>(l)];
            const double d = l == g_exitLink && g_phase == Phase::ToExit ? -1.0 : ExploreTour::flat(link.from, hero);
            if (g_cave.parts[static_cast<size_t>(link.part)].layer == hp.sz && d < best)
            {
                best = d;
                nearest = l;
            }
        }
        if (nearest >= 0)
        {
            const NavGraph::CaveLink& link = g_cave.links[static_cast<size_t>(nearest)];
            s += ". " + Lang::format(Lang::tr("Ausgang: {}", "Way out: {}"), Directions::place(link.from.x - hero.x, link.from.y - hero.y));
        }
        if (g_boss.alive)
        {
            s += ". " + Lang::format(Lang::tr("Boss: {}", "Boss: {}"), g_boss.name);
        }
    }
    say(s, true);
    return true;
}

void Explore::frame()
{
    if (!g_configRead)
    {
        g_configRead = true;
        g_on = Config::settings.exploreGuide;
    }
    const ULONGLONG now = GetTickCount64();
    if ((Keys::pressed(kToggleKey) && Keys::shift() && !Keys::ctrl() && !Keys::alt() && Keys::gameHasFocus() && !Menu::active() &&
        World::hero()) || g_toggle)
    {
        g_toggle = false;
        if (g_on && g_paused)
        {
            // The round paused with Backspace goes on.
            g_paused = false;
            g_lastChoice = 0;
            LOG("Explore: goes on");
            say(Lang::tr("Erkundung geht weiter", "Exploration goes on"), true);
        }
        else
        {
            setOn(!g_on);
        }
    }
    World::Pos hp;
    if (!World::hero() || !World::heroPos(hp))
    {
        // No game (the main menu, loading): the cave is left; after a moment also where he came from is forgotten.
        if (!g_heroGone)
        {
            g_heroGone = now;
        }
        if (g_haveCave || g_waiting || Guide::leading())
        {
            leaveCave();
        }
        if (now - g_heroGone > 1500)
        {
            g_lastLayer = kNoLayer;
        }
        // In the main menu another hero or save may be chosen: what was seen belongs to the one before.
        if (!g_memos.empty() && Rmlx::visibleDocument("mainMenu_main"))
        {
            LOG("Explore: main menu, what was seen in {} caves is forgotten", g_memos.size());
            g_memory.clear();
            g_memos.clear();
        }
        return;
    }
    g_heroGone = 0;
    const World::Vec3 hero = World::global(hp);
    const int layer = hp.sz;
    if (layer != g_lastLayer)
    {
        tookAway();
        if (layer != 0 && GameData::ready())
        {
            // Into a cave (or to another of its levels: that is said only when it turns out to be another cave).
            // From the surface: this is where he came in.
            g_sayEnter = g_lastLayer == 0 || g_lastLayer == kNoLayer;
            bool fromSurface = g_lastLayer == 0;
            for (const GameData::Passage& p : GameData::passages())
            {
                fromSurface = fromSurface || (p.from.layer == 0 && p.to.layer == layer && std::hypot(p.to.x - hero.x, p.to.y - hero.y) < kEntryNear);
            }
            if (fromSurface)
            {
                g_arrival = true;
                g_arrivalAt = hero;
            }
            LOG("Explore: the hero is on layer {} at ({:.0f},{:.0f},{:.0f}), from {}{}", layer, hero.x, hero.y, hero.z,
                g_lastLayer == kNoLayer ? std::string("a game just loaded") : std::format("layer {}", g_lastLayer),
                fromSurface ? " (in from the surface)" : "");
        }
        if (layer == 0 || GameData::ready())
        {
            g_lastLayer = layer;   // (a game loaded in a cave: looked at once the tables are read)
        }
    }
    if (layer == 0)
    {
        if (g_haveCave || g_waiting || Guide::leading())
        {
            leaveCave();
        }
        g_arrival = false;
        g_sayEnter = false;
        return;
    }
    if (now - g_lastTick < kTick || !GameData::ready())
    {
        return;
    }
    g_lastTick = now;
    // How far he walks; a jump is a passage (or a portal) to somewhere else.
    bool jumped = false;
    if (g_hasPrev)
    {
        const double step = ExploreTour::flat(hero, g_prev);
        jumped = step > kJump;
        if (!jumped)
        {
            g_walked += step;
        }
        else
        {
            tookAway();
        }
    }
    g_prev = hero;
    g_hasPrev = true;
    // The cave around him.
    NavGraph::Cave built;
    if (g_waiting && NavGraph::caveResult(built) && built.ticket == g_waiting)
    {
        g_waiting = 0;
        install(std::move(built), hero, layer);
        jumped = false;
    }
    const ExploreTour::Blocked walls = wallsOf(layer);
    const uint32_t here = g_haveCave && !jumped ? ExploreTour::nodeAt(g_cave, layer, hero, walls, kInCave, &g_door) : kNone;
    if (here == kNone)
    {
        // Not in a cave known: asked for (once; again after a while when none was found there).
        if (!g_waiting && (jumped || g_asked == 0 || now - g_asked > kAskAgain))
        {
            std::vector<NavGraph::PassageEnd> passages;
            for (const GameData::Passage& p : GameData::passages())
            {
                passages.push_back({{p.from.x, p.from.y, p.from.z}, {p.to.x, p.to.y, p.to.z}, p.from.layer, p.to.layer, p.radius, p.height});
            }
            g_waiting = ++g_ticket;
            g_asked = now;
            NavGraph::requestCave(hero, layer, std::move(passages), g_waiting);
        }
        if (g_haveCave)
        {
            g_haveCave = false;
            stopLeading();
            g_target = kNone;
        }
        return;
    }
    // What he sees from here counts, whether the guide leads or not.
    ExploreTour::look(g_cave, layer, hero, g_state, walls, [](uint32_t node) { remember(node); });
    if (now - g_lastBossScan >= 1000)
    {
        g_lastBossScan = now;
        scanBoss(hero, layer);
    }
    if (!g_on || g_paused)
    {
        if (Guide::leading())
        {
            stopLeading();
        }
        return;
    }
    if (Guide::active())
    {
        // The player's own target comes first.
        if (!g_yielded)
        {
            g_yielded = true;
            g_target = kNone;
            g_led = {};
            LOG("Explore: the player's target comes first");
        }
        return;
    }
    if (g_yielded)
    {
        g_yielded = false;
        g_lastChoice = 0;
        LOG("Explore: goes on after the player's target");
        if (g_phase != Phase::Done)
        {
            say(Lang::tr("Erkundung geht weiter", "Exploration goes on"), false);
        }
    }
    if (g_sayEnter)
    {
        sayCave();
    }
    // A cave all seen before and left: nothing to lead to.
    if (g_phase == Phase::Round && unseenLeft() == 0 && g_memos[g_caveId].finished && !g_boss.alive)
    {
        g_phase = Phase::Done;
        stopLeading();
    }
    steer(hero, layer, here, now);
}
