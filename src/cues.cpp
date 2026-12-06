#include "cues.h"
#include "speakers.h"
#include "util.h"
#include "log.h"

#include <windows.h>
#include <xaudio2.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <random>
#include <thread>
#include <unordered_map>

namespace
{
    constexpr uint32_t kRate = 48000;
    constexpr int kVoices = 32;

    // Repeat interval in ms near the hero and at the screen's edge, per kind.
    struct Pace
    {
        float nearMs, farMs;
    };
    constexpr Pace kPace[static_cast<int>(Cues::Kind::Count)] = {
        {150.0f, 1100.0f},  // enemy
        {600.0f, 1800.0f},  // NPC
        {800.0f, 2200.0f},  // container
        {800.0f, 2200.0f},  // door
        {350.0f, 1500.0f},  // guide (by the distance left)
        {1000.0f, 1000.0f}, // arrive (played once)
        {1000.0f, 1000.0f}, // junction (played once)
        {1000.0f, 1000.0f}, // bend (played once)
        {800.0f, 2000.0f},  // quest NPC (its sound, 0.6 s, is longer than NPC.wav; a repeat cuts the one playing)
        {600.0f, 1800.0f},  // companion (as an NPC)
        {1000.0f, 1000.0f}, // ready (played once)
        {150.0f, 1100.0f},  // enemy in range (as an enemy)
    };
    constexpr float kLoopFadeMs = 150.0f;   // a loop's volume moves 0 -> 1 in this long

    struct Sound
    {
        std::vector<int16_t> samples;   // mono, kRate
    };

    struct Live
    {
        Cues::Source source;
        ULONGLONG next = 0;
    };

    Sound g_sounds[static_cast<int>(Cues::Kind::Count)];
    std::wstring g_dir;
    std::atomic<float> g_volume{0.8f};     // the mod's master volume
    std::atomic<bool> g_allOn{true};        // all of the mod's sounds on
    struct Gains
    {
        std::atomic<float> v[static_cast<int>(Cues::Cue::Count)];
        std::atomic<bool> on[static_cast<int>(Cues::Cue::Count)];
        Gains()
        {
            for (auto& g : v)
            {
                g = 1.0f;
            }
            for (auto& o : on)
            {
                o = true;
            }
        }
    } g_gains;                              // each cue's volume and switch
    std::atomic<int> g_preview{-1};         // a cue to preview (Cues::Cue), -1: none

    // A cue's own volume, 0 when it or all are off.
    float switchedGain(Cues::Cue cue)
    {
        if (cue >= Cues::Cue::Count)
        {
            return g_allOn.load() ? 1.0f : 0.0f;
        }
        const int i = static_cast<int>(cue);
        return g_allOn.load() && g_gains.on[i].load() ? g_gains.v[i].load() : 0.0f;
    }

    // A cue's volume with the master's (0 when off).
    float gainOf(Cues::Cue cue)
    {
        return switchedGain(cue) * g_volume.load();
    }

    // The same, whether on or off (the glossary's preview).
    float levelOf(Cues::Cue cue)
    {
        return (cue < Cues::Cue::Count ? g_gains.v[static_cast<int>(cue)].load() : 1.0f) * g_volume.load();
    }
    std::atomic<bool> g_ready{false};
    bool g_started = false;

    std::mutex g_mutex;
    std::vector<Cues::Source> g_pending;
    bool g_hasPending = false;
    struct OneShot
    {
        Cues::Kind kind;
        float pan, distance, height;
        float ratio;        // > 0: this frequency ratio instead of the one by height
    };
    std::vector<OneShot> g_oneShots;
    constexpr size_t kMaxOneShots = 64;
    Cues::Loop g_loopTargets[Cues::kLoopSlots];

    IXAudio2* g_xaudio = nullptr;
    IXAudio2MasteringVoice* g_master = nullptr;
    IXAudio2SourceVoice* g_voices[kVoices] = {};
    UINT32 g_masterChannels = 2;
    DWORD g_masterMask = 0;
    // How the output device is used now (stereo or with the rear speakers, as the game is set); `g_layoutTurn`
    // counts its changes, so every voice is placed anew.
    Speakers::Layout g_layout;
    int g_layoutTurn = 0;

    // The loops: a voice each, playing its own copy of the loop sound (started at a different point, so two
    // directions at once don't sound as one), from the first time it is heard.
    struct LoopVoice
    {
        IXAudio2SourceVoice* voice = nullptr;
        std::vector<int16_t> samples;
        bool started = false;
        float volume = 0.0f;
        Cues::Loop applied{0.0f, -1.0f, -1.0f};
        int appliedTurn = -1;
    };
    LoopVoice g_loops[Cues::kLoopSlots];
    Sound g_loopSound;

    // The objects' loops: a pool of voices, each given to one source (by key) while it is among the nearest.
    constexpr int kObjectVoices = 10;
    constexpr float kObjectLoopGain = 0.7f;     // they sound all the time: under the cues
    struct ObjectVoice
    {
        IXAudio2SourceVoice* voice = nullptr;
        uint32_t key = 0;
        Cues::LoopKind kind = Cues::LoopKind::Count;
        bool playing = false;
        float volume = 0.0f;
        float target = 0.0f;
        float pan = 0.0f, depth = 0.0f, ratio = 1.0f;
        float appliedPan = -2.0f, appliedDepth = -2.0f, appliedRatio = -1.0f, appliedVolume = -1.0f;
        int appliedTurn = -1;
    };
    ObjectVoice g_objectVoices[kObjectVoices];
    // The glossary's preview of a loop (a part of it, faded in and out).
    IXAudio2SourceVoice* g_previewVoice = nullptr;
    std::vector<int16_t> g_previewSamples[2];
    int g_previewTurn = 0;
    Sound g_objectSounds[static_cast<int>(Cues::LoopKind::Count)];
    std::vector<Cues::LoopSource> g_objectTargets;

