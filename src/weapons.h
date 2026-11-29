#pragma once
#include <string>

// Switching weapons (F1-F5 or the game's switch key): the new weapon slot is said with the weapon's name ("Waffe 2:
// Aufspießer"). The name comes from the game's tooltip: the mod moves the pointer onto the slot of the HUD's weapon
// bar for a moment and puts it back.
//
// With the gamepad (L2) the mod sends no mouse events, so there is no tooltip: the name is the one last read for
// that slot in the inventory (while the slot still shows the same pictures), else a general word for the kind of
// weapon from the game's tables ("Waffe 2: Rundschild und Schwert").
namespace Weapons
{
    void frame();
    // What the inventory read for a weapon slot (0-4): the slot's pictures and the names in it.
    void remember(int slot, const std::string& pictures, const std::string& names);
}
