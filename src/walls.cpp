#include "walls.h"
#include "config.h"
#include "cues.h"
#include "hud.h"
#include "indoors.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "modmenu.h"
#include "obstacles.h"
#include "speech.h"
#include "util.h"
#include "world.h"

#include <miniz.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <tuple>
#include <vector>

namespace
{
    // How far a wall is heard (world units, about 40 to the metre) and how far above or below it may lie.
    constexpr double kRange = 100.0;
    constexpr double kRangeIndoors = 40.0;   // about 1 m
    constexpr double kHeight = 150.0;

    using Seg = Obstacles::Seg;

    mz_zip_archive g_zip{};
    bool g_zipOpen = false;
    bool g_zipFailed = false;
    // Per sector and layer: its segments (empty when the sector has none or no file).
    std::map<std::tuple<int, int, int>, std::vector<Seg>> g_sectors;

    template <class T>
    T rd(const uint8_t* p)
    {
        T v;
        std::memcpy(&v, p, sizeof v);
        return v;
    }

    bool openZip()
    {
        if (g_zipOpen || g_zipFailed)
        {
            return g_zipOpen;
        }
        const std::string path = Util::utf8(Util::gameDir() + L"\\pak\\navidata.zip");
        g_zipOpen = mz_zip_reader_init_file(&g_zip, path.c_str(), 0);
        g_zipFailed = !g_zipOpen;
        LOG("Walls: {} {}", path, g_zipOpen ? "opened" : "NOT readable");
        return g_zipOpen;
    }

    const std::vector<Seg>& sector(int sx, int sy, int layer)
    {
        const auto key = std::make_tuple(sx, sy, layer);
        if (const auto it = g_sectors.find(key); it != g_sectors.end())
        {
            return it->second;
        }
        std::vector<Seg>& segs = g_sectors[key];
        if (sx < 0 || sy < 0 || !openZip())
        {
            return segs;
        }
        const std::string name = std::format("{:03}_{:03}_{}_navi.obj", sx, sy, layer == 0 ? std::string("B0") : std::format("D{}", std::abs(layer)));
        size_t size = 0;
        auto* data = static_cast<uint8_t*>(mz_zip_reader_extract_file_to_heap(&g_zip, name.c_str(), &size, 0));
        if (data)
        {
            Obstacles::read(data, size, segs);
            mz_free(data);
        }
        LOG("Walls: {} -> {} segments", name, segs.size());
        return segs;
    }

    // Where a ray from (px, py) along (dx, dy) meets the segment: the distance along the ray, or -1.
    double hit(double px, double py, double dx, double dy, const Seg& s)
    {
        const double ex = s.bx - s.ax;
        const double ey = s.by - s.ay;
        const double den = dx * ey - dy * ex;
        if (std::abs(den) < 1e-9)
        {
            return -1;
        }
        const double qx = s.ax - px;
        const double qy = s.ay - py;
        const double t = (qx * ey - qy * ex) / den;   // along the ray
        const double u = (qx * dy - qy * dx) / den;   // along the segment
        return t >= 0 && u >= 0 && u <= 1 ? t : -1;
    }

    void silence()
    {
        Cues::Loop none[Cues::kLoopSlots];
        Cues::setLoops(none);
    }
}

namespace
{
    bool g_toggle = false;   // asked for from outside (the gamepad)
}

void Walls::toggle()
{
    g_toggle = World::hero() != nullptr;
}

