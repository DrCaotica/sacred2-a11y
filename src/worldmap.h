#pragma once
// The world map (M): a list of the markers the map shows (quests, traders, teleporters, enemies ...), with direction
// and distance from the hero, relative to the camera like the nearby list.
//
// Down / Up: next / previous (nearest first). Right / Left: group. Home: the nearest. End: the current one again.
// The tab bar keeps Page Up / Page Down (and Tab with Ctrl).
//
// The map's markers are elements of ingame_WorldMap.rml whose layout offset is in map points: one point is 100 world
// units (2.5 m), x east, y south (map x = world x / 100, map y = 2048 - world y / 100; checked at two places).
//
// Quests are said in three ways, always with direction and distance: one not accepted yet as its symbol alone
// ("Fragezeichen, Nebenquest"); the person an accepted quest is to be reported to with the quest's name
// ("Ausrufezeichen, Die streunende Katze"); an accepted quest's target with it as well ("Questziel, Kornkreise").
// The names are the game's own: its record of the symbol (the N of onclick="QuestIconClick(N)"), or the quest's
// title from the text table.
namespace WorldMap
{
    // Hooks the map's frame function to know the game's map manager; false when it was not found (the names of
    // quests then come from the tables alone).
    bool install();
    // Once per frame on the game's thread.
    void frame();
    // True while the map is shown: the arrows, Home, End and Enter are its.
    bool active();
    // What the keys do, for other ways in (the gamepad): next / previous marker of the group, next / previous
    // group, the current marker again, the current marker as the guide's target.
    void step(int delta);
    void switchGroup(int delta);
    void sayCurrent();
    void setTarget();
}