    // A WAV file's PCM 16-bit data as mono at kRate (stereo averaged; other rates resampled linearly).
    bool loadWav(const std::wstring& path, Sound& out)
    {
        FILE* f = _wfopen(path.c_str(), L"rb");
        if (!f)
        {
            return false;
        }
        std::vector<uint8_t> d;
        uint8_t buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        {
            d.insert(d.end(), buf, buf + n);
        }
        fclose(f);
        if (d.size() < 12 || memcmp(d.data(), "RIFF", 4) != 0 || memcmp(d.data() + 8, "WAVE", 4) != 0)
        {
            return false;
        }
        uint16_t format = 0, channels = 0, bits = 0;
        uint32_t rate = 0;
        const uint8_t* data = nullptr;
        uint32_t dataSize = 0;
        for (size_t p = 12; p + 8 <= d.size();)
        {
            const uint32_t size = *reinterpret_cast<const uint32_t*>(&d[p + 4]);
            if (p + 8 + size > d.size())
            {
                break;
            }
            if (memcmp(&d[p], "fmt ", 4) == 0 && size >= 16)
            {
                format = *reinterpret_cast<const uint16_t*>(&d[p + 8]);
                channels = *reinterpret_cast<const uint16_t*>(&d[p + 10]);
                rate = *reinterpret_cast<const uint32_t*>(&d[p + 12]);
                bits = *reinterpret_cast<const uint16_t*>(&d[p + 22]);
            }
            else if (memcmp(&d[p], "data", 4) == 0)
            {
                data = &d[p + 8];
                dataSize = size;
            }
            p += 8 + size + (size & 1);
        }
        if (format != 1 || bits != 16 || channels < 1 || channels > 2 || !rate || !data)
        {
            return false;
        }
        const size_t frames = dataSize / (2u * channels);
        const auto* s = reinterpret_cast<const int16_t*>(data);
        std::vector<float> mono(frames);
        for (size_t i = 0; i < frames; ++i)
        {
            mono[i] = channels == 2 ? (s[2 * i] + s[2 * i + 1]) * 0.5f : s[i];
        }
        const size_t outFrames = static_cast<size_t>(static_cast<double>(frames) * kRate / rate);
        out.samples.resize(outFrames);
        for (size_t i = 0; i < outFrames; ++i)
        {
            const double at = static_cast<double>(i) * rate / kRate;
            const size_t a = std::min(static_cast<size_t>(at), frames - 1), b = std::min(a + 1, frames - 1);
            const double t = at - static_cast<double>(a);
            out.samples[i] = static_cast<int16_t>(mono[a] * (1.0 - t) + mono[b] * t);
        }
        return true;
    }

    // Raises (or lowers) a sound so its loudest sample is at `peak` (0..1): the objects' files are recorded very low
    // (Gold.wav peaks at 0.04, Chest.wav at 0.12, NPC.wav at 0.34; Enemy.wav at 0.90).
    void normalize(Sound& s, float peak, const wchar_t* name)
    {
        int top = 0;
        for (int16_t v : s.samples)
        {
            top = std::max(top, std::abs(static_cast<int>(v)));
        }
        if (top < 16)
        {
            return;   // silence
        }
        const float factor = peak * 32767.0f / static_cast<float>(top);
        for (int16_t& v : s.samples)
        {
            v = static_cast<int16_t>(std::clamp(static_cast<float>(v) * factor, -32767.0f, 32767.0f));
        }
        LOG("Cues: {} peak {:.2f} -> {:.2f} (x{:.1f})", Util::utf8(name), top / 32767.0f, peak, factor);
    }

    // The enemy tone: 70 ms, 740 Hz with its octave, a quick attack and a decay; clearly not NPC.wav or Chest.wav.
    Sound enemyTone()
    {
        Sound s;
        const int n = kRate * 70 / 1000;
        s.samples.resize(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kRate;
            const double attack = std::min(1.0, t / 0.003);
            const double env = attack * std::exp(-t / 0.025);
            const double v = 0.65 * std::sin(2 * 3.14159265358979 * 740.0 * t) + 0.3 * std::sin(2 * 3.14159265358979 * 1480.0 * t);
            s.samples[static_cast<size_t>(i)] = static_cast<int16_t>(v * env * 0.55 * 32767.0);
        }
        return s;
    }

    // An enemy within the weapon's reach: two short notes, the second a fourth higher (988 and 1319 Hz, 110 ms in all);
    // higher and brighter than the enemy tone, told from it at once.
    Sound enemyInRangeTone()
    {
        Sound s;
        const int n = kRate * 110 / 1000;
        s.samples.resize(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kRate;
            const bool second = t >= 0.055;
            const double u = second ? t - 0.055 : t;
            const double f = second ? 1318.5 : 987.8;
            const double env = std::min(1.0, u / 0.003) * std::exp(-u / 0.02);
            const double v = 0.7 * std::sin(2 * 3.14159265358979 * f * u) + 0.25 * std::sin(2 * 3.14159265358979 * 2 * f * u);
            s.samples[static_cast<size_t>(i)] = static_cast<int16_t>(v * env * 0.55 * 32767.0);
        }
        return s;
    }

