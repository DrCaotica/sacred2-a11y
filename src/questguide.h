#pragma once
#include <cstdint>
#include <string>

// A quest of the log book as the guide's target (Enter on the quest): what quest.txt says the quest step points at,
// in this order: done and to be reported: the one to report to; a living task creature of it (to kill, rescue, take
// a drop from; the nearest, followed while it moves - but a rescued one already at the hero's side: back to the
// giver); a task item; a place to reach; the quest's creatures where the tables put them (not near yet); then the one
// to report to or the quest giver (alive if near, else where the tables place him).
namespace QuestGuide
{
    // `entry` and `step`: the numbers of the log book's OnQuestClick(entry, step). False when nothing was found.
    bool track(uint32_t entry, uint32_t step, const std::string& title);
    // Once per frame on the game's thread: a target taken from the tables becomes the figure itself once it is near.
    void frame();
}
