#pragma once
// J = left mouse button, N = right mouse button, held as long as the key is held: in the game world (attack,
// interact, combat art) and in the game's windows. Only where the game leaves J/N free (keybindings.txt), not while
// typing.
namespace Clicks
{
    // Once per frame on the game's thread.
    void frame();
}
