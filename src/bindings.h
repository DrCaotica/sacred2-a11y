#pragma once
#include <string>

// The game's key bindings, as it uses them: scripts\keybindings.txt in the game folder ("binding_combatarts =
// KEYBOARD_BUTTON_K | GAMEPAD_..."), which the options menu writes. (The key_bindings table in options.txt is not
// what the game uses: K opens the combat arts though that table says otherwise.)
namespace Bindings
{
    // Reads the file again (the player may have changed a binding in the options).
    void load();
    // The action bound to a key on its own (no combination), e.g. "binding_combatarts" for "K"; empty if none.
    // Keys by the game's names without the prefix: "K", "SPACE", "F1", "PAGE_UP".
    std::string actionOf(const std::string& key);
    // The action's name for speech, in the mod's language when known ("Kampfkünste"), else the action's id.
    std::string spoken(const std::string& action);
    // The key bound to an action on its own, by the game's name ("6", "SPACE"); empty if none.
    std::string keyOf(const std::string& action);
}
