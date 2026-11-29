#pragma once
#include <string>

namespace Rml { class Context; class Element; class ElementDocument; }

// Menus: a cursor over the controls of the topmost menu document, moved with the keyboard (arrows; W/A/S/D outside
// the game world), and following the game's own focus (gamepad, mouse). Says each control with its role, state,
// value and position, the screen's name when a new one opens, and texts that change on it (descriptions).
namespace Menu
{
    // Once per frame on the game's thread.
    void frame();
    // F12: the control under the cursor again. Shift+F12: everything on the screen.
    void sayCurrent();
    void sayScreen();
    // True when a menu document is active (the mod's keys belong to it).
    bool active();
    // True while letters belong to the game: typing in a text field, or a key binding waiting for its new key.
    bool typing();
    // A key the game passes to RmlUi: the mod takes the directions while a menu is shown (true: not RmlUi's).
    bool takeGameKey(int key);
    // The mod's name for a control that only shows a picture, by its id ("" when it has none).
    std::string controlName(const std::string& id);
}
