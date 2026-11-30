#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// The obstacle outlines of the game's navigation files (pak\navidata.zip, the Mesh section's IObs / OObs chunks:
// "IObs", version 1, size, count; then count outlines {uint32 n, n points (x, height, y)} in world coordinates).
// Used by the wall sounds (Walls) and the way search (NavGraph).
namespace Obstacles
{
    // The heights of the navigation files lie this far above the ground the figures stand on (measured at six places
    // of the log, 33 to 46: a hero at height 240 stands at a waypoint of height 275). Taken off when read, so that
    // they compare with the positions of the game.
    constexpr double kAboveGround = 35.0;

    struct Seg
    {
        double ax, ay, az, bx, by, bz;
    };

    // Appends the segments of one navi file.
    void read(const uint8_t* data, size_t size, std::vector<Seg>& out);

    // True when the straight line from a to b on the ground crosses one of the segments lying about at height z.
    bool crosses(const std::vector<Seg>& segs, double ax, double ay, double bx, double by, double z);
}