    // Arrival: a fifth and the octave above it, centered, 300 ms.
    Sound arriveChime()
    {
        Sound s;
        const int n = kRate * 300 / 1000;
        s.samples.resize(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kRate;
            const double env = std::min(1.0, t / 0.005) * std::exp(-t / 0.12);
            const double v = 0.4 * std::sin(2 * 3.14159265358979 * 660.0 * t) +
                0.3 * std::sin(2 * 3.14159265358979 * 990.0 * t) + 0.25 * std::sin(2 * 3.14159265358979 * 1320.0 * t);
            s.samples[static_cast<size_t>(i)] = static_cast<int16_t>(v * env * 0.6 * 32767.0);
        }
        return s;
    }

    // XAudio2 stops for good when its output device goes away (headset unplugged, another default device chosen):
    // it calls OnCriticalError, and the audio thread then builds the engine anew on the device that is there now.
    std::atomic<bool> g_lost{false};
    struct EngineWatch : IXAudio2EngineCallback
    {
        void STDMETHODCALLTYPE OnProcessingPassStart() override {}
        void STDMETHODCALLTYPE OnProcessingPassEnd() override {}
        void STDMETHODCALLTYPE OnCriticalError(HRESULT error) override
        {
            LOG("Cues: XAudio2 critical error {:x} (output device lost?)", static_cast<uint32_t>(error));
            g_lost = true;
        }
    } g_engineWatch;

    void teardownXAudio()
    {
        for (IXAudio2SourceVoice*& v : g_voices)
        {
            if (v)
            {
                v->DestroyVoice();
                v = nullptr;
            }
        }
        for (ObjectVoice& o : g_objectVoices)
        {
            if (o.voice)
            {
                o.voice->DestroyVoice();
            }
            o = ObjectVoice{};
        }
        if (g_previewVoice)
        {
            g_previewVoice->DestroyVoice();
            g_previewVoice = nullptr;
        }
        for (LoopVoice& l : g_loops)
        {
            if (l.voice)
            {
                l.voice->DestroyVoice();
            }
            l.voice = nullptr;
            l.started = false;
            l.volume = 0.0f;
            l.applied = Cues::Loop{0.0f, -1.0f, -1.0f};
            l.appliedTurn = -1;
        }
        if (g_master)
        {
            g_master->DestroyVoice();
            g_master = nullptr;
        }
        if (g_xaudio)
        {
            g_xaudio->UnregisterForCallbacks(&g_engineWatch);
            g_xaudio->Release();
            g_xaudio = nullptr;
        }
        ++g_layoutTurn;
    }

    bool initXAudio()
    {
        if (FAILED(XAudio2Create(&g_xaudio, 0, XAUDIO2_DEFAULT_PROCESSOR)))
        {
            LOG("Cues: XAudio2 not available");
            g_xaudio = nullptr;
            return false;
        }
        g_xaudio->RegisterForCallbacks(&g_engineWatch);
        if (FAILED(g_xaudio->CreateMasteringVoice(&g_master)))
        {
            LOG("Cues: XAudio2 has no output device");
            return false;
        }
        XAUDIO2_VOICE_DETAILS details{};
        g_master->GetVoiceDetails(&details);
        g_masterChannels = details.InputChannels;
        if (FAILED(g_master->GetChannelMask(&g_masterMask)))
        {
            g_masterMask = 0;
        }
        g_layout = Speakers::layout(g_masterChannels, g_masterMask);
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = 1;
        format.nSamplesPerSec = kRate;
        format.wBitsPerSample = 16;
        format.nBlockAlign = 2;
        format.nAvgBytesPerSec = kRate * 2;
        for (IXAudio2SourceVoice*& v : g_voices)
        {
            if (FAILED(g_xaudio->CreateSourceVoice(&v, &format, 0, 2.0f)))
            {
                v = nullptr;
            }
        }
        for (ObjectVoice& o : g_objectVoices)
        {
            if (FAILED(g_xaudio->CreateSourceVoice(&o.voice, &format, 0, 2.0f)))
            {
                o.voice = nullptr;
            }
        }
        if (FAILED(g_xaudio->CreateSourceVoice(&g_previewVoice, &format, 0, 2.0f)))
        {
            g_previewVoice = nullptr;
        }
        const size_t n = g_loopSound.samples.size();
        for (int i = 0; i < Cues::kLoopSlots && n; ++i)
        {
            LoopVoice& l = g_loops[i];
            if (FAILED(g_xaudio->CreateSourceVoice(&l.voice, &format, 0, 2.0f)))
            {
                l.voice = nullptr;
                continue;
            }
            // Rotated by an eighth of a loop per slot.
            const size_t shift = n * static_cast<size_t>(i) / Cues::kLoopSlots;
            l.samples.assign(g_loopSound.samples.begin() + static_cast<ptrdiff_t>(shift), g_loopSound.samples.end());
            l.samples.insert(l.samples.end(), g_loopSound.samples.begin(), g_loopSound.samples.begin() + static_cast<ptrdiff_t>(shift));
        }
        return true;
    }

