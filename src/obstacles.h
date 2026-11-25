#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// The obstacle outlines of the game's navigation files (pak\navidata.zip, the Mesh section's IObs / OObs chunks:
// "IObs", version 1, size, count; then count outlines {uint32 n, n points (x, height, y)} in world coordinates).
// Used by the wall sounds (Walls) and the way search (NavGraph).
namespace Obstacles
{
    struct Seg
    {
        double ax, ay, az, bx, by, bz;
    };

    // Appends the segments of one navi file.
    void read(const uint8_t* data, size_t size, std::vector<Seg>& out);

    // True when the straight line from a to b on the ground crosses one of the segments lying about at height z.
    bool crosses(const std::vector<Seg>& segs, double ax, double ay, double bx, double by, double z);
}
