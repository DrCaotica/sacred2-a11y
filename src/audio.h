#pragma once
// The mod's own sounds through XAudio2 (xaudio2_9, part of Windows), beside the game's: short tones made here.
namespace Audio
{
    // The guide's ping: pan -1 (left) .. 1 (right), depth 1 (ahead) .. -1 (behind; from the rear speakers when
    // there are any and the game uses them), ratio 1 = as made (620 Hz), lower for "behind"; volume 0..1.
    void ping(float pan, float depth, float ratio, float volume);
    // Arrived: a short chord, centered.
    void arrive();
}