    // Places a voice: `pan` -1 left .. 1 right, `depth` 1 ahead .. -1 behind (heard only with rear speakers).
    void setPlace(IXAudio2SourceVoice* voice, float pan, float depth)
    {
        float matrix[Speakers::kMaxChannels] = {};
        Speakers::gains(g_layout, pan, depth, 1.0f, matrix);
        const HRESULT hr = voice->SetOutputMatrix(g_master, 1, g_layout.channels, matrix);
        static bool said = false;
        if (FAILED(hr) && !said)
        {
            said = true;
            LOG("Cues: SetOutputMatrix failed ({:x}) with {} channels", static_cast<uint32_t>(hr), g_layout.channels);
        }
    }

    // The game's speaker setting may change while it runs (its options).
    void followSetting()
    {
        const Speakers::Layout now = Speakers::layout(g_masterChannels, g_masterMask);
        if (now.surround != g_layout.surround || now.setting != g_layout.setting)
        {
            LOG("Cues: the game's speaker setting {}: the mod's sounds in {}", now.setting,
                now.surround ? "surround (front and rear)" : "stereo");
            ++g_layoutTurn;
        }
        g_layout = now;
    }

    // The loops toward their targets (audio thread, each tick of `ms`).
    void updateLoops(const Cues::Loop (&targets)[Cues::kLoopSlots], float ms)
    {
        const float step = ms / kLoopFadeMs;
        for (int i = 0; i < Cues::kLoopSlots; ++i)
        {
            LoopVoice& l = g_loops[i];
            const Cues::Loop& t = targets[i];
            if (!l.voice)
            {
                continue;
            }
            const float target = std::clamp(t.volume, 0.0f, 1.0f);
            if (!l.started)
            {
                if (target <= 0.0f)
                {
                    continue;
                }
                XAUDIO2_BUFFER buffer{};
                buffer.AudioBytes = static_cast<UINT32>(l.samples.size() * sizeof(int16_t));
                buffer.pAudioData = reinterpret_cast<const BYTE*>(l.samples.data());
                buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
                l.voice->SetVolume(0.0f);
                if (FAILED(l.voice->SubmitSourceBuffer(&buffer)) || FAILED(l.voice->Start()))
                {
                    l.voice = nullptr;
                    continue;
                }
                l.started = true;
            }
            l.volume += std::clamp(target - l.volume, -step, step);
            // Squared: a fade that sounds even; the walls' own volume (the menu's, at first WallVolume) and the
            // master here.
            const float wall = switchedGain(Cues::Cue::Wall);
            const float volume = l.volume * l.volume * wall * wall * g_volume.load();
            if (volume != l.applied.volume)
            {
                l.voice->SetVolume(volume);
                l.applied.volume = volume;
            }
            if (t.pan != l.applied.pan || t.depth != l.applied.depth || l.appliedTurn != g_layoutTurn)
            {
                setPlace(l.voice, t.pan, t.depth);
                l.applied.pan = t.pan;
                l.applied.depth = t.depth;
                l.appliedTurn = g_layoutTurn;
            }
            if (t.ratio != l.applied.ratio)
            {
                l.voice->SetFrequencyRatio(std::clamp(t.ratio, 0.25f, 2.0f));
                l.applied.ratio = t.ratio;
            }
        }
    }

    float fadeOf(float distance)
    {
        return std::clamp(1.0f - 0.75f * distance, 0.25f, 1.0f);
    }

