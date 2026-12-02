#pragma once

// The exploration guide: in a cave, with no target of the player's set, it leads once through all of it - from stop
// to stop of the game's own waypoints (NavGraph::Cave), the nearest not yet seen first, what lies far from the way out
// before what lies near it. A boss, when there is one, is left for the end and led to last; without one the round
// ends at the way out (the other one, when the cave has two), or at the place the hero came in.
// What has been seen is kept per cave until the game is closed.
// Shift+G (the keyboard) or R3 + D-pad left (the gamepad) turns it on and off; Backspace / R3 + Triangle pauses the
// round, Shift+End / R3 + Circle says how it stands. A target the player sets comes first: the round goes on when
// it is cleared.
namespace Explore
{
    // Once per frame on the game's thread, before Guide::frame.
    void frame();
    // On / off at the next frame (the gamepad).
    void toggle();
    // Pauses the round (Backspace with no target of the player's). False when there is none to pause.
    bool pause();
    // Says how the round stands. False when the guide is off or the hero is not in a cave it knows.
    bool sayProgress();
}
