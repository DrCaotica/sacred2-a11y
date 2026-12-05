#include "indoors.h"
#include "gamedata.h"
#include "hud.h"
#include "lang.h"
#include "log.h"
#include "speech.h"

#include <windows.h>

#include <cmath>
#include <format>
#include <string>

namespace
{
    constexpr ULONGLONG kStable = 1000;   // a change counts once it lasted this long (no flutter in the doorway)
    constexpr double kMargin = 10;        // units the box is shrunk by (its walls are part of it)

    bool g_inside = false;        // said state
    bool g_candidate = false;
    std::string g_kind;           // what the hero is in now ("Haus")
    std::string g_saidKind;
    ULONGLONG g_since = 0;
    bool g_known = false;         // a first state was taken (not said: the game names the place after loading)
    int g_tick = 0;

    std::string kindOf(const GameData::Type& t)
    {
        if (t.subfamily.find("HOUSE") != std::string::npos)
        {
            return Lang::tr("Haus", "House");
        }
        if (t.subfamily.find("CHURCH") != std::string::npos)
        {
            return Lang::tr("Kirche", "Church");
        }
        return Lang::tr("Gebäude", "Building");
    }

    // The building the hero stands in, empty when none.
    std::string buildingAt(const World::Vec3& h, int layer)
    {
        for (const World::WorldObject& o : World::worldObjects())
        {
            if (o.cls != "cEntityMultiState" || o.layer != layer)
            {
                continue;
            }
            if (Indoors::insideBuilding(h, o))
            {
                const GameData::Type* t = GameData::type(o.type);
                return t ? kindOf(*t) : std::string(Lang::tr("Gebäude", "Building"));
            }
        }
        return {};
    }
}

bool Indoors::insideBuilding(const World::Vec3& p, const World::WorldObject& o)
{
    const GameData::Type* t = GameData::type(o.type);
    if (!t || !t->hasBox || t->flags.find("FLAG_ISENTERABLE") == std::string::npos)
    {
        return false;
    }
    const double dx = p.x - o.at.x;
    const double dy = p.y - o.at.y;
    const double dz = p.z - o.at.z;
    if (std::abs(dx) > 2000 || std::abs(dy) > 2000)
    {
        return false;
    }
    const double lx = dx * o.rot[0] + dy * o.rot[2];
    const double ly = dx * o.rot[1] + dy * o.rot[3];
    return lx > t->box[0] + kMargin && lx < t->box[3] - kMargin && ly > t->box[1] + kMargin && ly < t->box[4] - kMargin &&
           dz > t->box[2] - 60 && dz < t->box[5];
}

uint32_t Indoors::buildingOf(const World::Vec3& p, int layer)
{
    for (const World::WorldObject& o : World::worldObjects())
    {
        if (o.cls == "cEntityMultiState" && o.layer == layer && insideBuilding(p, o))
        {
            return o.ref + 1;
        }
    }
    return 0;
}

bool Indoors::inside()
{
    return g_inside;
}

void Indoors::frame()
{
    if (!GameData::ready())
    {
        return;
    }
    World::Pos p;
    if (!World::hero() || !World::heroPos(p))
    {
        g_known = false;
        return;
    }
    if (++g_tick % 10 != 0)
    {
        return;   // six times a second is plenty
    }
    const std::string kind = buildingAt(World::global(p), p.sz);
    const bool in = !kind.empty();
    const ULONGLONG now = GetTickCount64();
    if (!g_known)
    {
        g_known = true;
        g_inside = g_candidate = in;
        g_kind = g_saidKind = kind;
        g_since = now;
        return;
    }
    if (in != g_candidate)
    {
        g_candidate = in;
        g_kind = kind;
        g_since = now;
        return;
    }
    if (in == g_inside || now - g_since < kStable || Hud::quiet())
    {
        return;
    }
    g_inside = in;
    if (in)
    {
        g_saidKind = g_kind;
    }
    const std::string what = g_saidKind.empty() ? std::string(Lang::tr("Gebäude", "Building")) : g_saidKind;
    LOG("Indoors: {} {}", in ? "entered" : "left", what);
    Speech::say(Lang::format(in ? Lang::tr("{} betreten", "{} entered") : Lang::tr("{} verlassen", "{} left"), what), false, "indoors");
}