    // The objects' loops toward the sources (audio thread, each tick of `ms`): the nearest keep or get a voice, a
    // voice whose source left fades out and is free again once silent.
    void updateObjectLoops(const std::vector<Cues::LoopSource>& sources, float ms)
    {
        std::vector<const Cues::LoopSource*> nearest;
        for (const Cues::LoopSource& s : sources)
        {
            if (s.kind < Cues::LoopKind::Count && !g_objectSounds[static_cast<int>(s.kind)].samples.empty() &&
                gainOf(Cues::cueOf(s.kind)) > 0.0f)     // a silenced kind takes no voice
            {
                nearest.push_back(&s);
            }
        }
        std::sort(nearest.begin(), nearest.end(), [](const auto* a, const auto* b) { return a->distance < b->distance; });
        if (nearest.size() > static_cast<size_t>(kObjectVoices))
        {
            nearest.resize(kObjectVoices);
        }
        // Targets of the voices that keep their source; the rest fade out.
        std::vector<const Cues::LoopSource*> unplaced;
        for (ObjectVoice& o : g_objectVoices)
        {
            o.target = 0.0f;
        }
        for (const Cues::LoopSource* s : nearest)
        {
            bool placed = false;
            for (ObjectVoice& o : g_objectVoices)
            {
                if (o.playing && o.key == s->key && o.kind == s->kind)
                {
                    o.target = fadeOf(s->distance);
                    o.pan = s->pan;
                    o.depth = s->height;
                    o.ratio = s->height < 0.0f ? 1.0f - 0.25f * std::min(1.0f, -s->height) : 1.0f;
                    placed = true;
                    break;
                }
            }
            if (!placed)
            {
                unplaced.push_back(s);
            }
        }
        // New sources on silent voices.
        for (const Cues::LoopSource* s : unplaced)
        {
            for (ObjectVoice& o : g_objectVoices)
            {
                if (!o.voice || o.playing)
                {
                    continue;
                }
                const Sound& sound = g_objectSounds[static_cast<int>(s->kind)];
                XAUDIO2_BUFFER buffer{};
                buffer.AudioBytes = static_cast<UINT32>(sound.samples.size() * sizeof(int16_t));
                buffer.pAudioData = reinterpret_cast<const BYTE*>(sound.samples.data());
                buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
                o.voice->Stop();
                o.voice->FlushSourceBuffers();
                o.voice->SetVolume(0.0f);
                if (FAILED(o.voice->SubmitSourceBuffer(&buffer)) || FAILED(o.voice->Start()))
                {
                    break;
                }
                o.playing = true;
                o.key = s->key;
                o.kind = s->kind;
                o.volume = 0.0f;
                o.appliedVolume = -1.0f;
                o.appliedPan = -2.0f;
                o.appliedRatio = -1.0f;
                o.target = fadeOf(s->distance);
                o.pan = s->pan;
                o.depth = s->height;
                o.ratio = s->height < 0.0f ? 1.0f - 0.25f * std::min(1.0f, -s->height) : 1.0f;
                break;
            }
        }
        const float step = ms / kLoopFadeMs;
        for (ObjectVoice& o : g_objectVoices)
        {
            if (!o.voice || !o.playing)
            {
                continue;
            }
            o.volume += std::clamp(o.target - o.volume, -step, step);
            if (o.volume <= 0.0f && o.target <= 0.0f)
            {
                o.voice->Stop();
                o.voice->FlushSourceBuffers();
                o.playing = false;
                o.key = 0;
                continue;
            }
            const float volume = o.volume * kObjectLoopGain * gainOf(Cues::cueOf(o.kind));
            if (volume != o.appliedVolume)
            {
                o.voice->SetVolume(volume);
                o.appliedVolume = volume;
            }
            if (o.pan != o.appliedPan || o.depth != o.appliedDepth || o.appliedTurn != g_layoutTurn)
            {
                setPlace(o.voice, o.pan, o.depth);
                o.appliedPan = o.pan;
                o.appliedDepth = o.depth;
                o.appliedTurn = g_layoutTurn;
            }
            if (o.ratio != o.appliedRatio)
            {
                o.voice->SetFrequencyRatio(std::clamp(o.ratio, 0.25f, 2.0f));
                o.appliedRatio = o.ratio;
            }
        }
    }

    // Plays `kind` on a free voice: panned (constant power), its volume by distance, lower below the hero (or at
    // `ratio`, if above 0). `preview`: at the cue's volume even when it is off (the glossary).
    void playNow(Cues::Kind kind, float pan, float distance, float height, float ratio = 0.0f, bool preview = false)
    {
        const Sound& sound = g_sounds[static_cast<int>(kind)];
        const float cueGain = preview ? levelOf(Cues::cueOf(kind)) : gainOf(Cues::cueOf(kind));
        if (sound.samples.empty() || cueGain <= 0.0f)
        {
            return;
        }
        IXAudio2SourceVoice* voice = nullptr;
        for (IXAudio2SourceVoice* v : g_voices)
        {
            XAUDIO2_VOICE_STATE state{};
            if (v)
            {
                v->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
                if (state.BuffersQueued == 0)
                {
                    voice = v;
                    break;
                }
            }
        }
        if (!voice)
        {
            return;     // all voices busy: the nearest were played first
        }
        setPlace(voice, pan, height);   // below the hero on the screen is behind
        // The guide stays loud however far its target: its pace tells the distance.
        // Chest.wav and NPC-Quest.wav play as recorded (the player's wish): Chest.wav peaks at a third of NPC.wav and
        // is raised to its level here, as it always was. A chest also fades less with distance.
        const bool container = kind == Cues::Kind::Container;
        const float fade = kind == Cues::Kind::Guide ? 1.0f
            : container ? std::clamp(1.0f - 0.5f * distance, 0.5f, 1.0f)
                        : std::clamp(1.0f - 0.75f * distance, 0.25f, 1.0f);
        const float gain = fade * (container ? 2.9f : 1.0f) * cueGain;   // the other objects' files: see normalize
        voice->SetVolume(gain);
        voice->SetFrequencyRatio(ratio > 0.0f ? std::clamp(ratio, 0.25f, 2.0f)
                : height < 0.0f    ? 1.0f - 0.25f * std::min(1.0f, -height)
                                   : 1.0f);
        XAUDIO2_BUFFER buffer{};
        buffer.AudioBytes = static_cast<UINT32>(sound.samples.size() * sizeof(int16_t));
        buffer.pAudioData = reinterpret_cast<const BYTE*>(sound.samples.data());
        buffer.Flags = XAUDIO2_END_OF_STREAM;
        voice->Stop();
        voice->FlushSourceBuffers();
        if (SUCCEEDED(voice->SubmitSourceBuffer(&buffer)))
        {
            voice->Start();
        }
    }

