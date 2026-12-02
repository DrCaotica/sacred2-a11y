#include "questguide.h"
#include "gamedata.h"
#include "guide.h"
#include "lang.h"
#include "log.h"
#include "queststate.h"
#include "speech.h"
#include "world.h"

#include <windows.h>

#include <algorithm>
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
                // (One the game has not placed yet waits at the height 0 or 1: the tables' place serves until then.)
                if (c.taskId == t && c.active)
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
    // `what`: said after the quest's title, so that it is clear whom the way leads to ("Michel, der
    // Schmiedelehrling: Questziel" is not the way back to Michel).
    bool toTablePlace(const std::vector<uint32_t>& tasks, const World::Vec3& hero, const std::string& title, uint32_t step,
        const char* what)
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
        Guide::setPlace(toVec(best, hero), std::format("{}: {}", title, what), best.layer);
        if (best.z == 0)
        {
            Guide::heightUnknown();
        }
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

bool QuestGuide::figureAt(double x, double y, const std::string& name)
{
    World::Pos hp;
    uint32_t task = 0;
    GameData::Place p;
    // Only a figure the tables put right there (1 m): within 4 m it took a figure of another quest that stands
    // beside the symbol's place (a class quest's goal in the church of Thylysium became task creature 3765).
    if (!World::heroPos(hp) || hp.sz != 0 || !GameData::taskCreatureAt(x, y, 40, task, p))
    {
        return false;
    }
    const World::Vec3 hero = World::global(hp);
    const std::vector<uint32_t> tasks{task};
    World::Creature c;
    if (nearestCreature(tasks, hero, c))
    {
        // One to bring somewhere who is at the hero's side already (the ox of "Sichere Lieferung" in the hunters'
        // camp: the map's only symbol of the quest stands on it, 5 m from the hero): on to the one who waits for it.
        if (std::hypot(c.at.x - hero.x, c.at.y - hero.y) < kWithHero)
        {
            for (uint32_t id : GameData::questsNaming(task))
            {
                const GameData::Quest* q = GameData::quest(id);
                const QuestState::State st = QuestState::of(id);
                const bool running = st == QuestState::TaskNotFulfilled || st == QuestState::Accepted || st == QuestState::TaskAwaiting;
                if (!q || !q->rescue || !running || std::find(q->creatures.begin(), q->creatures.end(), task) == q->creatures.end())
                {
                    continue;
                }
                std::vector<uint32_t> people;
                if (q->reportTo) people.push_back(q->reportTo);
                if (q->giver) people.push_back(q->giver);
                World::Creature to;
                if (nearestCreature(people, hero, to))
                {
                    LOG("QuestGuide: the map's symbol is on '{}', who is with the hero (quest {}) -> on to {} '{}'", c.name, id, to.taskId, to.name);
                    g_watch = {};
                    Guide::setCreature(to.ref, to.at, std::format("{}: {}", name, to.name), to.layer);
                    return true;
                }
                LOG("QuestGuide: the map's symbol is on '{}', who is with the hero (quest {}) -> on to where he is to be brought", c.name, id);
                if (toTablePlace(people, hero, name, id, Lang::tr("Abgabe", "report")))
                {
                    return true;
                }
            }
        }
        LOG("QuestGuide: the map's symbol at ({:.0f}, {:.0f}) is task creature {} '{}', near", x, y, task, c.name);
        g_watch = {};
        Guide::setCreature(c.ref, c.at, std::format("{}: {}", name, c.name), c.layer);
        return true;
    }
    LOG("QuestGuide: the map's symbol at ({:.0f}, {:.0f}) is task creature {}, placed at ({:.0f}, {:.0f}, {:.0f})", x, y, task, p.x,
        p.y, p.z);
    Guide::setPlace(toVec(p, hero), name, p.layer);
    if (p.z == 0)
    {
        Guide::heightUnknown();
    }
    g_watch = {Guide::serial(), tasks, name};
    return true;
}

