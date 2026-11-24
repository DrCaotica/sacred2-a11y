#include "mouse.h"

#include <windows.h>
#include <RmlUi/Core.h>

namespace
{
    // The game's window: the foreground window when it is the game's (the mod acts only then).
    HWND gameWindow()
    {
        HWND w = GetForegroundWindow();
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        return pid == GetCurrentProcessId() ? w : nullptr;
    }

    void send(DWORD flags, LONG dx = 0, LONG dy = 0)
    {
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dx = dx;
        in.mi.dy = dy;
        in.mi.dwFlags = flags;
        SendInput(1, &in, sizeof(in));
    }
}

bool Mouse::moveToUi(float x, float y)
{
    HWND w = gameWindow();
    Rml::Context* ctx = Rml::GetContext(0);
    RECT client;
    if (!w || !ctx || !GetClientRect(w, &client) || client.right <= 0 || client.bottom <= 0)
    {
        return false;
    }
    const Rml::Vector2i dim = ctx->GetDimensions();
    POINT p{static_cast<LONG>(x * client.right / (dim.x > 0 ? dim.x : client.right)),
        static_cast<LONG>(y * client.bottom / (dim.y > 0 ? dim.y : client.bottom))};
    ClientToScreen(w, &p);
    // Absolute coordinates over the whole virtual desktop, 0..65535.
    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (vw <= 1 || vh <= 1)
    {
        return false;
    }
    send(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK,
        static_cast<LONG>((p.x - vx) * 65535LL / (vw - 1)), static_cast<LONG>((p.y - vy) * 65535LL / (vh - 1)));
    SetCursorPos(p.x, p.y);   // exactly there (the absolute event can be off by a pixel; it is what hovers)
    return true;
}

bool Mouse::moveToElement(Rml::Element* e)
{
    if (!e)
    {
        return false;
    }
    const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
    return moveToUi(at.x + e->GetOffsetWidth() / 2, at.y + e->GetOffsetHeight() / 2);
}

namespace
{
    int g_releaseIn = 0;
    int g_releaseButton = 0;
}

void Mouse::click(int button)
{
    if (g_releaseIn > 0)
    {
        Mouse::button(g_releaseButton, false);
    }
    Mouse::button(button, true);
    g_releaseButton = button;
    g_releaseIn = 3;
}

void Mouse::frame()
{
    if (g_releaseIn > 0 && --g_releaseIn == 0)
    {
        Mouse::button(g_releaseButton, false);
    }
}

void Mouse::button(int b, bool down)
{
    send(b == 0 ? (down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP) : (down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP));
}