    // A cue for the glossary (audio thread): a cue sound once, a loop's first 1.5 s faded in and out, centered.
    void previewNow(Cues::Cue cue)
    {
        using C = Cues::Cue;
        using K = Cues::Kind;
        using L = Cues::LoopKind;
        struct OneShotCue
        {
            C cue;
            K kind;
            float ratio;
        };
        constexpr OneShotCue oneShots[] = {{C::Enemy, K::Enemy, 1.0f}, {C::Npc, K::Npc, 1.0f}, {C::QuestNpc, K::QuestNpc, 1.0f},
            {C::Companion, K::Companion, 1.0f}, {C::Container, K::Container, 1.0f}, {C::Door, K::Door, 1.0f},
            {C::Guide, K::Guide, 1.0f}, {C::Arrive, K::Arrive, 1.0f}, {C::Ready, K::Ready, 1.5f},
            {C::Junction, K::Junction, 1.0f}, {C::Bend, K::Bend, 1.0f}, {C::EnemyInRange, K::EnemyInRange, 1.0f}};
        for (const OneShotCue& o : oneShots)
        {
            if (o.cue == cue)
            {
                playNow(o.kind, 0.0f, 0.0f, 0.0f, o.ratio, true);
                return;
            }
        }
        const Sound* sound = nullptr;
        float volume = 0.0f;
        if (cue == C::Wall)
        {
            sound = &g_loopSound;
            const float wall = g_gains.v[static_cast<int>(C::Wall)].load();
            volume = wall * wall * g_volume.load();
        }
        else
        {
            constexpr std::pair<C, L> loops[] = {{C::Gold, L::Gold}, {C::Potion, L::Potion}, {C::ItemNormal, L::ItemNormal},
                {C::ItemMagic, L::ItemMagic}, {C::ItemRare, L::ItemRare}, {C::ItemLegendary, L::ItemLegendary},
                {C::Portal, L::Portal}, {C::Soulstone, L::Soulstone}};
            for (const auto& [c, l] : loops)
            {
                if (c == cue)
                {
                    sound = &g_objectSounds[static_cast<int>(l)];
                    volume = kObjectLoopGain * levelOf(cue);
                }
            }
        }
        if (!sound || sound->samples.empty() || !g_previewVoice || volume <= 0.0f)
        {
            return;
        }
        const size_t n = std::min<size_t>(sound->samples.size(), kRate * 3 / 2);
        const size_t fade = kRate / 10;
        // Two buffers in turn: the one just flushed may still be read by XAudio2 for a moment.
        g_previewTurn ^= 1;
        std::vector<int16_t>& samples = g_previewSamples[g_previewTurn];
        samples.assign(sound->samples.begin(), sound->samples.begin() + static_cast<ptrdiff_t>(n));
        for (size_t i = 0; i < n; ++i)
        {
            const float f = std::min({1.0f, static_cast<float>(i) / fade, static_cast<float>(n - 1 - i) / fade});
            samples[i] = static_cast<int16_t>(samples[i] * f);
        }
        g_previewVoice->Stop();
        g_previewVoice->FlushSourceBuffers();
        setPlace(g_previewVoice, 0.0f, 0.0f);
        g_previewVoice->SetVolume(volume);
        XAUDIO2_BUFFER buffer{};
        buffer.AudioBytes = static_cast<UINT32>(n * sizeof(int16_t));
        buffer.pAudioData = reinterpret_cast<const BYTE*>(samples.data());
        buffer.Flags = XAUDIO2_END_OF_STREAM;
        if (SUCCEEDED(g_previewVoice->SubmitSourceBuffer(&buffer)))
        {
            g_previewVoice->Start();
        }
    }

    ULONGLONG interval(const Cues::Source& s)
    {
        const Pace& pace = kPace[static_cast<int>(s.kind)];
        const float d = std::clamp(s.distance, 0.0f, 1.0f);
        return static_cast<ULONGLONG>(pace.nearMs + (pace.farMs - pace.nearMs) * d);
    }

