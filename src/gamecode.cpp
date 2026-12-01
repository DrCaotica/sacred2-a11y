#include "gamecode.h"

#include <windows.h>
#include <cstring>

namespace
{
    uintptr_t g_base = 0;

    void init()
    {
        if (!g_base)
        {
            g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        }
    }

    // A tiny x64 length decoder for the instructions found at a function's start (enough to walk to its calls).
    // Returns 0 when unsure.
    size_t insnLength(const uint8_t* p)
    {
        size_t i = 0;
        bool rexW = false;
        bool opsize = false;
        // prefixes
        for (;;)
        {
            if (p[i] == 0x66) { opsize = true; ++i; continue; }
            if (p[i] == 0xF2 || p[i] == 0xF3 || p[i] == 0x2E || p[i] == 0x3E || p[i] == 0x26 || p[i] == 0x64 || p[i] == 0x65 || p[i] == 0x36) { ++i; continue; }
            break;
        }
        if ((p[i] & 0xF0) == 0x40)
        {
            rexW = (p[i] & 8) != 0;
            ++i;
        }
        const uint8_t op = p[i++];
        auto modrm = [&](size_t immBytes) -> size_t {
            const uint8_t m = p[i++];
            const uint8_t mod = m >> 6;
            const uint8_t rm = m & 7;
            if (mod != 3 && rm == 4)
            {
                const uint8_t sib = p[i++];
                if (mod == 0 && (sib & 7) == 5) i += 4;
            }
            if (mod == 1) i += 1;
            else if (mod == 2) i += 4;
            else if (mod == 0 && rm == 5) i += 4;
            return i + immBytes;
        };
        switch (op)
        {
        case 0xE8: case 0xE9: return i + 4;
        case 0xEB: case 0x74: case 0x75: case 0x72: case 0x73: case 0x76: case 0x77: case 0x7C: case 0x7D: case 0x7E: case 0x7F: case 0x78: case 0x79: return i + 1;
        case 0xC3: case 0xCC: case 0x90: return i;
        case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
        case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F: return i;
        case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF: return i + (rexW ? 8 : 4);
        case 0x89: case 0x8B: case 0x8D: case 0x85: case 0x84: case 0x33: case 0x31: case 0x2B: case 0x29: case 0x03: case 0x01:
        case 0x3B: case 0x39: case 0x23: case 0x21: case 0x0B: case 0x09: case 0x63: case 0x87: case 0x88: case 0x8A: case 0x38: case 0x3A:
            return modrm(0);
        case 0x80: case 0x82: case 0x83: case 0xC0: case 0xC1: case 0xC6: return modrm(1);
        case 0x81: case 0xC7: case 0x69: return modrm(opsize ? 2 : 4);
        case 0xF6: { const uint8_t reg = (p[i] >> 3) & 7; return modrm(reg < 2 ? 1 : 0); }
        case 0xF7: { const uint8_t reg = (p[i] >> 3) & 7; return modrm(reg < 2 ? (opsize ? 2 : 4) : 0); }
        case 0xFF: case 0xD1: case 0xD3: case 0xFE: return modrm(0);
        case 0x0F:
        {
            const uint8_t op2 = p[i++];
            if (op2 >= 0x80 && op2 <= 0x8F) return i + 4;
            if (op2 == 0x1F || op2 == 0xB6 || op2 == 0xB7 || op2 == 0xBE || op2 == 0xBF || op2 == 0x10 || op2 == 0x11 ||
                op2 == 0x28 || op2 == 0x29 || op2 == 0x2E || op2 == 0x2F || op2 == 0x57 || op2 == 0x58 || op2 == 0x59 ||
                op2 == 0x5A || op2 == 0x5B || op2 == 0x5C || op2 == 0x5E || op2 == 0x6E || op2 == 0x7E || op2 == 0xD6 ||
                op2 == 0x2A || op2 == 0x2C || op2 == 0x2D || op2 == 0xAF || (op2 >= 0x40 && op2 <= 0x4F) || (op2 >= 0x90 && op2 <= 0x9F) ||
                op2 == 0xE6 || op2 == 0x54 || op2 == 0x55 || op2 == 0x56)
            {
                return modrm(0);
            }
            if (op2 == 0xBA || op2 == 0xC6 || op2 == 0x70) return modrm(1);
            return 0;
        }
        default:
            return 0;
        }
    }
}

uintptr_t GameCode::base()
{
    init();
    return g_base;
}

GameCode::Section GameCode::section(const char* name)
{
    init();
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(g_base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(g_base + dos->e_lfanew);
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s)
    {
        char n[9] = {};
        std::memcpy(n, s->Name, 8);
        if (std::strcmp(n, name) == 0)
        {
            return {g_base + s->VirtualAddress, s->Misc.VirtualSize};
        }
    }
    return {};
}

