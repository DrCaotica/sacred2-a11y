#pragma once

// Updates of the mod from its GitHub releases (DrCaotica/sacred2-a11y, tag v<version>, asset Sacred2A11y-Mod.zip).
//
// At the start the mod asks GitHub on a thread of its own whether there is a newer version. Sacred 2 Remaster loads
// dinput8.dll only after it made its window, so the question comes with the first frame of the main menu (the game
// waits meanwhile); should a game load the DLL earlier, it comes before the first window (CreateWindowExW hooked,
// the answer awaited a few seconds at most). With a newer version a Windows dialog (read by the screen reader) offers:
// install, show what is new, later (and not to offer this version again). Installing downloads the zip, checks its
// SHA-256 against GitHub's, puts the files in place (the loaded DLLs are renamed to *.old first), keeps the old
// ones in Sacred2A11y\update\backup-<version> and restarts the game. Nothing of the player's (ini, names of
// weapons and skills, logs) is touched. [Update] Check=0 in the ini turns it off.
namespace Updater
{
    // DllMain: clears what the last update left, starts the check and hooks CreateWindowExW.
    void start();
    // Every frame (game thread): says "updated to ..." once after an update; shows the dialog if the game's window
    // came before the answer.
    void frame();
}
