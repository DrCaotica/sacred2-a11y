#pragma once
#include "world.h"
// Walls around the hero, heard: the obstacle outlines of the game's navigation mesh (pak\navidata.zip, the Mesh
// section's IObs / OObs: line segments in world coordinates) within about 2.5 m sound as a quiet wind
// (Sounds\Nav\Wall.wav, looped) from their direction relative to the camera, louder the nearer, an octave lower behind.
// V turns it on and off, as does the menu Barrierefreiheit (kept in the ini, [A11y.Volumes] Wall.On).
namespace Walls
{
    // Once per frame on the game's thread.
    void frame();
    // Walls on / off (the key V); takes effect in the next frame.
    void toggle();
    // True when an obstacle of the navigation mesh lies on the straight line from a to b (game thread).
    bool blocked(const World::Vec3& a, const World::Vec3& b, int layer);
}