uintptr_t GameCode::findString(std::string_view text)
{
    const Section rd = section(".rdata");
    const char* p = reinterpret_cast<const char*>(rd.start);
    const char* end = p + rd.size - text.size() - 1;
    for (; p < end; ++p)
    {
        if (*p == text[0] && std::memcmp(p, text.data(), text.size()) == 0 && p[text.size()] == '\0' && (p == reinterpret_cast<const char*>(rd.start) || p[-1] == '\0'))
        {
            return reinterpret_cast<uintptr_t>(p);
        }
    }
    return 0;
}

uintptr_t GameCode::findPointerTo(uintptr_t target)
{
    for (const char* name : {".rdata", ".data"})
    {
        const Section s = section(name);
        const auto* p = reinterpret_cast<const uintptr_t*>(s.start);
        const auto* end = reinterpret_cast<const uintptr_t*>(s.start + s.size - 8);
        for (; p < end; ++p)
        {
            if (*p == target)
            {
                return reinterpret_cast<uintptr_t>(p);
            }
        }
    }
    return 0;
}

uintptr_t GameCode::luaFunction(std::string_view name)
{
    const uintptr_t str = findString(name);
    if (!str)
    {
        return 0;
    }
    const uintptr_t entry = findPointerTo(str);
    if (!entry)
    {
        return 0;
    }
    // luaL_Reg { const char* name; lua_CFunction func; }
    return followJumps(*reinterpret_cast<const uintptr_t*>(entry + 8));
}

uintptr_t GameCode::luaFunctionByCode(std::string_view name)
{
    const uintptr_t str = findString(name);
    const Section text = section(".text");
    if (!str || !text.start)
    {
        return 0;
    }
    const auto* p = reinterpret_cast<const uint8_t*>(text.start);
    for (size_t i = 0; i + 7 <= text.size; ++i)
    {
        // lea rdx, [rip + rel32] -> the name
        if (p[i] != 0x48 || p[i + 1] != 0x8D || p[i + 2] != 0x15)
        {
            continue;
        }
        const uintptr_t at = text.start + i;
        if (at + 7 + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(p + i + 3)) != str)
        {
            continue;
        }
        // lea r8, [rip + rel32] -> the function, just before
        if (i >= 7 && p[i - 7] == 0x4C && p[i - 6] == 0x8D && p[i - 5] == 0x05)
        {
            return followJumps(at + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(p + i - 4)));
        }
    }
    return 0;
}

uintptr_t GameCode::followJumps(uintptr_t code)
{
    for (int i = 0; i < 4 && code; ++i)
    {
        const auto* p = reinterpret_cast<const uint8_t*>(code);
        if (p[0] != 0xE9)
        {
            break;
        }
        code = code + 5 + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(p + 1));
    }
    return code;
}

uintptr_t GameCode::nthCall(uintptr_t code, int n, size_t maxBytes)
{
    const auto* p = reinterpret_cast<const uint8_t*>(code);
    size_t at = 0;
    int found = 0;
    while (at < maxBytes)
    {
        if (p[at] == 0xE8)
        {
            const uintptr_t target = code + at + 5 + static_cast<intptr_t>(*reinterpret_cast<const int32_t*>(p + at + 1));
            if (found++ == n)
            {
                return followJumps(target);
            }
        }
        if (p[at] == 0xC3)
        {
            break;
        }
        const size_t len = insnLength(p + at);
        if (!len)
        {
            return 0;
        }
        at += len;
    }
    return 0;
}

bool GameCode::readable(const void* p, size_t size)
{
    if (!p)
    {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(p, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT)
    {
        return false;
    }
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))
    {
        return false;
    }
    const uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return reinterpret_cast<uintptr_t>(p) + size <= end;
}

