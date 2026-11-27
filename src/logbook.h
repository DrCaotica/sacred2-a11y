#pragma once
// The log book (L): quests, books and statistics, read as lists.
//
// Left / Right: the log book's own tabs (quests, books, statistics). Down / Up: next / previous entry: in the quests
// the chapters and the quests (a quest is opened in the game and its page read: title, difficulty, rewards, story,
// goals with their state); in the books the books (the chosen one is read); in the statistics the character's values
// and the achievements. Enter: open the entry again (a chapter shows its quests). Home / End: first / last. F6: the
// entry again. The tab bar above keeps Page Up / Page Down.
namespace Logbook
{
    void frame();
    bool active();
    bool sayCurrent();
    // What the keys do, for other ways in (the gamepad): next / previous entry, next / previous tab, Enter.
    void step(int delta);
    void switchTab(int delta);
    void activate();
}
