#pragma once
// J and N, only where the game leaves them free (keybindings.txt), not while typing.
//   In the game's windows: J = left mouse button, N = right mouse button, where the pointer is.
//   In the world: J = the gamepad's Cross - the game's own code and choice of target (CrossKey); held as long as
//   the key is held. Shift+J = the mod's own order to the hero: the entry chosen in the nearby list, however far
//   (Order; a mouse click where there is no order). N = right mouse button on the mod's target (the combat art).
//   Without CrossKey ([World] CrossKey=0, or the game's code was not found) J alone is the mod's own order.
namespace Clicks
{
    // Once per frame on the game's thread.
    void frame();
}
