#pragma once
// The combat arts window (K): the arts of each aspect with their level, whether they are learned, their tooltip
// (description, damage, regeneration), and their modifications.
//
// Left / Right: aspect. Down / Up: next / previous combat art. Tab / Shift+Tab: through the chosen art's
// modifications (and back to the art). Home / End: first / last art. The mod moves the mouse pointer onto the art or
// modification, so the game shows its tooltip and J / Enter (left click) and N (right click) act there. F6: again.
namespace CombatArts
{
    void frame();
    bool active();
    bool sayCurrent();
}
