#pragma once
#include <string>
// The potions (the HUD's six potion slots, hud_taskBarCenter #slot-l-0 .. #slot-l-5): taking one is said with what
// is left ("Trank des Mentors genommen. Noch 2"), from the slot's count falling while no window is open. The potions
// that work for a time (mentor, undead banishing) get a clock: their end is said, and B says the time left.
// A healing potion also says the companions' life (the game heals quest companions with the hero).
namespace Potions
{
    // Once per frame on the game's thread.
    void frame();
    // "Trank des Mentors, noch 45 Sekunden. " for every potion still working; empty when none (for the key B).
    std::string status();
}
