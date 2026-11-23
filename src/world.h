#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The game world as the client sees it: the hero and the objects (entities) of the object manager, found through
// the game's own Lua functions (getHeroPosition, getHeroRef) so a patch that moves code is followed.
namespace World
{
    // A position as the game keeps it: the sector and the place inside it.
    struct Pos
    {
        int32_t sx = 0;
        int32_t sy = 0;
        int32_t sz = 0;
        float px = 0;
        float py = 0;
        float pz = 0;
    };

    struct Entity
    {
        const void* ptr = nullptr;
        uint32_t ref = 0;
        std::string cls;
        Pos pos;
    };

    // Finds the game's functions; false when something is missing (the log says what).
    bool init();
    bool ready();
    // The hero (null outside the game world).
    const void* hero();
    bool heroPos(Pos& out);
    // Every entity of the object manager (with class names), for the dump.
    std::vector<Entity> entities();
    void dump(std::string& out);
}
