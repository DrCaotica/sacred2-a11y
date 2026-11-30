#include "obstacles.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    // Obstacles more than this above or below the line's height are another floor (a bridge, a cellar).
    constexpr double kHeight = 150.0;

    template <class T>
    T rd(const uint8_t* p)
    {
        T v;
        std::memcpy(&v, p, sizeof v);
        return v;
    }

    double cross(double ax, double ay, double bx, double by)
    {
        return ax * by - ay * bx;
    }
}

void Obstacles::read(const uint8_t* data, size_t size, std::vector<Seg>& out)
{
    for (size_t i = 0; i + 16 <= size; ++i)
    {
        const bool tag = (std::memcmp(data + i, "IObs", 4) == 0 || std::memcmp(data + i, "OObs", 4) == 0) &&
                         rd<uint32_t>(data + i + 4) == 1;
        if (!tag)
        {
            continue;
        }
        const uint32_t bytes = rd<uint32_t>(data + i + 8);
        const uint32_t count = rd<uint32_t>(data + i + 12);
        const uint8_t* p = data + i + 16;
        const uint8_t* end = data + std::min(size, i + 12 + static_cast<size_t>(bytes));
        for (uint32_t k = 0; k < count && p + 4 <= end; ++k)
        {
            const uint32_t n = rd<uint32_t>(p);
            p += 4;
            if (n > 4096 || p + 12ull * n > end)
            {
                break;
            }
            for (uint32_t j = 0; j + 1 < n; ++j)
            {
                const uint8_t* a = p + 12 * j;
                const uint8_t* b = a + 12;
                out.push_back({rd<float>(a), rd<float>(a + 8), rd<float>(a + 4) - kAboveGround, rd<float>(b), rd<float>(b + 8),
                    rd<float>(b + 4) - kAboveGround});
            }
            p += 12ull * n;
        }
        i = static_cast<size_t>(end - data) - 1;
    }
}

bool Obstacles::crosses(const std::vector<Seg>& segs, double ax, double ay, double bx, double by, double z)
{
    const double minX = std::min(ax, bx), maxX = std::max(ax, bx);
    const double minY = std::min(ay, by), maxY = std::max(ay, by);
    const double dx = bx - ax, dy = by - ay;
    for (const Seg& s : segs)
    {
        if (std::max(s.ax, s.bx) < minX || std::min(s.ax, s.bx) > maxX || std::max(s.ay, s.by) < minY ||
            std::min(s.ay, s.by) > maxY || std::abs((s.az + s.bz) / 2 - z) > kHeight)
        {
            continue;
        }
        const double ex = s.bx - s.ax, ey = s.by - s.ay;
        const double den = cross(dx, dy, ex, ey);
        if (std::abs(den) < 1e-9)
        {
            continue;   // parallel
        }
        const double qx = s.ax - ax, qy = s.ay - ay;
        const double t = cross(qx, qy, ex, ey) / den;   // along a-b
        const double u = cross(qx, qy, dx, dy) / den;   // along the segment
        // Touching an end of the line does not count (the hero may stand right at a wall).
        if (t > 0.02 && t < 0.98 && u >= 0 && u <= 1)
        {
            return true;
        }
    }
    return false;
}
