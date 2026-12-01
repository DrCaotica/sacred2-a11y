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
        uint32_t type = 0;        // itemtype.txt id (+0xB0)
    };

    // An item lying on the ground (cItemBase, cEntityWeapon, cEntityArmor, cEntityShield outside an inventory).
    struct GroundItem
    {
        const void* ptr = nullptr;
        uint32_t ref = 0;
        Vec3 at;
        int layer = 0;
        uint32_t type = 0;
        uint32_t blueprint = 0;   // blueprint.txt id (+0x164)
    };

    // A thing of the world list (cObjectMgr + 0x70, its own refs): a chest, a barrel, a door, a mount.
    struct WorldObject
    {
        const void* ptr = nullptr;
        uint32_t ref = 0;
        std::string cls;
        Vec3 at;
        int layer = 0;
        uint32_t type = 0;
        uint32_t loot = 0;        // +0xBC: what a container still holds (0 once opened)
        uint32_t closed = 0;      // +0x138: 14 while an openable container is shut, 0 once opened (0 for decoration)
        // +0x30: the turn as two rows of a matrix: an offset (dx, dy) in the world is (dx * c, dx * s) + ... in the
        // object's own frame: local x = dx * rot[0] + dy * rot[2], local y = dx * rot[1] + dy * rot[3].
        float rot[4] = {1, 0, 0, 1};
    };

    // A creature as the mod reports it.
    struct Creature
    {
        const void* ptr = nullptr;
        uint32_t ref = 0;
        Vec3 at;
        int layer = 0;             // Pos.sz: 0 the surface, 1, 2 the cave levels (navi files D1, D2)
        uint32_t creatureId = 0;   // creatures.txt id
        uint32_t type = 0;         // itemtype.txt id (+0xB0): the subfamily tells animals from people
        uint32_t taskId = 0;       // quest.txt task creature id (named NPCs), 0 for the others
        uint32_t faction = 0;
        float health = 0;
        bool hostile = false;
        std::string name;          // in the game's language; empty if the game has none
        uint32_t owner = 0;        // +0x414: the ref of the creature it serves (from the code; a summoned minion's)
        uint32_t group = 0;        // +0x308: its group's id (the game's portrait list is the hero's group)
        bool mine = false;         // the hero's: his minion, carrier or escort (owner or group); never an enemy
        // False while the game has not placed it yet: creatures far from the hero wait at the height 0 or 1 (not
        // drawn, not to be pointed at or attacked) and get their real height when the hero comes near.
        bool active = true;
    };

    // How far the hero's weapon reaches, in world units: 525 with a bow, a blowgun or an energy weapon, 300 with a
    // throwing weapon, 325 with a mage staff (balance.txt RangeDistance / RangeMidrange and the ranges of the hero's
    // projectile spells); 0 with a melee weapon or bare hands.
    double weaponReach();

    // The order the hero's minions have (hero +0x2F8 -> byte +0x100, kept as minion_behavior in options.txt):
    // `range` 0 near the hero, 1 medium, 2 spread out; `focus`: attack as a group (else each his own target).
    // False when it cannot be read.
    bool minionOrders(int& range, bool& focus);

    // Finds the game's functions; false when something is missing (the log says what).
    bool init();
    bool ready();
    // What the game has under the mouse pointer (the hero left out): its ref and kind (low byte 2: a creature, 1: a
    // thing of the world list). The game's interaction hint is about it. False when the pointer is on nothing.
    bool hovered(uint32_t& ref, uint32_t& kind);
    // An entity's position as the game keeps it; false when it cannot be read.
    bool posOf(const void* entity, Pos& out);
    // The game's input device: 1 the gamepad (from the code), 3 seen with mouse and keyboard; 0 when unknown.
    // (The real one, also while beginPadDevice holds.)
    int inputDevice();
    // The function that gives the game's state (input device, what the pointer is on) was found.
    bool stateKnown();
    // For the length of a call into the game's gamepad code (CrossKey): the game's state names the gamepad as the
    // input device, without the game switching (no window is rebuilt, nobody is told). On the game's thread only;
    // every begin that returned true needs its end. False when the state cannot be written (nothing was changed).
    bool beginPadDevice();
    void endPadDevice();
    // The hero (null outside the game world).
    const void* hero();
    bool heroPos(Pos& out);
    // The hero's health now (cEntityCreature +0x1B0); false outside the world.
    bool heroHealth(float& out);
    // The hero's level, experience and gold, asked of the hero as the game's own code asks (the creatures' message
    // function); false outside the world or when the answer makes no sense.
    bool heroLevel(int& out);
    bool heroExperience(long long& out);
    bool heroGold(long long& out);
    // The experience at which a level ends (the next one begins), from the game's own table; false when the table
    // was not found.
    bool experienceForLevel(int level, long long& out);
    // The hero's item type (+0xB0): 1 Seraphim, 2 Dryad, 3 Shadow Warrior, 4 Inquisitor, 5 High Elf, 6 Temple
    // Guardian, 7 Dragon Mage (the game's quest titles go by it); 0 outside the world.
    uint32_t heroType();
    // The camera's turn: forward on the ground is (-sin, cos), right is (cos, sin). False while unknown.
    bool camera(double& cosYaw, double& sinYaw);
    // Where a point of the world is on the screen, in the projection's terms: x from -1 (left) to 1 (right), y from
    // -1 (bottom) to 1 (top). False while the camera is unknown or the point is behind it.
    bool toScreen(const Vec3& p, double& nx, double& ny);
    // Living creatures but the hero, with names and hostility. Enemies the game has not placed yet (see
    // Creature::active) are left out unless `all`.
    std::vector<Creature> creatures(bool all = false);
    // Every entity of the object manager (with class names), for the dump.
    std::vector<Entity> entities();
    std::vector<GroundItem> groundItems();
    // The world list's chests, barrels, doors and mounts (trees and the like are left out).
    // `all`: everything the world list holds, whatever its class.
    std::vector<WorldObject> worldObjects(bool all = false);
    void dump(std::string& out);
}
