#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The game world as the client sees it: the hero and the objects (entities) of the object manager, found through
// the game's own Lua functions (getHeroPosition, getHeroRef) so a patch that moves code is followed.
namespace World
{
    // A position as the game keeps it: the sector (3200 units square) and the place inside it.
    struct Pos
    {
        int32_t sx = 0;
        int32_t sy = 0;
        int8_t sz = 0;   // the layer (followed by 3 bytes of padding)
        uint8_t pad[3] = {};
        float px = 0;
        float py = 0;
        float pz = 0;    // height
    };
    static_assert(sizeof(Pos) == 24);

    constexpr double kSector = 3200.0;
    // About 40 units to the metre (a guard's logic box is 73 units high).
    constexpr double kUnitsPerMetre = 40.0;

    struct Vec3
    {
        double x = 0;
        double y = 0;
        double z = 0;
    };
    inline Vec3 global(const Pos& p) { return {p.sx * kSector + p.px, p.sy * kSector + p.py, p.pz}; }

    struct Entity
    {
        const void* ptr = nullptr;
        uint32_t ref = 0;
        std::string cls;
        Pos pos;
    };

    // A creature as the mod reports it.
    struct Creature
    {
        const void* ptr = nullptr;
        uint32_t ref = 0;
        Vec3 at;
        uint32_t creatureId = 0;   // creatures.txt id
        uint32_t taskId = 0;       // quest.txt task creature id (named NPCs), 0 for the others
        uint32_t faction = 0;
        float health = 0;
        bool hostile = false;
        std::string name;          // in the game's language; empty if the game has none
    };

    // Finds the game's functions; false when something is missing (the log says what).
    bool init();
    bool ready();
    // The hero (null outside the game world).
    const void* hero();
    bool heroPos(Pos& out);
    // The camera's turn: forward on the ground is (-sin, cos), right is (cos, sin). False while unknown.
    bool camera(double& cosYaw, double& sinYaw);
    // Where a point of the world is on the screen, in the projection's terms: x from -1 (left) to 1 (right), y from
    // -1 (bottom) to 1 (top). False while the camera is unknown or the point is behind it.
    bool toScreen(const Vec3& p, double& nx, double& ny);
    // Living creatures but the hero, with names and hostility.
    std::vector<Creature> creatures();
    // Every entity of the object manager (with class names), for the dump.
    std::vector<Entity> entities();
    void dump(std::string& out);
}
