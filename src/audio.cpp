#include "audio.h"
#include "speakers.h"
#include "log.h"

#include <windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>

namespace
{
    constexpr int kRate = 48000;

    IXAudio2* g_engine = nullptr;
    IXAudio2MasteringVoice* g_master = nullptr;
    UINT32 g_channels = 2;
    DWORD g_mask = 0;
    bool g_failed = false;

    // A few voices used in turn: a ping still sounding is not cut by the next one.
    constexpr int kVoices = 4;
    IXAudio2SourceVoice* g_voices[kVoices] = {};
    int g_next = 0;

    std::vector<int16_t> g_ping;
    std::vector<int16_t> g_chord;

    // A sine (or several) with a short attack and an exponential decay.
    std::vector<int16_t> tone(std::initializer_list<double> freqs, double seconds, double decay)
    {
        const size_t n = static_cast<size_t>(seconds * kRate);
        std::vector<int16_t> out(n);
        const double pi2 = 6.283185307179586;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / kRate;
            double v = 0;
            for (double f : freqs)
            {
                v += std::sin(pi2 * f * t);
            }
            v /= static_cast<double>(freqs.size());
            const double attack = std::min(1.0, t / 0.005);
            const double release = std::min(1.0, (seconds - t) / 0.01);
            v *= attack * release * std::exp(-t * decay);
            out[i] = static_cast<int16_t>(v * 0.6 * 32767);
        }
        return out;
    }

    bool init()
    {
        if (g_engine || g_failed)
        {
            return g_engine != nullptr;
        }
        g_failed = true;
        if (FAILED(XAudio2Create(&g_engine, 0, XAUDIO2_DEFAULT_PROCESSOR)))
        {
            LOG("Audio: XAudio2Create failed");
            g_engine = nullptr;
            return false;
        }
        if (FAILED(g_engine->CreateMasteringVoice(&g_master)))
        {
            LOG("Audio: no mastering voice");
            return false;
        }
        XAUDIO2_VOICE_DETAILS d{};
        g_master->GetVoiceDetails(&d);
        g_channels = d.InputChannels;
        if (FAILED(g_master->GetChannelMask(&g_mask)))
        {
            g_mask = 0;
        }
        WAVEFORMATEX wf{};
        wf.wFormatTag = WAVE_FORMAT_PCM;
        wf.nChannels = 1;
        wf.nSamplesPerSec = kRate;
        wf.wBitsPerSample = 16;
        wf.nBlockAlign = 2;
        wf.nAvgBytesPerSec = kRate * 2;
        for (IXAudio2SourceVoice*& v : g_voices)
        {
            if (FAILED(g_engine->CreateSourceVoice(&v, &wf, 0, 4.0f)))
            {
                LOG("Audio: no source voice");
                return false;
            }
        }
        g_ping = tone({620.0}, 0.08, 18.0);
        g_chord = tone({660.0, 990.0, 1320.0}, 0.45, 6.0);
        g_failed = false;
        LOG("Audio: XAudio2 ready, {} channels", g_channels);
        return true;
    }

    void play(const std::vector<int16_t>& samples, float pan, float depth, float ratio, float volume)
    {
        if (!init())
        {
            return;
        }
        IXAudio2SourceVoice* v = g_voices[g_next];
        g_next = (g_next + 1) % kVoices;
        v->Stop();
        v->FlushSourceBuffers();
        // Stereo, or with the rear speakers when the device has them and the game is set to use them.
        const Speakers::Layout layout = Speakers::layout(g_channels, g_mask);
        float matrix[Speakers::kMaxChannels] = {};
        Speakers::gains(layout, pan, depth, volume, matrix);
        v->SetOutputMatrix(g_master, 1, layout.channels, matrix);
        v->SetFrequencyRatio(std::clamp(ratio, 0.25f, 4.0f));
        XAUDIO2_BUFFER b{};
        b.AudioBytes = static_cast<UINT32>(samples.size() * sizeof(int16_t));
        b.pAudioData = reinterpret_cast<const BYTE*>(samples.data());
        b.Flags = XAUDIO2_END_OF_STREAM;
        v->SubmitSourceBuffer(&b);
        v->Start();
    }
}

void Audio::ping(float pan, float depth, float ratio, float volume)
{
    play(g_ping, pan, depth, ratio, volume);
}

void Audio::arrive()
{
    if (init())
    {
        play(g_chord, 0.0f, 0.0f, 1.0f, 0.8f);
    }
}
