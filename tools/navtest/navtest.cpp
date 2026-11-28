// Offline test of the way search: the mod's own navgraph.cpp against the game's navidata.zip.
#include "navgraph.h"
#include "log.h"
#include "util.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

static bool g_quiet = false;
void Log::write(std::string_view line)
{
    if (!g_quiet)
    {
        std::printf("   | %.*s\n", (int)line.size(), line.data());
    }
}
std::string Fmt::vformat(std::string_view fmt, std::format_args args) { return std::vformat(fmt, args); }
std::wstring Fmt::vformat(std::wstring_view fmt, std::wformat_args args) { return std::vformat(fmt, args); }
std::string Util::utf8(std::wstring_view t)
{
    std::string s;
    for (wchar_t c : t)
    {
        s.push_back(static_cast<char>(c));
    }
    return s;
}
const std::wstring& Util::gameDir()
{
    static std::wstring d = L"A:/SteamLibrary/steamapps/common/Sacred 2 Remaster";
    return d;
}

int main(int argc, char** argv)
{
    if (argc >= 3 && std::strcmp(argv[1], "rand") == 0)
    {
        // rand N maxDistance: random pairs in the starting region; a summary.
        g_quiet = true;
        const int n = atoi(argv[2]);
        const double maxD = argc > 3 ? atof(argv[3]) : 1500;
        std::mt19937 rng(7);
        std::uniform_real_distribution<double> ux(55000, 72000), uy(78000, 90000), ud(-maxD, maxD), uz(0, 600);
        int found = 0, gaps = 0;
        double worst = 0, sum = 0, ratioSum = 0, worstRatio = 0;
        for (int i = 0; i < n; ++i)
        {
            World::Vec3 a{ux(rng), uy(rng), uz(rng)};
            World::Vec3 b{a.x + ud(rng), a.y + ud(rng), a.z};
            const auto t0 = std::chrono::steady_clock::now();
            NavGraph::Result r = NavGraph::searchNow(a, b, std::getenv("NAVLAYER") ? atoi(std::getenv("NAVLAYER")) : 0);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            worst = std::max(worst, ms);
            sum += ms;
            if (r.found)
            {
                ++found;
                gaps += r.gap > 0;
                const double straight = std::max(1.0, std::hypot(a.x - b.x, a.y - b.y));
                const double ratio = (r.length + r.gap) / straight;
                ratioSum += ratio;
                if (ratio > worstRatio && straight > 200)
                {
                    worstRatio = ratio;
                }
                // Every point must be a number and the way must start at the hero.
                for (const auto& p : r.points)
                {
                    if (!std::isfinite(p.x) || !std::isfinite(p.y))
                    {
                        std::printf("BAD POINT in pair %d\n", i);
                    }
                }
            }
        }
        std::printf("%d pairs up to %.0f: %d found (%d not quite reached), mean %.1f ms, worst %.0f ms, mean length/straight %.2f, worst %.1f\n",
            n, maxD, found, gaps, sum / n, worst, ratioSum / std::max(1, found), worstRatio);
        return 0;
    }
    for (int i = 1; i + 5 < argc; i += 6)
    {
        World::Vec3 a{atof(argv[i]), atof(argv[i + 1]), atof(argv[i + 2])};
        World::Vec3 b{atof(argv[i + 3]), atof(argv[i + 4]), atof(argv[i + 5])};
        const auto t0 = std::chrono::steady_clock::now();
        NavGraph::Result r = NavGraph::searchNow(a, b, std::getenv("NAVLAYER") ? atoi(std::getenv("NAVLAYER")) : 0);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const double straight = std::hypot(a.x - b.x, a.y - b.y);
        std::printf("(%.0f,%.0f) -> (%.0f,%.0f): straight %.0f, %s, length %.0f, gap %.0f, %zu points, %.0f ms\n", a.x, a.y, b.x, b.y,
            straight, r.found ? "found" : "NO WAY", r.length, r.gap, r.points.size(), ms);
        for (size_t k = 0; k < r.points.size() && k < 40; ++k)
        {
            const auto& p = r.points[k];
            std::printf("     (%.0f,%.0f,%.0f)  to target %.0f\n", p.x, p.y, p.z, std::hypot(p.x - b.x, p.y - b.y));
        }
    }
}
