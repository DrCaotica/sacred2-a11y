#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Positional cues through XAudio2 (Windows' own, xaudio2_9.dll), on a thread of its own: each source repeats its
// sound, faster the nearer it is, panned to its side, quieter with distance and lower when it lies below the hero
// (behind, on the screen). With rear speakers and the game set to use them (Speakers), what is behind also comes
// from behind. Independent of the game's own sound.
namespace Cues
{
    enum class Kind : uint8_t
    {
        Enemy,      // a tone made here
        Npc,        // NPC.wav
        Container,  // Chest.wav
        Door,       // Door.wav
        Guide,      // Nav\Nav3.wav: the pinned target
        Arrive,     // a chime made here: the pinned target reached
        Junction,   // Nav\Nav1.wav: a way branches off
        Bend,       // Nav\Nav2.wav: the way turns
        QuestNpc,   // NPC-Quest.wav: an NPC the game marks with a quest sign (see WorldSounds' npcMarker)
        Companion,  // NPC.wav again: a companion (a volume of its own)
        Ready,      // the arrival chime again: a combat art recharged (played a fifth up)
        EnemyInRange, // two rising notes made here (or Objects\Enemy_InRange.wav): an enemy the hero's ranged weapon reaches
        Count,
    };

    // Continuous sounds (Nav\Wall.wav, looped): one per slot, faded to its volume. The walls around the hero, a
    // slot per direction.
    constexpr int kLoopSlots = 8;
    struct Loop
    {
        float pan = 0.0f;       // -1 left .. 1 right
        float volume = 0.0f;    // 0 silent .. 1
        float ratio = 1.0f;     // frequency ratio (0.5: an octave lower)
        float depth = 1.0f;     // 1 ahead .. -1 behind (heard as such only with rear speakers)
    };
    void setLoops(const Loop (&loops)[kLoopSlots]);

    // Things that sound all the time while they are on the screen (looped samples): items on the ground, portals.
    enum class LoopKind : uint8_t
    {
        Gold,           // Objects\Gold.wav
        Potion,         // Objects\Potion_loop.wav
        ItemNormal,     // Objects\Item_Loop_Normal.wav: a white name
        ItemMagic,      // Objects\Item_Loop_Magic.wav: blue
        ItemRare,       // Objects\Item_Loop_Rare.wav: yellow
        ItemLegendary,  // Objects\Item_Loop_Legendary.wav: orange (unique) or green (set)
        Portal,         // Portals\Portal.wav: a portal stone
        Soulstone,      // Objects\Soulstone.wav: a soul stone (resurrection monolith), activated or not
        Count,
    };
    struct LoopSource
    {
        uint32_t key;       // stable while it exists (the object id)
        LoopKind kind;
        float pan;          // -1 left .. 1 right
        float height;       // -1 below .. 1 above the hero (on the screen)
        float distance;     // 0 at the hero .. about 1 at the screen's edge
    };
    // The looped sources now (presenting thread): the nearest get a voice each, faded in; the others fade out.
    void setObjectLoops(std::vector<LoopSource> sources);

    struct Source
    {
        uint32_t key;       // stable while the source exists (the object id)
        Kind kind;
        float pan;          // -1 left .. 1 right
        float height;       // -1 below .. 1 above the hero (on the screen)
        float distance;     // 0 at the hero .. about 1 at the screen's edge
    };

    // Loads the sounds from `dir` (Objects\NPC.wav, Objects\Chest.wav) and starts the thread; XAudio2 itself starts
    // on that thread. `volume` 0..1.
    void start(const std::wstring& dir, float volume);

    // The sources now (presenting thread): new ones start after a random part of their interval, missing ones stop.
    void setSources(std::vector<Source> sources);

    // A short sound right away, centered (e.g. a test or confirmation); `kind` picks which.
    void play(Kind kind, float pan = 0.0f, float distance = 0.0f, float height = 0.0f);
    // The same at a given frequency ratio (1: as recorded).
    void playPitched(Kind kind, float pan, float ratio);

    bool ready();

    // Every sound the mod makes, each with a volume of its own (the mod menu's sound glossary).
    enum class Cue : uint8_t
    {
        Enemy, Npc, QuestNpc, Companion, Container, Door,
        Guide, Arrive, Ready, Junction, Bend, Wall,
        Gold, Potion, ItemNormal, ItemMagic, ItemRare, ItemLegendary, Portal, EnemyInRange, Soulstone,
        Count,
    };
    Cue cueOf(Kind kind);
    Cue cueOf(LoopKind kind);
    // The ini key of a cue ([A11y.Volumes]), e.g. "QuestNpc".
    const wchar_t* cueKey(Cue cue);

    // The mod's own volume, all its sounds (0..1; the game's sound is not touched). Takes effect at once.
    void setMaster(float volume);
    float master();
    // All of the mod's sounds on or off (the menu's first switch); each cue keeps its own setting.
    void setAllOn(bool on);
    bool allOn();
    // A cue's volume (0..2, 1 as it is, 0: silent), times the master. Takes effect at once.
    void setGain(Cue cue, float volume);
    float gain(Cue cue);
    // A cue on or off (its volume is kept).
    void setEnabled(Cue cue, bool on);
    bool enabled(Cue cue);
    // What a cue sounds at now: master x its volume, 0 when it or all are off. For the sounds made elsewhere
    // (Audio: the guide's tone, the arrival chord).
    float effective(Cue cue);

    // The cue once, centered, at its volume (also when it is off: the glossary lets it be heard; a loop: its first
    // 1.5 s, faded in and out). Not for Guide and Arrive (Audio plays those).
    void preview(Cue cue);
}
