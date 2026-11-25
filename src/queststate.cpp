#include "queststate.h"
#include "gamecode.h"
#include "log.h"

#include <windows.h>

#include <cstring>

namespace
{
    using StateFn = uint8_t (*)(void*, int);

    // The quest managers by game context (the getter indexes this table with the calling thread's context; the
    // server's manager is the one that is set). Found in the getter's code: lea rcx, [rip + table].
    void* const* g_table = nullptr;
    StateFn g_state = nullptr;
    bool g_tried = false;

    // The server's quest manager: the table's entry that is a cQuestMgr.
    void* manager()
    {
        for (int i = 0; i < 4; ++i)
        {
            void* m = GameCode::readable(g_table + i, sizeof(void*)) ? g_table[i] : nullptr;
            if (m && GameCode::className(m) == "cQuestMgr")
            {
                return m;
            }
        }
        return nullptr;
    }

    int stateOf(void* mgr, uint32_t id)
    {
        __try
        {
            return g_state(mgr, static_cast<int>(id));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return -3;
        }
    }

    // raw: the byte returned, -2 no manager, -3 an exception.
    int callRaw(uint32_t id, void*& mgrOut)
    {
        mgrOut = manager();
        return mgrOut ? stateOf(mgrOut, id) : -2;
    }

    QuestState::State call(uint32_t id)
    {
        void* mgr = nullptr;
        const int raw = callRaw(id, mgr);
        static int logged = 0;
        if (logged < 6)
        {
            ++logged;
            LOG("QuestState: raw quest {} -> {} (manager {})", id, raw, mgr);
        }
        return raw >= 0 && raw <= 11 ? static_cast<QuestState::State>(raw) : QuestState::Unknown;
    }
}

bool QuestState::init()
{
    if (g_tried)
    {
        return g_state != nullptr;
    }
    g_tried = true;
    const uintptr_t fn = GameCode::luaFunctionByCode("getQuestState");
    if (!fn)
    {
        LOG("QuestState: getQuestState not found");
        return false;
    }
    // getQuestState: ... call <quest manager>; mov edx, edi; mov rcx, rax; call <state of (manager, id)>
    static const uint8_t kMid[] = {0x8B, 0xD7, 0x48, 0x8B, 0xC8, 0xE8};
    const auto* p = reinterpret_cast<const uint8_t*>(fn);
    for (size_t i = 5; i + sizeof kMid + 4 < 0x200; ++i)
    {
        if (p[i - 5] != 0xE8 || std::memcmp(p + i, kMid, sizeof kMid) != 0)
        {
            continue;
        }
        const uintptr_t mgr = fn + i + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(p + i - 4));
        const uintptr_t at = fn + i + sizeof kMid - 1;   // the second call
        const uintptr_t state = at + 5 + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(p + i + sizeof kMid));
        const uintptr_t getter = GameCode::followJumps(mgr);
        const auto* g = reinterpret_cast<const uint8_t*>(getter);
        for (size_t k = 0; k + 7 <= 24; ++k)
        {
            if (g[k] == 0x48 && g[k + 1] == 0x8D && g[k + 2] == 0x0D)
            {
                g_table = reinterpret_cast<void* const*>(getter + k + 7 + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(g + k + 3)));
                break;
            }
        }
        if (!g_table)
        {
            LOG("QuestState: the manager table not found");
            return false;
        }
        g_state = reinterpret_cast<StateFn>(GameCode::followJumps(state));
        LOG("QuestState: getQuestState +{:x}, manager table +{:x}, state +{:x}", fn - GameCode::base(),
            reinterpret_cast<uintptr_t>(g_table) - GameCode::base(), reinterpret_cast<uintptr_t>(g_state) - GameCode::base());
        return true;
    }
    LOG("QuestState: the calls in getQuestState not recognised");
    return false;
}

QuestState::State QuestState::of(uint32_t questId)
{
    if (!g_state && !init())
    {
        return Unknown;
    }
    const State s = call(questId);
    static int logged = 0;
    if (logged < 8 && s != Unknown)
    {
        ++logged;   // the first few, to see in a log that the game's answers make sense
        LOG("QuestState: quest {} -> {}", questId, static_cast<int>(s));
    }
    return s;
}
