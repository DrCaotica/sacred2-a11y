#pragma once
// The mod's own sounds through XAudio2 (xaudio2_9, part of Windows), beside the game's: short tones made here.
namespace Audio
{
    // The guide's ping and the arrival chord at the cue's volume 1 and the master volume 1 (the menu's volumes are
    // multiplied in by the caller: Cues::effective). With the master at 80 % they sound as they always did.
    constexpr float kPingLevel = 0.875f;
    constexpr float kArriveLevel = 1.0f;

    // The guide's ping: pan -1 (left) .. 1 (right), depth 1 (ahead) .. -1 (behind; from the rear speakers when
    // there are any and the game uses them), ratio 1 = as made (620 Hz), lower for "behind"; volume 0..1.
    void ping(float pan, float depth, float ratio, float volume);
    // Arrived: a short chord, centered; volume 0..1.
    void arrive(float volume);
}
