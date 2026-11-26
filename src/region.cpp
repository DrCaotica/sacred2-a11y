#include "region.h"
#include "gamedata.h"
#include "hud.h"
#include "lang.h"
#include "log.h"
#include "speech.h"
#include "util.h"
#include "world.h"

#include <windows.h>

#include <format>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    struct Area
    {
        std::string id;      // POI_REGION_HIGHELF
        std::string name;    // Tyr Lysia
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
    };

    std::vector<Area> g_areas;
    bool g_loaded = false;
    std::string g_said;          // the region last said
    std::string g_candidate;     // the region the hero is in now, said once it stayed a moment
    ULONGLONG g_since = 0;
    bool g_inWorld = false;

    constexpr ULONGLONG kStable = 1500;

    uint32_t hash(const std::string& s)
    {
        uint32_t h = 0;
        for (unsigned char c : s)
        {
            h = h * 113u + c;
        }
        return h;
    }

    void load()
    {
        g_loaded = true;
        std::ifstream f(Util::gameDir() + L"\\scripts\\client\\poidata.txt", std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        const std::string src = ss.str();
        static const std::regex re(
            R"re(addRegionData\s*\(\s*\{\s*area\s*=\s*"([A-Z0-9_]+)"\s*,\s*startx\s*=\s*(\d+)\s*,\s*starty\s*=\s*(\d+)\s*,\s*endx\s*=\s*(\d+)\s*,\s*endy\s*=\s*(\d+))re");
        for (auto it = std::sregex_iterator(src.begin(), src.end(), re); it != std::sregex_iterator(); ++it)
        {
            Area a;
            a.id = (*it)[1].str();
            a.x0 = std::stoi((*it)[2].str());
            a.y0 = std::stoi((*it)[3].str());
            a.x1 = std::stoi((*it)[4].str());
            a.y1 = std::stoi((*it)[5].str());
            a.name = GameData::text(hash(a.id));
            if (a.name.empty())
            {
                LOG("Region: no text for {}", a.id);
                continue;
            }
            g_areas.push_back(a);
        }
        LOG("Region: {} region rectangles", g_areas.size());
    }

    const Area* areaAt(int sx, int sy)
    {
        for (const Area& a : g_areas)
        {
            if (sx >= a.x0 && sx <= a.x1 && sy >= a.y0 && sy <= a.y1)
            {
                return &a;
            }
        }
        return nullptr;
    }
}

void Region::frame()
{
    if (!g_loaded)
    {
        if (!GameData::ready())
        {
            return;
        }
        load();
    }
    World::Pos p;
    const bool inWorld = World::hero() != nullptr && World::heroPos(p);
    if (!inWorld)
    {
        if (g_inWorld)
        {
            g_said.clear();   // after loading again, say it again
            g_candidate.clear();
        }
        g_inWorld = false;
        return;
    }
    g_inWorld = true;
    const Area* a = areaAt(p.sx, p.sy);
    const std::string now = a ? a->name : std::string();
    const ULONGLONG t = GetTickCount64();
    if (now != g_candidate)
    {
        g_candidate = now;
        g_since = t;
        return;
    }
    if (now.empty() || now == g_said || t - g_since < kStable || Hud::quiet())
    {
        return;
    }
    g_said = now;
    LOG("Region: {} (sector {},{})", now, p.sx, p.sy);
    Speech::say(std::format("{}: {}", Lang::tr("Region", "Region"), now), false, "region");
}