bool QuestGuide::track(uint32_t entry, uint32_t step, const std::string& title, const std::vector<bool>& done)
{
    g_watch = {};
    World::Pos hp;
    if (!GameData::ready() || !World::heroPos(hp))
    {
        return false;
    }
    const World::Vec3 hero = World::global(hp);
    const GameData::Quest* known = GameData::quest(step);
    if (!known)
    {
        known = GameData::quest(entry);
    }
    if (!known)
    {
        LOG("QuestGuide: quest {} / {} unknown", entry, step);
        return false;
    }
    // Without the goals already done (the page's goals stand in the order of the tables' items / creatures).
    GameData::Quest left = *known;
    const auto drop = [&](std::vector<uint32_t>& ids, const char* what) {
        if (ids.empty() || ids.size() != done.size())
        {
            return;
        }
        std::vector<uint32_t> keep;
        for (size_t i = 0; i < ids.size(); ++i)
        {
            if (!done[i])
            {
                keep.push_back(ids[i]);
            }
        }
        LOG("QuestGuide: {} of {} {} of step {} are done", ids.size() - keep.size(), ids.size(), what, step);
        ids = std::move(keep);
    };
    drop(left.items, "items");
    drop(left.creatures, "creatures");
    const GameData::Quest* q = &left;
    const QuestState::State state = QuestState::of(step);
    LOG("QuestGuide: entry {} step {}: state {} / {}", entry, step, static_cast<int>(QuestState::of(entry)),
        static_cast<int>(state));
    std::vector<uint32_t> people;   // whom to report to, else the giver
    if (q->reportTo) people.push_back(q->reportTo);
    if (q->giver) people.push_back(q->giver);
    World::Creature c;
    // A step that is over (the entry reads "gelöst"): its places hold nothing any more - the start quest "Zurück!"
    // led to where its last step had been. What comes after it instead: a quest under way that names this one as
    // its precondition is followed; one that is offered now is a new task to fetch from its giver.
    if (state == QuestState::Won || state == QuestState::Lost)
    {
        static int depth = 0;
        std::vector<uint32_t> after = GameData::followers(step);
        if (entry != step)
        {
            const std::vector<uint32_t>& more = GameData::followers(entry);
            after.insert(after.end(), more.begin(), more.end());
        }
        // Under way first.
        for (uint32_t f : after)
        {
            const QuestState::State st = QuestState::of(f);
            const bool running = st == QuestState::TaskNotFulfilled || st == QuestState::Accepted || st == QuestState::TaskAwaiting ||
                                 st == QuestState::TaskFulfilled;
            if (running && depth < 4)
            {
                LOG("QuestGuide: step {} is over; quest {} follows it and is under way (state {})", step, f, static_cast<int>(st));
                ++depth;
                const bool ok = track(entry, f, title, {});
                --depth;
                if (ok)
                {
                    return true;
                }
            }
        }
        for (uint32_t f : after)
        {
            const QuestState::State st = QuestState::of(f);
            const GameData::Quest* next = GameData::quest(f);
            if ((st != QuestState::PrecondsFulfilled && st != QuestState::PreTaskDialog) || !next || !next->giver)
            {
                continue;
            }
            LOG("QuestGuide: step {} is over; quest {} follows it and is offered by task creature {}", step, f, next->giver);
            const std::vector<uint32_t> giver{next->giver};
            if (nearestCreature(giver, hero, c))
            {
                Guide::setCreature(c.ref, c.at, std::format("{}: {}, {}", title, Lang::tr("nächster Auftrag", "next task"), c.name), c.layer);
                return true;
            }
            if (toTablePlace(giver, hero, title, f, Lang::tr("nächster Auftrag, dort mit dem Auftraggeber reden", "next task, talk to its giver there")))
            {
                return true;
            }
        }
        LOG("QuestGuide: step {} is over and nothing that follows it is offered or under way ({} followers)", step, after.size());
        Speech::say(std::format("{}: {}", title, Lang::tr("gelöst, die Mod kennt kein weiteres Ziel dazu", "solved, the mod knows no further target for it")),
            true, "guide");
        return true;
    }
    // 0. Done and to be reported: the one to report to (or the giver) first.
    if (state == QuestState::TaskFulfilled)
    {
        if (nearestCreature(people, hero, c))
        {
            LOG("QuestGuide: {} fulfilled -> report to {} '{}'", step, c.taskId, c.name);
            Guide::setCreature(c.ref, c.at, std::format("{}: {}", title, c.name), c.layer);
            return true;
        }
        if (toTablePlace(people, hero, title, step, Lang::tr("Abgabe", "report")))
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
            if (toTablePlace(people, hero, title, step, Lang::tr("Abgabe", "report")))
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
    if (known->items.empty() || !q->items.empty())   // (all items found: not on to a place of the step, but to report)
    {
        places.insert(places.end(), q->areas.begin(), q->areas.end());
    }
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
        Guide::setPlace(toVec(*best, hero), std::format("{}: {}", title, Lang::tr("Questziel", "quest target")), best->layer);
        if (best->z == 0)
        {
            Guide::heightUnknown();
        }
        return true;
    }
    // 4. Under way: the quest's creatures where the tables put them (not near enough to exist yet: a missing son, a
    // beast to kill); before the giver, who has nothing more to say.
    const bool offered = state == QuestState::PrecondsAwaiting || state == QuestState::PrecondsFulfilled;
    if (!offered && toTablePlace(q->creatures, hero, title, step, Lang::tr("Questziel", "quest target")))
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
    if (toTablePlace(people, hero, title, step, Lang::tr("Abgabe", "report")) || toTablePlace(q->creatures, hero, title, step, Lang::tr("Questziel", "quest target")))
    {
        return true;
    }
    LOG("QuestGuide: {} has no place", step);
    return false;
}
