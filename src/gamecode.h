#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// Finding things in sacred2.exe without fixed addresses: strings, the pointers to them, the code that follows from
// there (the Lua functions' registration table names each function, so a patch that moves code finds it again).
namespace GameCode
{
    struct Section
    {
        uintptr_t start = 0;
        size_t size = 0;
    };

    uintptr_t base();
    Section section(const char* name);
    // The address of a zero-terminated string in .rdata (exact match).
    uintptr_t findString(std::string_view text);
    // The first 8-byte pointer to `target` in .rdata or .data.
    uintptr_t findPointerTo(uintptr_t target);
    // A Lua function of the game by its registered name.
    uintptr_t luaFunction(std::string_view name);
    // A Lua function registered by code ("lea r8, function; lea rdx, name; call register"), not by a table.
    uintptr_t luaFunctionByCode(std::string_view name);
    // Follows `jmp rel32` thunks (the exe is linked incrementally).
    uintptr_t followJumps(uintptr_t code);
    // The target of the n-th `call rel32` in a function (0-based), thunks followed; 0 if none within `maxBytes`.
    uintptr_t nthCall(uintptr_t code, int n, size_t maxBytes = 256);
    // The class name of a polymorphic object from its RTTI ("cEntityCreature"); empty if not readable.
    std::string className(const void* object);
    // The vtable of a class by its RTTI name ("cCameraController"); 0 if not found.
    uintptr_t vtableOf(std::string_view className);
    // A global (in .data) that points to an object with the given vtable: the address of the global, 0 if none.
    uintptr_t findGlobalObject(uintptr_t vtable);
    // Reading memory that might not be there.
    bool readable(const void* p, size_t size);
}
