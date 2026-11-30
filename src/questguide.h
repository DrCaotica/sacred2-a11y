#pragma once
#include <cstdint>
#include <string>
#include <vector>

// A quest of the log book as the guide's target (Enter on the quest): what quest.txt says the quest step points at,
// in this order: done and to be reported: the one to report to; a living task creature of it (to kill, rescue, take
// a drop from; the nearest, followed while it moves - but a rescued one already at the hero's side: back to the
// giver); a task item; a place to reach; the quest's creatures where the tables put them (not near yet); then the one
// to report to or the quest giver (alive if near, else where the tables place him).
namespace QuestGuide
{
    // `entry` and `step`: the numbers of the log book's OnQuestClick(entry, step). False when nothing was found.
    // `done`: the goals of the quest's page in their order, true for those marked as done ("Ziel: Michels Rune,
    // erledigt"); empty when not known. When there are as many goals as the step has items (or creatures), the done
    // ones are left out: of four things to find the guide leads to one still missing, not to the nearest of all.
    bool track(uint32_t entry, uint32_t step, const std::string& title, const std::vector<bool>& done = {});
    // A quest symbol of the map at (x, y): the map has no heights, but the symbol stands on a figure of the tables,
    // which has one (the village elder of Schlehenfurt on the upper floor of his house). Leads to that figure - itself
    // when it is near - and returns true; false when the tables place nobody there.
    bool figureAt(double x, double y, const std::string& name);
    // Once per frame on the game's thread: a target taken from the tables becomes the figure itself once it is near.
    void frame();
}
