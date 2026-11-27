#include "speakers.h"
#include "log.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <fstream>
#include <mutex>
#include <string>

namespace
{
    constexpr uint32_t kFrontLeft = 0x1, kFrontRight = 0x2, kBackLeft = 0x10, kBackRight = 0x20, kSideLeft = 0x200,
        kSideRight = 0x400;

    std::mutex g_mutex;
    std::wstring g_path;
    FILETIME g_written{};
    ULONGLONG g_checked = 0;
    std::atomic<int> g_setting{-2};   // -2: not read yet

    std::wstring optionsPath()
    {
        PWSTR dir = nullptr;
        std::wstring out;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &dir)) && dir)
        {
            out = std::wstring(dir) + L"\\Sacred2Remaster\\options.txt";
        }
        CoTaskMemFree(dir);
        return out;
    }

    // "speakers = 3," in the sound table.
    int readSetting(const std::wstring& path)
    {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
        {
            const size_t at = line.find_first_not_of(" \t");
            if (at == std::string::npos || line.compare(at, 8, "speakers") != 0)
            {
                continue;
            }
            size_t p = at + 8;
            while (p < line.size() && (line[p] == ' ' || line[p] == '\t'))
            {
                ++p;
            }
            if (p >= line.size() || line[p] != '=')
            {
                continue;   // another key that starts the same
            }
            ++p;
            while (p < line.size() && (line[p] == ' ' || line[p] == '\t'))
            {
                ++p;
            }
            if (p < line.size() && line[p] >= '0' && line[p] <= '9')
            {
                return std::clamp(std::atoi(line.c_str() + p), 0, 6);
            }
        }
        return -1;
    }

    int indexOf(uint32_t mask, uint32_t bit)
    {
        if (!(mask & bit))
        {
            return -1;
        }
        int n = 0;
        for (uint32_t b = 1; b < bit; b <<= 1)
        {
            n += (mask & b) ? 1 : 0;
        }
        return n;
    }
}

int Speakers::gameSetting()
{
    const ULONGLONG now = GetTickCount64();
    std::scoped_lock lock(g_mutex);
    if (g_setting.load() != -2 && now - g_checked < 2000)
    {
        return g_setting.load();
    }
    g_checked = now;
    if (g_path.empty())
    {
        g_path = optionsPath();
    }
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (g_path.empty() || !GetFileAttributesExW(g_path.c_str(), GetFileExInfoStandard, &data))
    {
        if (g_setting.load() == -2)
        {
            LOG("Speakers: the game's options.txt is not readable; taken as the system's setting");
            g_setting = -1;
        }
        return g_setting.load();
    }
    if (g_setting.load() == -2 || CompareFileTime(&data.ftLastWriteTime, &g_written) != 0)
    {
        g_written = data.ftLastWriteTime;
        const int setting = readSetting(g_path);
        if (setting != g_setting.load())
        {
            static const char* const names[] = {"the system's", "stereo", "4 speakers", "6 speakers (5.1)", "7 speakers (6.1)",
                "8 speakers (7.1)", "9 speakers (8.1)"};
            LOG("Speakers: the game's setting is {} ({})", setting, setting >= 0 ? names[setting] : "not found, taken as the system's");
            g_setting = setting;
        }
    }
    return g_setting.load();
}

Speakers::Layout Speakers::layout(uint32_t channels, uint32_t mask)
{
    Layout l;
    l.channels = std::clamp<uint32_t>(channels, 1, kMaxChannels);
    l.setting = gameSetting();
    if (!mask)
    {
        // The usual order by count: stereo, quad, 5.1, 7.1.
        mask = l.channels >= 8 ? 0x63F : l.channels >= 6 ? 0x3F : l.channels >= 4 ? 0x33 : 0x3;
    }
    l.frontLeft = indexOf(mask, kFrontLeft);
    l.frontRight = indexOf(mask, kFrontRight);
    if (l.frontLeft < 0 || l.frontRight < 0 || l.channels < 2 || static_cast<uint32_t>(std::max(l.frontLeft, l.frontRight)) >= l.channels)
    {
        l.frontLeft = 0;
        l.frontRight = l.channels > 1 ? 1 : 0;
    }
    // Behind: the back pair, else the side pair (5.1 comes with either).
    int rl = indexOf(mask, kBackLeft), rr = indexOf(mask, kBackRight);
    if (rl < 0 || rr < 0)
    {
        rl = indexOf(mask, kSideLeft);
        rr = indexOf(mask, kSideRight);
    }
    const bool deviceHasRear = rl >= 0 && rr >= 0 && static_cast<uint32_t>(std::max(rl, rr)) < l.channels;
    const bool gameWantsRear = l.setting != 1;   // 1 is stereo; the system's setting follows the device
    if (deviceHasRear && gameWantsRear)
    {
        l.rearLeft = rl;
        l.rearRight = rr;
        l.surround = true;
    }
    return l;
}

void Speakers::gains(const Layout& l, float pan, float depth, float volume, float* out)
{
    std::fill(out, out + l.channels, 0.0f);
    const float p = std::clamp(pan, -1.0f, 1.0f);
    if (!l.surround)
    {
        // Constant power between left and right.
        const float angle = (p + 1.0f) * 0.25f * 3.14159265f;
        out[l.frontLeft] += std::cos(angle) * volume;
        if (l.frontRight != l.frontLeft)
        {
            out[l.frontRight] += std::sin(angle) * volume;
        }
        return;
    }
    // Four speakers around the listener: front at 30 degrees to either side, rear at 110. The source's direction is
    // shared by the two speakers it lies between.
    const float d = std::clamp(depth, -1.0f, 1.0f);
    const float az = std::atan2(p, d) * 57.29578f;   // 0 ahead, 90 right, 180 behind, -90 left
    float g[4] = {};   // front left, front right, rear right, rear left
    const auto share = [&](int a, int b, float from, float to, float at) {
        const float t = std::clamp((at - from) / (to - from), 0.0f, 1.0f) * 1.5707963f;
        g[a] = std::cos(t);
        g[b] = std::sin(t);
    };
    if (az >= -30.0f && az <= 30.0f)
    {
        share(0, 1, -30.0f, 30.0f, az);
    }
    else if (az > 30.0f && az <= 110.0f)
    {
        share(1, 2, 30.0f, 110.0f, az);
    }
    else if (az < -30.0f && az >= -110.0f)
    {
        share(0, 3, -30.0f, -110.0f, az);
    }
    else
    {
        // Behind: from the rear right over 180 degrees to the rear left.
        share(2, 3, 110.0f, 250.0f, az < 0.0f ? az + 360.0f : az);
    }
    // A source at the listener has no direction: it comes from the front middle, the more so the nearer.
    const float w = std::clamp(std::hypot(p, d) / 0.15f, 0.0f, 1.0f);
    const float mid = 0.70710678f * (1.0f - w);
    g[0] = g[0] * w + mid;
    g[1] = g[1] * w + mid;
    g[2] *= w;
    g[3] *= w;
    const float power = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2] + g[3] * g[3]);
    const float scale = power > 0.0001f ? volume / power : 0.0f;
    out[l.frontLeft] += g[0] * scale;
    out[l.frontRight] += g[1] * scale;
    out[l.rearRight] += g[2] * scale;
    out[l.rearLeft] += g[3] * scale;
}
