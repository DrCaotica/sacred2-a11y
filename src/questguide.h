#pragma once
#include <cstdint>
#include <string>

// A quest of the log book as the guide's target (Enter on the quest): what quest.txt says the quest step points at,
// in this order: a living task creature of it (to kill, rescue, take a drop from; the nearest, followed while it
// moves), a task item, a place to reach, then the one to report to or the quest giver (alive if near, else where the
// tables place him).
namespace QuestGuide
{
    // `entry` and `step`: the numbers of the log book's OnQuestClick(entry, step). False when nothing was found.
    bool track(uint32_t entry, uint32_t step, const std::string& title);
}
