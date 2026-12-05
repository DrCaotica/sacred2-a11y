#include "mouse.h"
#include "log.h"
#include "world.h"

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

    // While the game is driven by the gamepad the mod keeps its hands off the mouse: a mouse event makes the game
    // switch to the mouse and build its windows anew, and the next mouse move then crashes it (a pure virtual call
    // in RmlUi's hover events; seen when the inventory opens).
    bool mouseAllowed()
    {
        static bool said = false;
        const bool pad = World::inputDevice() == 1;
        if (pad != said)
        {
            said = pad;
            LOG("Mouse: the game is driven by the {}: the mod's mouse events are {}", pad ? "gamepad" : "mouse and keyboard",
                pad ? "off" : "on");
        }
        return !pad;
    }

    // Buttons the mod pressed and has not let go yet: their release is always sent, even when the player took up
    // the gamepad between the two (else Windows keeps the button held and the hero walks to the pointer).
    bool g_leftHeld = false;
    bool g_rightHeld = false;

    void send(DWORD flags, LONG dx = 0, LONG dy = 0)
    {
        const bool release = ((flags & MOUSEEVENTF_LEFTUP) && g_leftHeld) || ((flags & MOUSEEVENTF_RIGHTUP) && g_rightHeld);
        if (!release && !mouseAllowed())
        {
            return;
        }
        if (flags & MOUSEEVENTF_LEFTDOWN) g_leftHeld = true;
        if (flags & MOUSEEVENTF_LEFTUP) g_leftHeld = false;
        if (flags & MOUSEEVENTF_RIGHTDOWN) g_rightHeld = true;
        if (flags & MOUSEEVENTF_RIGHTUP) g_rightHeld = false;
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
    if (!mouseAllowed())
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

    // A drag: the frame count since it began and the two points (context pixels).
    int g_dragFrame = -1;
    float g_fromX = 0, g_fromY = 0, g_toX = 0, g_toY = 0;
    constexpr int kDragDown = 3;      // press after the pointer arrived
    constexpr int kDragSteps = 8;     // then one step a frame
    constexpr int kDragUp = kDragDown + kDragSteps + 4;

    bool middle(Rml::Element* e, float& x, float& y)
    {
        if (!e)
        {
            return false;
        }
        const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
        x = at.x + e->GetOffsetWidth() / 2;
        y = at.y + e->GetOffsetHeight() / 2;
        return true;
    }

    void dragFrame()
    {
        if (g_dragFrame < 0)
        {
            return;
        }
        const int f = ++g_dragFrame;
        if (f == kDragDown)
        {
            Mouse::button(0, true);
        }
        else if (f > kDragDown && f <= kDragDown + kDragSteps)
        {
            const float t = static_cast<float>(f - kDragDown) / kDragSteps;
            Mouse::moveToUi(g_fromX + (g_toX - g_fromX) * t, g_fromY + (g_toY - g_fromY) * t);
        }
        else if (f >= kDragUp)
        {
            Mouse::button(0, false);
            g_dragFrame = -1;
        }
    }
}

void Mouse::drag(Rml::Element* from, Rml::Element* to)
{
    if (g_dragFrame >= kDragDown)
    {
        Mouse::button(0, false);
    }
    g_dragFrame = -1;
    if (!middle(from, g_fromX, g_fromY) || !middle(to, g_toX, g_toY))
    {
        return;
    }
    Mouse::moveToUi(g_fromX, g_fromY);
    g_dragFrame = 0;
}

bool Mouse::dragging()
{
    return g_dragFrame >= 0;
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
    dragFrame();
    if (g_releaseIn > 0 && --g_releaseIn == 0)
    {
        Mouse::button(g_releaseButton, false);
    }
}

void Mouse::button(int b, bool down)
{
    send(b == 0 ? (down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP) : (down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP));
}
