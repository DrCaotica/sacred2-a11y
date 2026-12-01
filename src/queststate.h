#pragma once
#include <cstdint>

// A quest's state as the game keeps it (what the Lua function getQuestState says): found at run time through that
// function, which asks the quest manager (cQuestMgr) and then a function taking (manager, quest id).
namespace QuestState
{
    enum State : int
    {
        Unknown = -1,
        Invalid = 0,
        PrecondsAwaiting = 1,    // not offered yet
        PrecondsFulfilled = 2,   // offered: the giver shows "?" (the map's questionmark_*; seen in the game)
        TaskNotFulfilled = 3,
        PreTaskDialog = 4,
        Accepted = 5,
        Declined = 6,
        TaskAwaiting = 7,        // under way
        TaskFulfilled = 8,       // done, to be reported: "!" at the one to report to (the map's exclamationmark_*)
        Won = 9,
        Lost = 10,
        Remove = 11,
    };

    // Finds the game's functions once (after the game started); false when they are not there.
    bool init();
    State of(uint32_t questId);
}