    void run()
    {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        g_sounds[static_cast<int>(Cues::Kind::Enemy)] = enemyTone();
        g_sounds[static_cast<int>(Cues::Kind::Arrive)] = arriveChime();
        g_sounds[static_cast<int>(Cues::Kind::EnemyInRange)] = enemyInRangeTone();
        const struct
        {
            Cues::Kind kind;
            const wchar_t* file;
        } files[] = {{Cues::Kind::Npc, L"\\Objects\\NPC.wav"}, {Cues::Kind::QuestNpc, L"\\Objects\\NPC-Quest.wav"},
            {Cues::Kind::Container, L"\\Objects\\Chest.wav"},
            {Cues::Kind::Door, L"\\Objects\\Door.wav"},
            {Cues::Kind::Guide, L"\\Nav\\Nav3.wav"}, {Cues::Kind::Junction, L"\\Nav\\Nav1.wav"},
            {Cues::Kind::Bend, L"\\Nav\\Nav2.wav"}};
        for (const auto& f : files)
        {
            const bool ok = loadWav(g_dir + f.file, g_sounds[static_cast<int>(f.kind)]);
            LOG("Cues: sound {} {}", Util::utf8(g_dir + f.file), ok ? "loaded" : "NOT loaded");
            // People and doors as loud as the enemy's sound; the chest, the quest giver and the guide's own (Nav)
            // stay as they are recorded.
            if (ok && (f.kind == Cues::Kind::Npc || f.kind == Cues::Kind::Door))
            {
                normalize(g_sounds[static_cast<int>(f.kind)], 0.9f, f.file);
            }
        }
        {
            // The player's own enemy sound, when there is one; else the tone made here.
            Sound enemy;
            if (loadWav(g_dir + L"\\Objects\\Enemy.wav", enemy))
            {
                g_sounds[static_cast<int>(Cues::Kind::Enemy)] = std::move(enemy);
            }
            // The same for the enemy within reach.
            Sound inRange;
            if (loadWav(g_dir + L"\\Objects\\Enemy_InRange.wav", inRange))
            {
                g_sounds[static_cast<int>(Cues::Kind::EnemyInRange)] = std::move(inRange);
            }
        }
        g_sounds[static_cast<int>(Cues::Kind::Companion)] = g_sounds[static_cast<int>(Cues::Kind::Npc)];
        g_sounds[static_cast<int>(Cues::Kind::Ready)] = g_sounds[static_cast<int>(Cues::Kind::Arrive)];
        {
            const struct
            {
                Cues::LoopKind kind;
                const wchar_t* file;
            } loops[] = {{Cues::LoopKind::Gold, L"\\Objects\\Gold.wav"}, {Cues::LoopKind::Potion, L"\\Objects\\Potion_loop.wav"},
                {Cues::LoopKind::ItemNormal, L"\\Objects\\Item_Loop_Normal.wav"},
                {Cues::LoopKind::ItemMagic, L"\\Objects\\Item_Loop_Magic.wav"},
                {Cues::LoopKind::ItemRare, L"\\Objects\\Item_Loop_Rare.wav"},
                {Cues::LoopKind::ItemLegendary, L"\\Objects\\Item_Loop_Legendary.wav"},
                {Cues::LoopKind::Portal, L"\\Portals\\Portal.wav"}, {Cues::LoopKind::Soulstone, L"\\Objects\\Soulstone.wav"}};
            for (const auto& f : loops)
            {
                const bool ok = loadWav(g_dir + f.file, g_objectSounds[static_cast<int>(f.kind)]);
                LOG("Cues: sound {} {}", Util::utf8(g_dir + f.file), ok ? "loaded" : "NOT loaded");
                if (ok)
                {
                    normalize(g_objectSounds[static_cast<int>(f.kind)], 0.4f, f.file);   // they sound all the time: under the cues
                }
            }
        }
        {
            const bool ok = loadWav(g_dir + L"\\Nav\\Wall.wav", g_loopSound);
            LOG("Cues: sound {} {}", Util::utf8(g_dir + L"\\Nav\\Wall.wav"), ok ? "loaded" : "NOT loaded");
        }
        if (!initXAudio())
        {
            return;
        }
        g_ready = true;
        LOG("Cues: audio XAudio2 ready ({} channels, mask {:x}); the game's speaker setting {}: the mod's sounds in {}",
            g_masterChannels, static_cast<uint32_t>(g_masterMask), g_layout.setting,
            g_layout.surround ? "surround (front and rear)" : "stereo");
        std::unordered_map<uint32_t, Live> live;
        std::mt19937 random(GetTickCount());
        ULONGLONG lastTick = GetTickCount64();
        for (;;)
        {
            if (g_lost.exchange(false))
            {
                teardownXAudio();
                // Wait for a device (none while the headset is unplugged and nothing else is there).
                while (!initXAudio())
                {
                    teardownXAudio();
                    Sleep(2000);
                }
                LOG("Cues: audio rebuilt on the device there now ({} channels)", g_masterChannels);
            }
            std::vector<OneShot> oneShots;
            Cues::Loop loops[Cues::kLoopSlots];
            std::vector<Cues::LoopSource> objectLoops;
            {
                std::scoped_lock lock(g_mutex);
                std::copy(std::begin(g_loopTargets), std::end(g_loopTargets), std::begin(loops));
                objectLoops = g_objectTargets;
                if (g_hasPending)
                {
                    g_hasPending = false;
                    const ULONGLONG now = GetTickCount64();
                    std::unordered_map<uint32_t, Live> next;
                    for (const Cues::Source& s : g_pending)
                    {
                        Live l;
                        l.source = s;
                        if (const auto it = live.find(s.key); it != live.end() && it->second.source.kind == s.kind)
                        {
                            l.next = it->second.next;
                        }
                        else if (it != live.end() && s.kind == Cues::Kind::EnemyInRange)
                        {
                            l.next = now;   // an enemy just came into reach: heard at once
                        }
                        else
                        {
                            l.next = now + random() % std::max<ULONGLONG>(1, interval(s));
                        }
                        next.emplace(s.key, l);
                    }
                    live.swap(next);
                }
                oneShots.swap(g_oneShots);
            }
            followSetting();
            for (const OneShot& o : oneShots)
            {
                playNow(o.kind, o.pan, o.distance, o.height, o.ratio);
            }
            if (const int cue = g_preview.exchange(-1); cue >= 0)
            {
                previewNow(static_cast<Cues::Cue>(cue));
            }
            {
                const ULONGLONG tick = GetTickCount64();
                updateLoops(loops, static_cast<float>(std::min<ULONGLONG>(tick - lastTick, 100)));
                updateObjectLoops(objectLoops, static_cast<float>(std::min<ULONGLONG>(tick - lastTick, 100)));
                lastTick = tick;
            }
            // Due sources, nearest first (they get the free voices).
            const ULONGLONG now = GetTickCount64();
            std::vector<Live*> due;
            for (auto& [key, l] : live)
            {
                if (now >= l.next)
                {
                    due.push_back(&l);
                }
            }
            // The guide first, then the nearest.
            std::sort(due.begin(), due.end(), [](const Live* a, const Live* b) {
                const bool ga = a->source.kind == Cues::Kind::Guide, gb = b->source.kind == Cues::Kind::Guide;
                return ga != gb ? ga : a->source.distance < b->source.distance;
            });
            for (Live* l : due)
            {
                playNow(l->source.kind, l->source.pan, l->source.distance, l->source.height);
                l->next = now + interval(l->source);
            }
            Sleep(10);
        }
    }
}