void Walls::frame()
{
    static ULONGLONG last = 0;
    static bool sounding = false;
    if ((Keys::pressed('V') && Keys::gameHasFocus() && !Keys::ctrl() && !Keys::alt() && !Keys::shift() && !Menu::active() &&
        World::hero()) || g_toggle)
    {
        g_toggle = false;
        // The same switch as the menu's (Barrierefreiheit), kept in the ini.
        const bool on = !Cues::enabled(Cues::Cue::Wall);
        ModMenu::setEnabled(Cues::Cue::Wall, on);
        Speech::say(on ? Lang::tr("Wände an", "Walls on") : Lang::tr("Wände aus", "Walls off"), true, "walls");
    }
    const ULONGLONG now = GetTickCount64();
    if (now - last < 100)
    {
        return;
    }
    last = now;
    World::Pos hp;
    double c = 0, s = 0;
    if (Cues::effective(Cues::Cue::Wall) <= 0.0f || Menu::active() || Hud::quiet() || !World::hero() || !World::heroPos(hp) || !World::camera(c, s))
    {
        if (sounding)
        {
            silence();
            sounding = false;
        }
        return;
    }
    const World::Vec3 h = World::global(hp);
    const int sx = static_cast<int>(std::floor(h.x / World::kSector));
    const int sy = static_cast<int>(std::floor(h.y / World::kSector));
    // The camera's forward and right on the ground (docs/Welt.md): forward (-sin, cos), right (cos, sin).
    const double fx = -s, fy = c, rx = c, ry = s;
    // In a house walls and furniture are close everywhere: there only what is about to be bumped into (Indoors).
    const double range = Indoors::inside() ? kRangeIndoors : kRange;
    double nearest[Cues::kLoopSlots];
    for (double& d : nearest)
    {
        d = range;
    }
    for (int ox = -1; ox <= 1; ++ox)
    {
        for (int oy = -1; oy <= 1; ++oy)
        {
            // Only the sectors the range reaches into.
            const double cx = std::clamp(h.x, (sx + ox) * World::kSector, (sx + ox + 1) * World::kSector);
            const double cy = std::clamp(h.y, (sy + oy) * World::kSector, (sy + oy + 1) * World::kSector);
            if (std::hypot(cx - h.x, cy - h.y) > range)
            {
                continue;
            }
            for (const Seg& seg : sector(sx + ox, sy + oy, hp.sz))
            {
                if (std::abs((seg.az + seg.bz) / 2 - h.z) > kHeight)
                {
                    continue;
                }
                // Far segments are skipped before the rays.
                const double mx = std::min(seg.ax, seg.bx) - range, Mx = std::max(seg.ax, seg.bx) + range;
                const double my = std::min(seg.ay, seg.by) - range, My = std::max(seg.ay, seg.by) + range;
                if (h.x < mx || h.x > Mx || h.y < my || h.y > My)
                {
                    continue;
                }
                for (int k = 0; k < Cues::kLoopSlots; ++k)
                {
                    const double a = k * 6.283185307179586 / Cues::kLoopSlots;   // 0 ahead, clockwise
                    const double dx = fx * std::cos(a) + rx * std::sin(a);
                    const double dy = fy * std::cos(a) + ry * std::sin(a);
                    const double t = hit(h.x, h.y, dx, dy, seg);
                    if (t >= 0 && t < nearest[k])
                    {
                        nearest[k] = t;
                    }
                }
            }
        }
    }
    Cues::Loop loops[Cues::kLoopSlots];
    bool any = false;
    for (int k = 0; k < Cues::kLoopSlots; ++k)
    {
        const double a = k * 6.283185307179586 / Cues::kLoopSlots;
        const float closeness = static_cast<float>(1.0 - nearest[k] / range);
        loops[k].pan = static_cast<float>(std::sin(a));
        loops[k].depth = static_cast<float>(std::cos(a));
        loops[k].ratio = std::cos(a) < -0.3 ? 0.5f : 1.0f;
        loops[k].volume = closeness > 0 ? closeness : 0.0f;   // the walls' volume: Cues (the menu's)
        any |= closeness > 0;
    }
    Cues::setLoops(loops);
    sounding = any;
    if (Config::settings.logLevel >= 2)
    {
        // Which of the eight directions (0 ahead, clockwise) sound, in tenths of full: for tests.
        static std::string said;
        std::string dirs;
        for (const Cues::Loop& l : loops)
        {
            dirs += static_cast<char>('0' + std::clamp(static_cast<int>(l.volume * 9.99f), 0, 9));
        }
        if (dirs != said)
        {
            said = dirs;
            LOG("Walls: {} at ({:.0f}, {:.0f}, {:.0f}) layer {}", dirs, h.x, h.y, h.z, hp.sz);
        }
    }
}

bool Walls::blocked(const World::Vec3& a, const World::Vec3& b, int layer)
{
    // The sectors the line passes over (a line of a few metres touches one or two).
    const int x0 = static_cast<int>(std::floor(std::min(a.x, b.x) / World::kSector));
    const int x1 = static_cast<int>(std::floor(std::max(a.x, b.x) / World::kSector));
    const int y0 = static_cast<int>(std::floor(std::min(a.y, b.y) / World::kSector));
    const int y1 = static_cast<int>(std::floor(std::max(a.y, b.y) / World::kSector));
    if (x1 - x0 > 2 || y1 - y0 > 2)
    {
        return false;   // far apart: not a line of sight to check here
    }
    for (int sx = x0; sx <= x1; ++sx)
    {
        for (int sy = y0; sy <= y1; ++sy)
        {
            if (Obstacles::crosses(sector(sx, sy, layer), a.x, a.y, b.x, b.y, (a.z + b.z) / 2))
            {
                return true;
            }
        }
    }
    return false;
}
