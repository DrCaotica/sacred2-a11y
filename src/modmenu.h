#pragma once
#include "cues.h"

#include <string>

namespace Rml
{
    class Element;
}

// The menu "Barrierefreiheit": a fifth category in the game's options (main menu and pause menu), beside Grafik,
// Gameplay, Sound and Steuerung. It switches all of the mod's sounds and each one on and off and sets the mod's
// overall volume and each sound's own; every sound's row says what the sound means (the glossary), Enter plays it.
// The settings are kept in Sacred2A11y.ini, [A11y.Volumes], as soon as they change.
//
// The game's documents are changed while they are shown (RmlUi, exported functions only): a button in
// #settings-buttons of mainMenu_main / ingame_Options and a panel #options-panel-a11y in shared_gameSettings, built
// with the game's own classes (option-container, button-previous, value-label, button-next), so Menu reads it like
// the game's own rows. docs/Welt.md "Menü Barrierefreiheit".
namespace ModMenu
{
    // Reads the settings from the ini into Cues (once Cues has started). Until then the menu is not shown.
    void load();
    // Once per frame on the game's thread: puts the button and the panel into the game's documents when they are
    // missing (the game builds its documents anew) and keeps the panel shown or hidden.
    void frame();

    // A cue on or off, kept in the ini (also for the key V: the walls).
    void setEnabled(Cues::Cue cue, bool on);

    // The gamepad in the settings (L2 / R2): shows the previous or next category, Barrierefreiheit among them,
    // through its button. Returns the category's name ("" when the settings are not shown).
    std::string switchCategory(int delta);
    // The gamepad's Circle in the settings: "Zurück" (as the game's Circle does, but at once: after a category
    // was shown the game's first Circle only went back to its hidden category buttons). False: not found.
    bool exitSettings();

    // What a row of the panel means (the glossary), "" for other elements; said after the row.
    std::string glossary(Rml::Element* e);
    // Enter on a sound's row: plays the sound and returns true; false for every other element.
    bool preview(Rml::Element* e);
}
