#include "world.h"
#include "gamedata.h"
#include "gamecode.h"
#include "log.h"
#include "rml.h"
#include "util.h"

#include <cstring>
#include <windows.h>
#include <cmath>
#include <algorithm>
#include <atomic>
#include <format>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>

namespace
{
    using MgrFn = void*(__fastcall*)();
    using HeroFn = void*(__fastcall*)(void*);
    using PosFn = const World::Pos*(__fastcall*)(const void*);
    using ObjFn = void*(__fastcall*)(void*, uint32_t);

    MgrFn g_mgr = nullptr;
    HeroFn g_hero = nullptr;
    PosFn g_pos = nullptr;
    ObjFn g_obj = nullptr;
    uint32_t g_heroRefOffset = 0x1E0;   // cObjectMgr: the hero's ref
    uint32_t g_vectorOffset = 0x38;     // cObjectMgr: std::vector<entity*> indexed by ref
    uint32_t g_refOffset = 0xA0;        // entity: its ref
    bool g_ready = false;
    bool g_tried = false;

    // The game's state for this client (mouse position +0x260, input device +0x198: 1 the gamepad, 3 the mouse).
    // +0x2CC: what the mouse pointer is on, the hero left out - a ref and its kind (low byte 2: a creature, 1: a
    // thing of the world list); the interaction hint is about it while the mouse is the input device.
    using StateFn = const uint8_t*(__fastcall*)();
    StateFn g_state = nullptr;
    constexpr uint32_t kStateDevice = 0x198;
    constexpr uint32_t kStateHover = 0x2CC;

    // "sub rsp, 28h; call state; cmp dword ptr [rax+198h], 1; sete al": is the gamepad the input device?
    uintptr_t findStateGetter()
    {
        static const uint8_t head[] = {0x48, 0x83, 0xEC, 0x28, 0xE8};
        static const uint8_t tail[] = {0x83, 0xB8, 0x98, 0x01, 0x00, 0x00, 0x01, 0x0F, 0x94, 0xC0};
        const GameCode::Section text = GameCode::section(".text");
        const auto* p = reinterpret_cast<const uint8_t*>(text.start);
        uintptr_t found = 0;
        for (size_t i = 0; text.size > 32 && i + 32 < text.size; ++i)
        {
            if (std::memcmp(p + i, head, sizeof(head)) != 0 || std::memcmp(p + i + 9, tail, sizeof(tail)) != 0)
            {
                continue;
            }
            const uintptr_t getter = GameCode::nthCall(text.start + i, 0);
            if (found && getter != found)
            {
                return 0;   // not what it was taken for
            }
            found = getter;
        }
        return found;
    }

