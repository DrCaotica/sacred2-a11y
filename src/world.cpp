#include "world.h"
#include "gamecode.h"
#include "log.h"

#include <windows.h>
#include <cmath>
#include <format>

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

    bool readVector(void* mgr, const void* const*& begin, const void* const*& end)
    {
        __try
        {
            begin = *reinterpret_cast<const void* const**>(static_cast<char*>(mgr) + g_vectorOffset);
            end = *reinterpret_cast<const void* const**>(static_cast<char*>(mgr) + g_vectorOffset + 8);
            return begin && end >= begin && end - begin < 1'000'000;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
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
    g_ready = g_mgr && g_hero && g_pos;
    return g_ready;
}

bool World::ready()
{
    return g_ready;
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
        out.push_back(std::move(ent));
    }
    return out;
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
    out += std::format("=== World: hero {} ref {} class {} sector ({}, {}, {}) pos ({:.2f}, {:.2f}, {:.2f})\n", h,
        readU32(h, g_refOffset), GameCode::className(h), hp.sx, hp.sy, hp.sz, hp.px, hp.py, hp.pz);
    const std::vector<Entity> all = entities();
    out += std::format("=== Entities: {}\n", all.size());
    for (const Entity& e : all)
    {
        const bool sameSector = e.pos.sx == hp.sx && e.pos.sy == hp.sy;
        const float dx = e.pos.px - hp.px;
        const float dy = e.pos.py - hp.py;
        const float d = std::sqrt(dx * dx + dy * dy);
        out += std::format("{:6} {:<32} sector ({}, {}, {}) pos ({:.1f}, {:.1f}, {:.1f}){}\n", e.ref, e.cls, e.pos.sx, e.pos.sy,
            e.pos.sz, e.pos.px, e.pos.py, e.pos.pz, sameSector ? std::format(" d={:.1f}", d) : std::string());
    }
}