void Cues::start(const std::wstring& dir, float volume)
{
    if (g_started)
    {
        return;
    }
    g_started = true;
    g_dir = dir;
    g_volume = std::clamp(volume, 0.0f, 1.0f);
    std::thread(run).detach();
}

void Cues::setSources(std::vector<Source> sources)
{
    std::scoped_lock lock(g_mutex);
    g_pending = std::move(sources);
    g_hasPending = true;
}

void Cues::play(Kind kind, float pan, float distance, float height)
{
    std::scoped_lock lock(g_mutex);
    if (g_oneShots.size() >= kMaxOneShots)   // no audio thread draining them (no device): do not pile up
    {
        return;
    }
    g_oneShots.push_back({kind, pan, distance, height, 0.0f});
}

void Cues::playPitched(Kind kind, float pan, float ratio)
{
    std::scoped_lock lock(g_mutex);
    if (g_oneShots.size() >= kMaxOneShots)   // no audio thread draining them (no device): do not pile up
    {
        return;
    }
    g_oneShots.push_back({kind, pan, 0.0f, 0.0f, ratio});
}

void Cues::setLoops(const Loop (&loops)[kLoopSlots])
{
    std::scoped_lock lock(g_mutex);
    std::copy(std::begin(loops), std::end(loops), std::begin(g_loopTargets));
}

void Cues::setObjectLoops(std::vector<LoopSource> sources)
{
    std::scoped_lock lock(g_mutex);
    g_objectTargets = std::move(sources);
}

bool Cues::ready()
{
    return g_ready.load();
}

Cues::Cue Cues::cueOf(Kind kind)
{
    switch (kind)
    {
    case Kind::Enemy: return Cue::Enemy;
    case Kind::Npc: return Cue::Npc;
    case Kind::QuestNpc: return Cue::QuestNpc;
    case Kind::Companion: return Cue::Companion;
    case Kind::Container: return Cue::Container;
    case Kind::Door: return Cue::Door;
    case Kind::Guide: return Cue::Guide;
    case Kind::Arrive: return Cue::Arrive;
    case Kind::Ready: return Cue::Ready;
    case Kind::Junction: return Cue::Junction;
    case Kind::Bend: return Cue::Bend;
    case Kind::EnemyInRange: return Cue::EnemyInRange;
    default: return Cue::Count;
    }
}

Cues::Cue Cues::cueOf(LoopKind kind)
{
    switch (kind)
    {
    case LoopKind::Gold: return Cue::Gold;
    case LoopKind::Potion: return Cue::Potion;
    case LoopKind::ItemNormal: return Cue::ItemNormal;
    case LoopKind::ItemMagic: return Cue::ItemMagic;
    case LoopKind::ItemRare: return Cue::ItemRare;
    case LoopKind::ItemLegendary: return Cue::ItemLegendary;
    case LoopKind::Portal: return Cue::Portal;
    case LoopKind::Soulstone: return Cue::Soulstone;
    default: return Cue::Count;
    }
}

const wchar_t* Cues::cueKey(Cue cue)
{
    constexpr const wchar_t* keys[] = {L"Enemy", L"Npc", L"QuestNpc", L"Companion", L"Container", L"Door", L"Guide", L"Arrive",
        L"Ready", L"Junction", L"Bend", L"Wall", L"Gold", L"Potion", L"ItemNormal", L"ItemMagic", L"ItemRare", L"ItemLegendary",
        L"Portal", L"EnemyInRange", L"Soulstone"};
    static_assert(std::size(keys) == static_cast<size_t>(Cue::Count));
    return cue < Cue::Count ? keys[static_cast<int>(cue)] : L"";
}

void Cues::setMaster(float volume)
{
    g_volume = std::clamp(volume, 0.0f, 1.0f);
}

float Cues::master()
{
    return g_volume.load();
}

void Cues::setGain(Cue cue, float volume)
{
    if (cue < Cue::Count)
    {
        g_gains.v[static_cast<int>(cue)] = std::clamp(volume, 0.0f, 2.0f);
    }
}

float Cues::gain(Cue cue)
{
    return cue < Cue::Count ? g_gains.v[static_cast<int>(cue)].load() : 0.0f;
}

void Cues::setAllOn(bool on)
{
    g_allOn = on;
}

bool Cues::allOn()
{
    return g_allOn.load();
}

void Cues::setEnabled(Cue cue, bool on)
{
    if (cue < Cue::Count)
    {
        g_gains.on[static_cast<int>(cue)] = on;
    }
}

bool Cues::enabled(Cue cue)
{
    return cue < Cue::Count && g_gains.on[static_cast<int>(cue)].load();
}

float Cues::effective(Cue cue)
{
    return gainOf(cue);
}

void Cues::preview(Cue cue)
{
    if (cue < Cue::Count)
    {
        g_preview = static_cast<int>(cue);
    }
}
