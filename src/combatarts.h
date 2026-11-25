#pragma once
#include <string>
// The combat arts window (K): the arts of each aspect with their level, whether they are learned, their tooltip
// (description, damage, regeneration), and their modifications.
//
// Left / Right: aspect, and after the three aspects the combos (combo 1-4; an open combo's slots) and the quick
// slots (combat art slots on keys 1-5, buff slots 6-8). A click (Enter, J) on an art picks it up (it hangs at the
// pointer, said as "Aufgenommen"); a click on a combo slot or quick slot puts it there.
// Arts page: Left / Right: aspect. Down / Up: next / previous combat art. Tab / Shift+Tab: through the chosen art's
// modifications (and back to the art). Home / End: first / last art. The mod moves the mouse pointer onto the art or
// modification, so the game shows its tooltip and J / Enter (left click) and N (right click) act there. F6: again.
namespace CombatArts
{
    void frame();
    bool active();
    bool sayCurrent();
    // An art's name by its icon sprite ("se_co_schlaghagel" -> "Schlaghagel"): as the window showed it, else made
    // from the sprite.
    std::string nameOfSprite(const std::string& sprite);
}
