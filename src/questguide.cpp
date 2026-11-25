#include "questguide.h"
#include "gamedata.h"
#include "guide.h"
#include "lang.h"
#include "log.h"
#include "queststate.h"
#include "speech.h"
#include "world.h"

#include <cmath>
#include <format>
#include <vector>

namespace
{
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
}

bool QuestGuide::track(uint32_t entry, uint32_t step, const std::string& title)
{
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
    LOG("QuestGuide: entry {} step {}: state {} / {}", entry, step, static_cast<int>(QuestState::of(entry)),
        static_cast<int>(QuestState::of(step)));
    World::Creature c;
    // 0. Done and to be reported: the one to report to (or the giver) first.
    if (QuestState::of(step) == QuestState::TaskFulfilled)
    {
        std::vector<uint32_t> report;
        if (q->reportTo) report.push_back(q->reportTo);
        if (q->giver) report.push_back(q->giver);
        if (nearestCreature(report, hero, c))
        {
            LOG("QuestGuide: {} fulfilled -> report to {} '{}'", step, c.taskId, c.name);
            Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name));
            return true;
        }
        for (uint32_t t : report)
        {
            GameData::Place p;
            if (GameData::taskCreaturePlace(t, p))
            {
                Guide::setPlace(toVec(p, hero), title);
                return true;
            }
        }
    }
    // 1. The quest's own creatures, alive.
    if (nearestCreature(q->creatures, hero, c))
    {
        LOG("QuestGuide: {} -> creature {} '{}'", step, c.taskId, c.name);
        Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name));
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
        Guide::setPlace(toVec(*best, hero), title);
        return true;
    }
    // 4. Whom to report to, or the giver: alive near, else where the tables put him; last the quest's creatures where
    // they stand in the tables (not near yet).
    std::vector<uint32_t> people;
    if (q->reportTo) people.push_back(q->reportTo);
    if (q->giver) people.push_back(q->giver);
    if (nearestCreature(people, hero, c))
    {
        LOG("QuestGuide: {} -> report to {} '{}'", step, c.taskId, c.name);
        Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name));
        return true;
    }
    people.insert(people.end(), q->creatures.begin(), q->creatures.end());
    for (uint32_t t : people)
    {
        GameData::Place p;
        if (GameData::taskCreaturePlace(t, p))
        {
            LOG("QuestGuide: {} -> task creature {} at ({:.0f}, {:.0f})", step, t, p.x, p.y);
            Guide::setPlace(toVec(p, hero), title);
            return true;
        }
    }
    LOG("QuestGuide: {} has no place", step);
    return false;
}