namespace
{
    // The raw ".?AV...@@" name, or null; SEH only here (no C++ objects to unwind).
    const char* rawTypeName(const void* object, uintptr_t base, GameCode::Section rd)
    {
        __try
        {
            const uintptr_t vtable = *reinterpret_cast<const uintptr_t*>(object);
            if (vtable < rd.start || vtable >= rd.start + rd.size)
            {
                return nullptr;
            }
            const uintptr_t col = *reinterpret_cast<const uintptr_t*>(vtable - 8);
            if (col < rd.start || col >= rd.start + rd.size)
            {
                return nullptr;
            }
            // x64 CompleteObjectLocator: signature, offset, cdOffset, typeDescriptor rva, ...
            const uint32_t tdRva = *reinterpret_cast<const uint32_t*>(col + 12);
            const char* name = reinterpret_cast<const char*>(base + tdRva + 16);
            if (name[0] != '.' || name[1] != '?' || name[2] != 'A')
            {
                return nullptr;
            }
            volatile char touch = name[4];
            (void)touch;
            return name;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }
}

std::string GameCode::className(const void* object)
{
    init();
    static const Section rd = section(".rdata");
    const char* name = rawTypeName(object, g_base, rd);
    if (!name)
    {
        return {};
    }
    const char* s = name + 4;
    const char* e = std::strstr(s, "@@");
    return e ? std::string(s, static_cast<size_t>(e - s)) : std::string(s);
}

uintptr_t GameCode::vtableOf(std::string_view className)
{
    init();
    // The type descriptor: {vftable ptr, spare, ".?AV<name>@@"} in .data.
    const std::string decorated = std::string(".?AV") + std::string(className) + "@@";
    const Section data = section(".data");
    uintptr_t td = 0;
    for (const char* p = reinterpret_cast<const char*>(data.start); p + decorated.size() + 1 < reinterpret_cast<const char*>(data.start + data.size); ++p)
    {
        if (*p == '.' && std::memcmp(p, decorated.c_str(), decorated.size() + 1) == 0)
        {
            td = reinterpret_cast<uintptr_t>(p) - 16;
            break;
        }
    }
    if (!td)
    {
        return 0;
    }
    const uint32_t tdRva = static_cast<uint32_t>(td - g_base);
    // The complete object locator of the most derived class: {signature 1, offset 0, cdOffset, tdRva, ...} in .rdata,
    // and the vtable right after a pointer to it.
    const Section rd = section(".rdata");
    for (uintptr_t a = rd.start; a + 24 <= rd.start + rd.size; a += 4)
    {
        const auto* col = reinterpret_cast<const uint32_t*>(a);
        if (col[0] == 1 && col[1] == 0 && col[3] == tdRva)
        {
            for (uintptr_t v = rd.start; v + 8 <= rd.start + rd.size; v += 8)
            {
                if (*reinterpret_cast<const uintptr_t*>(v) == a)
                {
                    return v + 8;
                }
            }
        }
    }
    return 0;
}

namespace
{
    uintptr_t readQ(uintptr_t a)
    {
        __try
        {
            return *reinterpret_cast<const uintptr_t*>(a);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return 0;
        }
    }
}

namespace
{
    // "48 8B ?? 05" -> 0x48, 0x8B, -1, 0x05
    std::vector<int> parsePattern(std::string_view pattern)
    {
        std::vector<int> out;
        const auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
        for (size_t i = 0; i + 1 < pattern.size(); )
        {
            if (pattern[i] == ' ')
            {
                ++i;
                continue;
            }
            if (pattern[i] == '?')
            {
                out.push_back(-1);
            }
            else
            {
                const int hi = hex(pattern[i]);
                const int lo = hex(pattern[i + 1]);
                if (hi < 0 || lo < 0)
                {
                    return {};
                }
                out.push_back(hi * 16 + lo);
            }
            i += 2;
        }
        return out;
    }

    bool matchAt(const uint8_t* p, const std::vector<int>& bytes)
    {
        for (size_t i = 0; i < bytes.size(); ++i)
        {
            if (bytes[i] >= 0 && p[i] != bytes[i])
            {
                return false;
            }
        }
        return true;
    }
}

std::vector<uintptr_t> GameCode::findPattern(std::string_view pattern, size_t limit)
{
    std::vector<uintptr_t> out;
    const std::vector<int> bytes = parsePattern(pattern);
    const Section text = section(".text");
    if (bytes.empty() || bytes[0] < 0 || !text.start || text.size < bytes.size())
    {
        return out;
    }
    const auto* p = reinterpret_cast<const uint8_t*>(text.start);
    const auto* end = p + text.size - bytes.size();
    const int first = bytes[0];
    for (const uint8_t* at = p; at <= end && out.size() < limit; ++at)
    {
        at = static_cast<const uint8_t*>(std::memchr(at, first, static_cast<size_t>(end - at) + 1));
        if (!at)
        {
            break;
        }
        if (matchAt(at, bytes))
        {
            out.push_back(reinterpret_cast<uintptr_t>(at));
        }
    }
    return out;
}

uintptr_t GameCode::findUnique(std::string_view pattern)
{
    const std::vector<uintptr_t> found = findPattern(pattern, 2);
    return found.size() == 1 ? found.front() : 0;
}

bool GameCode::matches(uintptr_t code, std::string_view pattern)
{
    const std::vector<int> bytes = parsePattern(pattern);
    return code && !bytes.empty() && readable(reinterpret_cast<const void*>(code), bytes.size()) &&
           matchAt(reinterpret_cast<const uint8_t*>(code), bytes);
}

uintptr_t GameCode::findGlobalObject(uintptr_t vtable)
{
    if (!vtable)
    {
        return 0;
    }
    const Section data = section(".data");
    for (uintptr_t a = data.start; a + 8 <= data.start + data.size; a += 8)
    {
        const uintptr_t obj = *reinterpret_cast<const uintptr_t*>(a);
        // Heap objects only (not the image itself), 8-aligned.
        if (obj < 0x10000 || (obj & 7) || (obj >= g_base && obj < g_base + 0x4000000) || obj > 0x7FFFFFFFFFFF)
        {
            continue;
        }
        if (readQ(obj) == vtable)
        {
            return a;
        }
    }
    return 0;
}