    const uint8_t* callState()
    {
        __try
        {
            return g_state ? g_state() : nullptr;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }

    void* callMgr()
    {
        __try
        {
            return g_mgr();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }

    void* callHero(void* mgr)
    {
        __try
        {
            return g_hero(mgr);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }

    bool callPos(const void* e, World::Pos& out)
    {
        __try
        {
            const World::Pos* p = g_pos(e);
            if (!p)
            {
                return false;
            }
            out = *p;
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    // The entity's own place (+0x18), without following what it rides or is carried by.
    bool readOwnPos(const void* e, World::Pos& out)
    {
        __try
        {
            out = *reinterpret_cast<const World::Pos*>(static_cast<const char*>(e) + 0x18);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool readVectorAt(void* mgr, uint32_t offset, const void* const*& begin, const void* const*& end)
    {
        __try
        {
            begin = *reinterpret_cast<const void* const**>(static_cast<char*>(mgr) + offset);
            end = *reinterpret_cast<const void* const**>(static_cast<char*>(mgr) + offset + 8);
            return begin && end >= begin && end - begin < 1'000'000;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool readVector(void* mgr, const void* const*& begin, const void* const*& end)
    {
        return readVectorAt(mgr, g_vectorOffset, begin, end);
    }

    const void* readSlot(const void* const* slot)
    {
        __try
        {
            return *slot;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }

    float readF32(const void* p, uint32_t offset)
    {
        __try
        {
            return *reinterpret_cast<const float*>(static_cast<const char*>(p) + offset);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return 0;
        }
    }

    uint32_t readU32(const void* p, uint32_t offset)
    {
        __try
        {
            return *reinterpret_cast<const uint32_t*>(static_cast<const char*>(p) + offset);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return 0;
        }
    }

    // `mov reg, [reg + disp32]` (8B 80..BF) or `add rax, imm8` (48 83 C0 ib) at the start of small getters.
    uint32_t findDisp32(uintptr_t code, size_t maxBytes, uint32_t fallback)
    {
        const auto* p = reinterpret_cast<const uint8_t*>(code);
        for (size_t i = 0; i + 6 < maxBytes; ++i)
        {
            if (p[i] == 0x8B && (p[i + 1] & 0xC0) == 0x80 && (p[i + 1] & 7) != 4)
            {
                return *reinterpret_cast<const uint32_t*>(p + i + 2);
            }
        }
        return fallback;
    }

    uint32_t findAddImm8(uintptr_t code, size_t maxBytes, uint32_t fallback)
    {
        const auto* p = reinterpret_cast<const uint8_t*>(code);
        for (size_t i = 0; i + 4 < maxBytes; ++i)
        {
            if (p[i] == 0x48 && p[i + 1] == 0x83 && p[i + 2] == 0xC0)
            {
                return p[i + 3];
            }
        }
        return fallback;
    }
}

bool World::init()
{
    if (g_tried)
    {
        return g_ready;
    }
    g_tried = true;
    // getHeroPosition: mgr = get(); hero = getHero(mgr); pos = getPos(hero); copy
    const uintptr_t heroPosition = GameCode::luaFunction("getHeroPosition");
    const uintptr_t heroRef = GameCode::luaFunction("getHeroRef");
    if (!heroPosition || !heroRef)
    {
        LOG("World: Lua functions getHeroPosition/getHeroRef not found");
        return false;
    }
    g_mgr = reinterpret_cast<MgrFn>(GameCode::nthCall(heroPosition, 0));
    g_hero = reinterpret_cast<HeroFn>(GameCode::nthCall(heroPosition, 1));
    g_pos = reinterpret_cast<PosFn>(GameCode::nthCall(heroPosition, 2));
    if (g_hero)
    {
        g_heroRefOffset = findDisp32(reinterpret_cast<uintptr_t>(g_hero), 32, g_heroRefOffset);
        g_obj = reinterpret_cast<ObjFn>(GameCode::nthCall(reinterpret_cast<uintptr_t>(g_hero), 0));
    }
    if (g_obj)
    {
        g_vectorOffset = findAddImm8(reinterpret_cast<uintptr_t>(g_obj), 32, g_vectorOffset);
    }
    // getHeroRef: hero = ...; push hero->ref
    g_refOffset = findDisp32(heroRef + 0x10, 48, g_refOffset);
    const uintptr_t b = GameCode::base();
    LOG("World: mgr=+{:x} hero=+{:x} pos=+{:x} obj=+{:x} heroRef@{:x} vector@{:x} ref@{:x}",
        reinterpret_cast<uintptr_t>(g_mgr) - b, reinterpret_cast<uintptr_t>(g_hero) - b, reinterpret_cast<uintptr_t>(g_pos) - b,
        reinterpret_cast<uintptr_t>(g_obj) - b, g_heroRefOffset, g_vectorOffset, g_refOffset);
    g_state = reinterpret_cast<StateFn>(findStateGetter());
    LOG("World: state getter +{:x}", g_state ? reinterpret_cast<uintptr_t>(g_state) - b : 0);
    g_ready = g_mgr && g_hero && g_pos;
    return g_ready;
}

bool World::ready()
{
    return g_ready;
}

bool World::hovered(uint32_t& ref, uint32_t& kind)
{
    const uint8_t* s = callState();
    if (!s || !GameCode::readable(s + kStateHover, 8))
    {
        return false;
    }
    std::memcpy(&ref, s + kStateHover, 4);
    std::memcpy(&kind, s + kStateHover + 4, 4);
    return ref != 0;
}

bool World::posOf(const void* entity, Pos& out)
{
    if (!g_pos || !entity)
    {
        return false;
    }
    __try
    {
        const Pos* p = g_pos(entity);
        if (!p)
        {
            return false;
        }
        out = *p;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

namespace
{
    // beginPadDevice: how many calls hold it, and the device the game really has meanwhile.
    std::atomic<int> g_padDeviceDepth{0};
    std::atomic<int> g_realDevice{0};
}

int World::inputDevice()
{
    if (g_padDeviceDepth.load() > 0)
    {
        return g_realDevice.load();
    }
    const uint8_t* s = callState();
    if (!s || !GameCode::readable(s + kStateDevice, 4))
    {
        return 0;
    }
    int device = 0;
    std::memcpy(&device, s + kStateDevice, 4);
    return device;
}

bool World::stateKnown()
{
    return g_state != nullptr;
}

bool World::beginPadDevice()
{
    auto* s = const_cast<uint8_t*>(callState());
    if (!s || !GameCode::readable(s + kStateDevice, 4))
    {
        return false;
    }
    if (g_padDeviceDepth.load() == 0)
    {
        int device = 0;
        std::memcpy(&device, s + kStateDevice, 4);
        g_realDevice = device;
    }
    ++g_padDeviceDepth;
    const int pad = 1;
    std::memcpy(s + kStateDevice, &pad, 4);
    return true;
}

void World::endPadDevice()
{
    if (g_padDeviceDepth.load() <= 0)
    {
        return;
    }
    if (--g_padDeviceDepth == 0)
    {
        auto* s = const_cast<uint8_t*>(callState());
        if (s && GameCode::readable(s + kStateDevice, 4))
        {
            const int device = g_realDevice.load();
            std::memcpy(s + kStateDevice, &device, 4);
        }
    }
}

const void* World::hero()
{
    if (!g_ready)
    {
        return nullptr;
    }
    void* mgr = callMgr();
    return mgr ? callHero(mgr) : nullptr;
}

bool World::heroPos(Pos& out)
{
    const void* h = hero();
    return h && callPos(h, out);
}

std::vector<World::Entity> World::entities()
{
    std::vector<Entity> out;
    if (!g_ready)
    {
        return out;
    }
    void* mgr = callMgr();
    const void* const* begin = nullptr;
    const void* const* end = nullptr;
    if (!mgr || !readVector(mgr, begin, end))
    {
        return out;
    }
    for (const void* const* slot = begin; slot < end; ++slot)
    {
        const void* e = readSlot(slot);
        if (!e)
        {
            continue;
        }
        Entity ent;
        ent.ptr = e;
        ent.ref = static_cast<uint32_t>(slot - begin);
        ent.cls = GameCode::className(e);
        readOwnPos(e, ent.pos);
        ent.type = readU32(e, 0xb0);
        out.push_back(std::move(ent));
    }
    return out;
}

std::vector<World::GroundItem> World::groundItems()
{
    std::vector<GroundItem> out;
    for (const Entity& e : entities())
    {
        // cEntityForge: what goes into a socket or is worn as jewellery - runes, rings, amulets (a quest's ring lay on
        // the ground unheard and unlisted until this class was added).
        const bool item = e.cls == "cItemBase" || e.cls == "cEntityWeapon" || e.cls == "cEntityArmor" || e.cls == "cEntityShield" ||
                          e.cls == "cEntityForge";
        if (!item || (e.pos.sx == 0 && e.pos.sy == 0))
        {
            continue;   // in an inventory
        }
        GroundItem g;
        g.ptr = e.ptr;
        g.ref = e.ref;
        g.at = global(e.pos);
        g.layer = e.pos.sz;
        g.type = e.type;
        g.blueprint = readU32(e.ptr, 0x164);
        out.push_back(g);
    }
    return out;
}

std::vector<World::WorldObject> World::worldObjects(bool all)
{
    std::vector<WorldObject> out;
    if (!g_ready)
    {
        return out;
    }
    void* mgr = callMgr();
    const void* const* begin = nullptr;
    const void* const* end = nullptr;
    // The world list lies right after the entity list's own fields: cObjectMgr + 0x70 (+0x38 + 0x38).
    if (!mgr || !readVectorAt(mgr, g_vectorOffset + 0x38, begin, end))
    {
        return out;
    }
    for (const void* const* slot = begin; slot < end; ++slot)
    {
        const void* e = readSlot(slot);
        if (!e)
        {
            continue;
        }
        const std::string cls = GameCode::className(e);
        if (!all && cls != "cEntityObject" && cls != "cEntityMount" && cls != "cEntityDoor" && cls != "cEntityMultiState")
        {
            continue;
        }
        Pos p;
        if (!readOwnPos(e, p) || (p.sx == 0 && p.sy == 0))
        {
            continue;
        }
        WorldObject o;
        o.ptr = e;
        o.ref = static_cast<uint32_t>(slot - begin);
        o.cls = cls;
        o.at = global(p);
        o.layer = p.sz;
        o.type = readU32(e, 0xb0);
        o.loot = readU32(e, 0xbc);
        o.closed = readU32(e, 0x138);
        o.rot[0] = readF32(e, 0x30);
        o.rot[1] = readF32(e, 0x34);
        o.rot[2] = readF32(e, 0x40);
        o.rot[3] = readF32(e, 0x44);
        out.push_back(std::move(o));
    }
    return out;
}

namespace
{
    // ---- Creature fields (cEntityCreature) ------------------------------------------------------------------
    constexpr uint32_t kCreatureId = 0x140;   // creatures.txt id
    constexpr uint32_t kFaction = 0x15C;      // the faction now (quests change it)
    constexpr uint32_t kHealth = 0x1B0;       // float
    constexpr uint32_t kTaskId = 0x1D8;       // quest.txt task creature id, 0 if none
    // From the code (messages 0xC6 and 0x193 of cEntityCreature), not seen filled in the game yet:
    constexpr uint32_t kGroup = 0x308;        // the group's id (cGroupMgr); the hero's group is the game's portrait list
    constexpr uint32_t kOwner = 0x414;        // the ref of the creature a minion serves


    // ---- Names --------------------------------------------------------------------------------------------
    // The game's text keys are a hash (h = h * 113 + byte) over a prefix and a decimal number. The prefixes' hashes
    // were found by matching global.res against creatures.txt and quest.txt (5149 of 5210 task creatures, 1599 of
    // 1886 creatures have a text).
    constexpr uint32_t kTaskNamePrefix = 2669135773u;
    constexpr uint32_t kCreatureNamePrefix = 3380293674u;

    uint32_t textKey(uint32_t prefix, uint32_t number)
    {
        uint32_t h = prefix;
        for (char c : std::to_string(number))
        {
            h = h * 113u + static_cast<uint8_t>(c);
        }
        return h;
    }

    std::unordered_map<uint32_t, std::string> g_names;

    const std::string& text(uint32_t key)
    {
        auto it = g_names.find(key);
        if (it == g_names.end())
        {
            // The UI knows part of the texts; the whole table (GameData) once it is read. Not kept while neither knows
            // it and the table is still loading.
            // ready() before text(): if the table finished in between, an empty answer must not be kept for good.
            const bool ready = GameData::ready();
            std::string t = Rmlx::translate(std::to_string(key));
            if (t.empty())
            {
                t = GameData::text(key);
            }
            if (t.empty() && !ready)
            {
                static const std::string none;
                return none;
            }
            it = g_names.emplace(key, std::move(t)).first;
        }
        return it->second;
    }

    std::string creatureName(uint32_t taskId, uint32_t creatureId)
    {
        if (taskId)
        {
            const std::string& t = text(textKey(kTaskNamePrefix, taskId));
            if (!t.empty())
            {
                return t;
            }
        }
        return text(textKey(kCreatureNamePrefix, creatureId));
    }

    // ---- Factions (scripts\server\faction.txt) -------------------------------------------------------------
    std::set<std::pair<uint32_t, uint32_t>> g_enemies;
    bool g_factionsRead = false;

    void readFactions()
    {
        g_factionsRead = true;
        std::ifstream f(Util::gameDir() + L"\\scripts\\server\\faction.txt");
        if (!f)
        {
            LOG("World: scripts\\server\\faction.txt not readable");
            return;
        }
        std::stringstream ss;
        ss << f.rdbuf();
        const std::string all = ss.str();
        // mgr.addFactionRelation { id1 = 41, id2 = 72, ... relation = "FRT_ENEMY", }
        size_t at = 0;
        while ((at = all.find("addFactionRelation", at)) != std::string::npos)
        {
            const size_t end = all.find('}', at);
            if (end == std::string::npos)
            {
                break;
            }
            const std::string block = all.substr(at, end - at);
            at = end;
            auto number = [&](const char* name) -> uint32_t {
                const size_t p = block.find(name);
                if (p == std::string::npos)
                {
                    return 0;
                }
                const size_t eq = block.find('=', p);
                return eq == std::string::npos ? 0 : static_cast<uint32_t>(std::strtoul(block.c_str() + eq + 1, nullptr, 10));
            };
            if (block.find("FRT_ENEMY") != std::string::npos)
            {
                const uint32_t a = number("id1");
                const uint32_t b = number("id2");
                g_enemies.insert({a, b});
                g_enemies.insert({b, a});
            }
        }
        LOG("World: {} hostile faction pairs", g_enemies.size() / 2);
    }

    // ---- The camera (cCameraController: +8 cos, +0xC sin of the turn) ------------------------------------------
    uintptr_t g_cameraVtable = 0;
    uintptr_t g_cameraGlobal = 0;
    int g_cameraTries = 0;

    bool readCamera(uintptr_t global, double& c, double& s)
    {
        __try
        {
            const uintptr_t obj = *reinterpret_cast<const uintptr_t*>(global);
            if (!obj || *reinterpret_cast<const uintptr_t*>(obj) != g_cameraVtable)
            {
                return false;
            }
            c = *reinterpret_cast<const float*>(obj + 8);
            s = *reinterpret_cast<const float*>(obj + 12);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }
}

bool World::camera(double& cosYaw, double& sinYaw)
{
    if (!g_ready)
    {
        return false;
    }
    if (!g_cameraVtable)
    {
        g_cameraVtable = GameCode::vtableOf("cCameraController");
        if (g_cameraVtable)
        {
            LOG("World: cCameraController vtable +{:x}", g_cameraVtable - GameCode::base());
        }
        else
        {
            LOG("World: cCameraController vtable NOT FOUND");
            g_cameraVtable = 1;   // don't search again
        }
    }
    if (g_cameraVtable == 1)
    {
        return false;
    }
    if (g_cameraGlobal && readCamera(g_cameraGlobal, cosYaw, sinYaw))
    {
        return true;
    }
    // The controller exists once a world is loaded; look again now and then.
    if (g_cameraTries++ % 60 != 0)
    {
        return false;
    }
    g_cameraGlobal = GameCode::findGlobalObject(g_cameraVtable);
    if (g_cameraGlobal)
    {
        LOG("World: camera controller through global +{:x}", g_cameraGlobal - GameCode::base());
    }
    return g_cameraGlobal && readCamera(g_cameraGlobal, cosYaw, sinYaw);
}

bool World::toScreen(const Vec3& p, double& nx, double& ny)
{
    double c = 0;
    double s = 0;
    if (!camera(c, s))
    {
        return false;
    }
    // cCameraController: +8, +0x18, +0x28 the camera's right, up and back axes (rows of 4 floats); +0x108 and
    // +0x11C the projection's x and y scale; +0x188 the eye as a position (sector + place: the render origin is the
    // eye's sector). Checked in the game: a click on the point projected 200 units beside the hero walked there.
    __try
    {
        const uintptr_t obj = *reinterpret_cast<const uintptr_t*>(g_cameraGlobal);
        const auto* f = reinterpret_cast<const float*>(obj);
        const Pos& eyePos = *reinterpret_cast<const Pos*>(obj + 0x188);
        const Vec3 eye = global(eyePos);
        const double dx = p.x - eye.x;
        const double dy = p.y - eye.y;
        const double dz = p.z - eye.z;
        const double x = dx * f[2] + dy * f[3] + dz * f[4];
        const double y = dx * f[6] + dy * f[7] + dz * f[8];
        const double depth = -(dx * f[10] + dy * f[11] + dz * f[12]);
        const double sx = f[0x108 / 4];
        const double sy = f[0x11C / 4];
        if (depth < 1 || sx <= 0 || sy <= 0)
        {
            return false;
        }
        nx = x * sx / depth;
        ny = y * sy / depth;
        return std::isfinite(nx) && std::isfinite(ny);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

std::vector<World::Creature> World::creatures(bool all)
{
    std::vector<Creature> out;
    const void* h = hero();
    if (!h)
    {
        return out;
    }
    if (!g_factionsRead)
    {
        readFactions();
    }
    const uint32_t heroFaction = readU32(h, kFaction);
    const uint32_t heroRef = readU32(h, g_refOffset);
    const uint32_t heroGroup = readU32(h, kGroup);
    for (const Entity& e : entities())
    {
        if (e.ptr == h || e.cls != "cEntityCreature" || (e.pos.sx == 0 && e.pos.sy == 0))
        {
            continue;
        }
        Creature c;
        c.ptr = e.ptr;
        c.ref = e.ref;
        c.at = global(e.pos);
        c.layer = e.pos.sz;
        c.health = readF32(e.ptr, kHealth);
        if (!(c.health > 0))
        {
            continue;
        }
        c.creatureId = readU32(e.ptr, kCreatureId);
        c.type = e.type;
        c.taskId = readU32(e.ptr, kTaskId);
        c.faction = readU32(e.ptr, kFaction);
        c.hostile = g_enemies.contains({heroFaction, c.faction});
        c.owner = readU32(e.ptr, kOwner);
        c.group = readU32(e.ptr, kGroup);
        c.mine = (heroRef != 0 && c.owner == heroRef) || (heroGroup != 0 && c.group == heroGroup);
        if (c.mine)
        {
            c.hostile = false;
        }
        // Seen in the game: 105 of 162 creatures around the hero stood at the height 1 exactly, the nearest 34 m
        // away; nothing else in their first 0x600 bytes tells them from the placed ones.
        c.active = !(e.pos.pz == 0.0f || e.pos.pz == 1.0f);
        if (!c.active && c.hostile && !all)
        {
            continue;
        }
        c.name = creatureName(c.taskId, c.creatureId);
        out.push_back(std::move(c));
    }
    return out;
}

double World::weaponReach()
{
    // The weapon in the hero's hand: an item of his (+0xAC the owner's ref) that is worn (+0xA4 bit 2; seen: 0x84
    // worn, 0x80 in the backpack). Looked up twice a second.
    static ULONGLONG last = 0;
    static double reach = 0;
    const ULONGLONG now = GetTickCount64();
    if (last != 0 && now - last < 500)
    {
        return reach;
    }
    last = now;
    reach = 0;
    const void* h = hero();
    if (!h)
    {
        return reach;
    }
    const uint32_t heroRef = readU32(h, g_refOffset);
    static std::string said;
    std::string found = "none";
    for (const Entity& e : entities())
    {
        if (e.cls != "cEntityWeapon" || readU32(e.ptr, 0xAC) != heroRef || (readU32(e.ptr, 0xA4) & 4) == 0)
        {
            continue;
        }
        const GameData::Type* t = GameData::type(e.type);
        if (!t)
        {
            continue;
        }
        const std::string& s = t->subfamily;
        double r = 0;
        if (s == "SUBFAM_PRI_SHORTBOW" || s == "SUBFAM_PRI_LONGBOW" || s == "SUBFAM_PRI_BLOWGUN" ||
            s == "SUBFAM_PRI_ENERGY_PISTOL" || s == "SUBFAM_PRI_ENERGY_WEAPON")
        {
            r = 525;
        }
        else if (s.starts_with("SUBFAM_PRI_THROW_"))
        {
            r = 300;
        }
        else if (s.starts_with("SUBFAM_PRI_MAGESTAFF"))
        {
            r = 325;
        }
        if (r > reach || found == "none")
        {
            found = std::format("{} (ref {}, reach {:.0f})", s, e.ref, r);
        }
        reach = std::max(reach, r);
    }
    if (found != said)
    {
        said = found;
        LOG("World: the hero's weapon: {}", found);
    }
    return reach;
}

void World::dump(std::string& out)
{
    Pos hp;
    const void* h = hero();
    if (!h || !heroPos(hp))
    {
        out += "=== World: no hero\n";
        return;
    }
    const Vec3 hg = global(hp);
    double c = 0;
    double s = 0;
    const bool cam = camera(c, s);
    out += std::format("=== World: hero {} ref {} faction {} at ({:.0f}, {:.0f}, {:.0f}) sector ({}, {}, {}) camera {}\n", h,
        readU32(h, g_refOffset), readU32(h, kFaction), hg.x, hg.y, hg.z, hp.sx, hp.sy, hp.sz,
        cam ? std::format("cos {:.3f} sin {:.3f}", c, s) : std::string("unknown"));
    {
        int range = -1;
        bool focus = false;
        const bool ok = minionOrders(range, focus);
        out += std::format("=== Minions: hero group {} owner {} orders {}\n", readU32(h, kGroup), readU32(h, kOwner),
            ok ? std::format("range {} focus {}", range, focus) : std::string("unreadable"));
    }
    std::vector<Creature> cs = creatures(true);
    std::sort(cs.begin(), cs.end(), [&](const Creature& a, const Creature& b) {
        return std::hypot(a.at.x - hg.x, a.at.y - hg.y) < std::hypot(b.at.x - hg.x, b.at.y - hg.y);
    });
    out += std::format("=== Creatures: {}\n", cs.size());
    for (const Creature& cr : cs)
    {
        const double dx = cr.at.x - hg.x;
        const double dy = cr.at.y - hg.y;
        out += std::format("{:6} {:<30} {} id {} task {} faction {} hp {:.0f} d {:.0f} dz {:.0f} owner {} group {}\n", cr.ref,
            cr.name.empty() ? std::string("?") : cr.name, cr.mine ? "mine  " : !cr.active ? "unplaced" : cr.hostile ? "enemy " : "friend", cr.creatureId,
            cr.taskId, cr.faction, cr.health, std::hypot(dx, dy), cr.at.z - hg.z, cr.owner, cr.group);
    }
    {
        // The world list around the hero (25 m), every class.
        std::vector<WorldObject> close;
        for (WorldObject& o : worldObjects(true))
        {
            if (std::hypot(o.at.x - hg.x, o.at.y - hg.y) < 1000)
            {
                close.push_back(std::move(o));
            }
        }
        std::sort(close.begin(), close.end(), [&](const WorldObject& a, const WorldObject& b) {
            return std::hypot(a.at.x - hg.x, a.at.y - hg.y) < std::hypot(b.at.x - hg.x, b.at.y - hg.y);
        });
        out += std::format("=== World list within 25 m: {}\n", close.size());
        for (const WorldObject& o : close)
        {
            const GameData::Type* t = GameData::type(o.type);
            out += std::format("{:6} {:<20} type {} {} d {:.0f} at ({:.0f}, {:.0f}, {:.0f}) layer {} closed {} loot {}\n", o.ref, o.cls,
                o.type, t ? t->subfamily : std::string("?"), std::hypot(o.at.x - hg.x, o.at.y - hg.y), o.at.x, o.at.y, o.at.z,
                o.layer, o.closed, o.loot);
        }
    }
    const std::vector<Entity> all = entities();
    out += std::format("=== Other entities: {}\n", all.size());
    for (const Entity& e : all)
    {
        if (e.cls == "cEntityCreature")
        {
            continue;
        }
        const Vec3 g = global(e.pos);
        out += std::format("{:6} {:<20} at ({:.0f}, {:.0f}, {:.0f}) type {}\n", e.ref, e.cls, g.x, g.y, g.z, readU32(e.ptr, 0xb0));
    }
}

bool World::minionOrders(int& range, bool& focus)
{
    const void* h = hero();
    if (!h)
    {
        return false;
    }
    __try
    {
        const uintptr_t block = *reinterpret_cast<const uintptr_t*>(static_cast<const char*>(h) + 0x2F8);
        if (block < 0x10000 || block > 0x00007FFFFFFFFFFFull)
        {
            return false;
        }
        const uint8_t b = *reinterpret_cast<const uint8_t*>(block + 0x100);
        range = b & 3;
        focus = (b & 4) != 0;
        return range <= 2;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

namespace
{
    // The creatures' message function (their first virtual function): the game asks the hero for his values with it,
    // message 0x30 his level, 0x66 his experience (the HUD's code, +4cc85d), 0x6B his gold (the Lua function getGold).
    using CreatureMessageFn = int64_t(__fastcall*)(const void* self, uint32_t message, uint64_t a, void* b, uint64_t c);
    constexpr uint32_t kMsgLevel = 0x30;
    constexpr uint32_t kMsgExperience = 0x66;
    constexpr uint32_t kMsgGold = 0x6B;

    bool askCreature(const void* creature, uint32_t message, int64_t& out)
    {
        __try
        {
            const auto* vtable = *reinterpret_cast<const CreatureMessageFn* const*>(creature);
            out = vtable[0](creature, message, 0, nullptr, 0);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    // The experience a level ends at: f(manager(), level), both called by the HUD's code right after it asked for
    // the level ("mov edx, 30h; ...; cmp eax, 1; jbe; call manager; lea edx, [rbx-1]; mov rcx, rax; call f").
    using LevelManagerFn = void*(__fastcall*)();
    using LevelExperienceFn = uint32_t(__fastcall*)(void* manager, uint32_t level);
    LevelManagerFn g_levelManager = nullptr;
    LevelExperienceFn g_levelExperience = nullptr;
    bool g_levelTried = false;

    void findLevelTable()
    {
        g_levelTried = true;
        const uintptr_t at = GameCode::findUnique(
            "BA 30 00 00 00 48 8B 0B 4C 8B 11 4C 89 7C 24 20 45 33 C9 45 33 C0 48 8B CB 41 FF D2 48 8B D8 48 89 45 ?? 83 F8 01 76 ?? "
            "E8 ?? ?? ?? ?? 8D 53 FF 48 8B C8 E8 ?? ?? ?? ??");
        if (!at)
        {
            LOG("World: the game's table of experience per level was not found");
            return;
        }
        int32_t rel = 0;
        std::memcpy(&rel, reinterpret_cast<const void*>(at + 41), 4);
        g_levelManager = reinterpret_cast<LevelManagerFn>(GameCode::followJumps(at + 45 + rel));
        std::memcpy(&rel, reinterpret_cast<const void*>(at + 52), 4);
        g_levelExperience = reinterpret_cast<LevelExperienceFn>(GameCode::followJumps(at + 56 + rel));
        LOG("World: experience per level: manager +{:x}, table +{:x}", reinterpret_cast<uintptr_t>(g_levelManager) - GameCode::base(),
            reinterpret_cast<uintptr_t>(g_levelExperience) - GameCode::base());
    }

    bool callLevelTable(uint32_t level, uint32_t& out)
    {
        __try
        {
            void* manager = g_levelManager();
            if (!manager)
            {
                return false;
            }
            out = g_levelExperience(manager, level);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }
}

bool World::heroLevel(int& out)
{
    int64_t v = 0;
    const void* h = hero();
    if (!h || !askCreature(h, kMsgLevel, v) || v < 1 || v > 1000)
    {
        return false;
    }
    out = static_cast<int>(v);
    return true;
}

bool World::heroExperience(long long& out)
{
    int64_t v = 0;
    const void* h = hero();
    if (!h || !askCreature(h, kMsgExperience, v))
    {
        return false;
    }
    out = static_cast<uint32_t>(v);
    return true;
}

bool World::heroGold(long long& out)
{
    int64_t v = 0;
    const void* h = hero();
    if (!h || !askCreature(h, kMsgGold, v))
    {
        return false;
    }
    out = static_cast<uint32_t>(v);
    return true;
}

bool World::experienceForLevel(int level, long long& out)
{
    if (!g_levelTried)
    {
        findLevelTable();
    }
    uint32_t v = 0;
    if (!g_levelManager || !g_levelExperience || level < 1 || !callLevelTable(static_cast<uint32_t>(level), v))
    {
        return false;
    }
    out = v;
    return true;
}

uint32_t World::heroType()
{
    const void* h = hero();
    return h ? readU32(h, 0xB0) : 0;
}

bool World::heroHealth(float& out)
{
    const void* h = hero();
    if (!h)
    {
        return false;
    }
    out = readF32(h, kHealth);
    return out == out;   // not NaN
}
