#include "questguide.h"
#include "gamedata.h"
#include "guide.h"
#include "lang.h"
#include "log.h"
#include "queststate.h"
#include "speech.h"
#include "world.h"

#include <windows.h>

#include <cmath>
#include <format>
#include <vector>

namespace
{
    constexpr double kWithHero = 320;   // a victim this near (8 m) has been found and follows

    // The guide leads to where the tables put a figure that was not near yet: once it is (the game creates it when
    // the hero comes close, and it may stand or walk elsewhere), the guide follows the figure itself.
    struct Watch
    {
        uint32_t serial = 0;            // the guide's target this belongs to (0: none)
        std::vector<uint32_t> tasks;
        std::string title;
    } g_watch;

    // The nearest living creature with one of these task numbers.
    bool nearestCreature(const std::vector<uint32_t>& tasks, const World::Vec3& hero, World::Creature& out)
    {
        double best = 1e18;
        bool found = false;
        for (const World::Creature& c : World::creatures())
        {
            for (uint32_t t : tasks)
            {
                if (c.taskId == t)
                {
                    const double d = std::hypot(c.at.x - hero.x, c.at.y - hero.y);
                    if (d < best)
                    {
                        best = d;
                        out = c;
                        found = true;
                    }
                }
            }
        }
        return found;
    }

    World::Vec3 toVec(const GameData::Place& p, const World::Vec3& hero)
    {
        // The tables' areas have no height: the hero's (as for map markers).
        return {p.x, p.y, p.z != 0 ? p.z : hero.z};
    }

    // Where the tables put the nearest of these task creatures; `watch`: the figure itself once it is near.
    bool toTablePlace(const std::vector<uint32_t>& tasks, const World::Vec3& hero, const std::string& title, uint32_t step)
    {
        GameData::Place best;
        double bestD = 1e18;
        uint32_t who = 0;
        for (uint32_t t : tasks)
        {
            GameData::Place p;
            if (GameData::taskCreaturePlace(t, p))
            {
                const double d = std::hypot(p.x - hero.x, p.y - hero.y);
                if (d < bestD)
                {
                    bestD = d;
                    best = p;
                    who = t;
                }
            }
        }
        if (!who)
        {
            return false;
        }
        LOG("QuestGuide: {} -> task creature {} at ({:.0f}, {:.0f}), {:.0f} m away", step, who, best.x, best.y,
            bestD / World::kUnitsPerMetre);
        Guide::setPlace(toVec(best, hero), title, best.layer);
        g_watch = {Guide::serial(), tasks, title};
        return true;
    }
}

void QuestGuide::frame()
{
    if (!g_watch.serial)
    {
        return;
    }
    if (g_watch.serial != Guide::serial())
    {
        g_watch = {};   // another target since
        return;
    }
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    World::Pos hp;
    if (now - last < 500 || !World::heroPos(hp))
    {
        return;
    }
    last = now;
    World::Creature c;
    if (nearestCreature(g_watch.tasks, World::global(hp), c))
    {
        LOG("QuestGuide: task creature {} '{}' is near now: following it", c.taskId, c.name);
        const std::string title = std::format("{}: {}", g_watch.title, c.name);
        g_watch = {};
        Guide::setCreature(c.ref, c.at, title, c.layer);
    }
}

bool QuestGuide::track(uint32_t entry, uint32_t step, const std::string& title)
{
    g_watch = {};
    World::Pos hp;
    if (!GameData::ready() || !World::heroPos(hp))
    {
        return false;
    }
    const World::Vec3 hero = World::global(hp);
    const GameData::Quest* q = GameData::quest(step);
    if (!q)
    {
        q = GameData::quest(entry);
    }
    if (!q)
    {
        LOG("QuestGuide: quest {} / {} unknown", entry, step);
        return false;
    }
    const QuestState::State state = QuestState::of(step);
    LOG("QuestGuide: entry {} step {}: state {} / {}", entry, step, static_cast<int>(QuestState::of(entry)),
        static_cast<int>(state));
    std::vector<uint32_t> people;   // whom to report to, else the giver
    if (q->reportTo) people.push_back(q->reportTo);
    if (q->giver) people.push_back(q->giver);
    World::Creature c;
    // 0. Done and to be reported: the one to report to (or the giver) first.
    if (state == QuestState::TaskFulfilled)
    {
        if (nearestCreature(people, hero, c))
        {
            LOG("QuestGuide: {} fulfilled -> report to {} '{}'", step, c.taskId, c.name);
            Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name), c.layer);
            return true;
        }
        if (toTablePlace(people, hero, title, step))
        {
            return true;
        }
    }
    // 1. The quest's own creatures, alive. A victim already at the hero's side (found, he follows): back to the one
    // who waits for him.
    if (nearestCreature(q->creatures, hero, c))
    {
        if (q->rescue && std::hypot(c.at.x - hero.x, c.at.y - hero.y) < kWithHero)
        {
            World::Creature to;
            if (nearestCreature(people, hero, to))
            {
                LOG("QuestGuide: {}: '{}' is with the hero -> back to {} '{}'", step, c.name, to.taskId, to.name);
                Guide::setCreature(to.ref, to.at, std::format("{}: {}", title, to.name), to.layer);
                return true;
            }
            if (toTablePlace(people, hero, title, step))
            {
                return true;
            }
        }
        LOG("QuestGuide: {} -> creature {} '{}'", step, c.taskId, c.name);
        Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name), c.layer);
        return true;
    }
    // 2. Task items, 3. places to reach.
    std::vector<GameData::Place> places;
    for (uint32_t item : q->items)
    {
        GameData::Place p;
        if (GameData::taskItemPlace(item, p))
        {
            places.push_back(p);
        }
    }
    places.insert(places.end(), q->areas.begin(), q->areas.end());
    if (!places.empty())
    {
        const GameData::Place* best = nullptr;
        double bestD = 1e18;
        for (const GameData::Place& p : places)
        {
            const double d = std::hypot(p.x - hero.x, p.y - hero.y);
            if (d < bestD)
            {
                bestD = d;
                best = &p;
            }
        }
        LOG("QuestGuide: {} -> place ({:.0f}, {:.0f})", step, best->x, best->y);
        Guide::setPlace(toVec(*best, hero), title, best->layer);
        return true;
    }
    // 4. Under way: the quest's creatures where the tables put them (not near enough to exist yet: a missing son, a
    // beast to kill); before the giver, who has nothing more to say.
    const bool offered = state == QuestState::PrecondsAwaiting || state == QuestState::PrecondsFulfilled;
    if (!offered && toTablePlace(q->creatures, hero, title, step))
    {
        return true;
    }
    // 5. Whom to report to, or the giver: alive near, else where the tables put him; last the quest's creatures.
    if (nearestCreature(people, hero, c))
    {
        LOG("QuestGuide: {} -> report to {} '{}'", step, c.taskId, c.name);
        Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name), c.layer);
        return true;
    }
    if (toTablePlace(people, hero, title, step) || toTablePlace(q->creatures, hero, title, step))
    {
        return true;
    }
    LOG("QuestGuide: {} has no place", step);
    return false;
}
