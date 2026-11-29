#pragma once

// The game's gamepad selection in its windows. One function of the game moves it: it is given the window's
// selectable elements and a direction, takes the element whose middle is nearest that way and marks it (:hover, with
// its tooltip). Among the items of a grid (backpack, trader, chest) that leads to steps nobody can foresee, and the
// opposite direction often does not lead back. The mod hooks that function: from an item of a grid it chooses the
// next item itself (Inventory::padStep) and marks it through the game's own selection object; where no item lies
// further, the game chooses among the window's other elements (equipment, buttons). And everywhere in the inventory
// (equipment, weapon and potion slots as well) the opposite direction right after a step leads straight back to
// where that step began. Outside the inventory everything is left to the game.
namespace PadNav
{
    // Finds and hooks the function; false when it cannot be found (the game's own steps stay).
    bool install();
}
