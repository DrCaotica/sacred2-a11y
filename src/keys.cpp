#include "keys.h"

#include <windows.h>
#include <array>

namespace
{
    std::array<bool, 256> g_now{};
    std::array<bool, 256> g_before{};
    std::array<ULONGLONG, 256> g_downSince{};
    std::array<ULONGLONG, 256> g_lastRepeat{};
    std::array<bool, 256> g_repeat{};
    bool g_focus = false;

    constexpr ULONGLONG kRepeatDelay = 450;
    constexpr ULONGLONG kRepeatEvery = 110;
}

bool Keys::gameHasFocus()
{
    return g_focus;
}

void Keys::poll()
{
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    g_focus = fg && pid == GetCurrentProcessId();
    g_before = g_now;
    const ULONGLONG now = GetTickCount64();
    for (int vk = 1; vk < 256; ++vk)
    {
        g_now[vk] = g_focus && (GetAsyncKeyState(vk) & 0x8000) != 0;
        g_repeat[vk] = false;
        if (g_now[vk] && !g_before[vk])
        {
            g_downSince[vk] = now;
            g_lastRepeat[vk] = now;
            g_repeat[vk] = true;
        }
        else if (g_now[vk] && now - g_downSince[vk] >= kRepeatDelay && now - g_lastRepeat[vk] >= kRepeatEvery)
        {
            g_lastRepeat[vk] = now;
            g_repeat[vk] = true;
        }
    }
}

bool Keys::down(int vk) { return g_now[vk & 0xff]; }
bool Keys::pressed(int vk) { return g_now[vk & 0xff] && !g_before[vk & 0xff]; }
bool Keys::repeated(int vk) { return g_repeat[vk & 0xff]; }
bool Keys::ctrl() { return g_now[VK_CONTROL]; }
bool Keys::shift() { return g_now[VK_SHIFT]; }
bool Keys::alt() { return g_now[VK_MENU]; }
