#pragma once
#include "world.h"

// Entering and leaving buildings: "Haus betreten" / "Haus verlassen". A building one can enter is a world object of
// the class cEntityMultiState whose type has FLAG_ISENTERABLE (scripts\shared\itemtype.txt, e.g.
// SUBFAM_MULTISTATE_HOUSE, _HOUSE_STONE, _CHURCH_STONE). The hero is inside when he stands within the type's logicBox,
// turned with the object (World::WorldObject::rot).
namespace Indoors
{
    void frame();
    // True while the hero is inside a building (after the change settled).
    bool inside();
    // True when the point lies inside one of the given objects' buildings (for other modules).
    bool insideBuilding(const World::Vec3& p, const World::WorldObject& o);
    // The building a point lies in: its world list ref + 1, 0 outside (game thread).
    uint32_t buildingOf(const World::Vec3& p, int layer);
}
