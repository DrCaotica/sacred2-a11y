#include "clicks.h"
#include "config.h"
#include "bindings.h"
#include "crosskey.h"
#include "indoors.h"
#include "keys.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "nearby.h"
#include "order.h"
#include "prompt.h"
#include "speech.h"
#include "world.h"

#include <windows.h>
#include <cmath>
#include <format>
#include <optional>

// The game takes the mouse from Windows (its DirectInput import is never called): the mod's buttons are real mouse
// events, and the game acts on whatever is under the mouse pointer (a click on the ground walks there). In the world
// the mod therefore first puts the pointer on the target, as a seeing player would point at it:
//   1. the creature chosen in the nearby list (arrow keys), while it is on the screen;
//   2. else the nearest enemy on the screen.
// Without a target, J says so and does nothing (a click anywhere would walk off); N clicks on the hero, which casts
// combat arts that need no target (buffs). In the game's windows (inventory and so on) J/N click where the pointer is.
//
// Since 1.12.2026 all of this is J's way only with Shift held (and N's): J alone in the world is the gamepad's Cross,
// run by the game's own code (CrossKey) - the mod chooses no target for it and moves no pointer.
namespace
{
    struct Button
    {
        int vk;
        const char* key;    // the game's name in keybindings.txt
        DWORD downFlag;
        DWORD upFlag;
        const char* name;
        bool free = true;
        bool down = false;
    };
    Button g_buttons[] = {
        {'J', "J", MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, "left"},
        {'N', "N", MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP, "right"},
    };
    bool g_inWorld = false;
    uint32_t g_lastTarget = 0;   // the creature last aimed at (said when it changes)
    bool g_hadTarget = false;
    bool g_crossDown = false;    // J went down as the gamepad's Cross (CrossKey) and is still that
    bool g_crossUndecided = false;   // J went down while the gamepad was the device: waiting for the game's switch
    ULONGLONG g_crossDownAt = 0;

    // The nearest enemy counts within the nearby list's reach (about 30 m, 10 m up or down).
    constexpr double kRange = 1200.0;
    constexpr double kHeightRange = 400.0;
    // About the middle of a body above its feet.
    constexpr double kBodyHeight = 35.0;
    // The edge of the picture is left out: the HUD covers the bottom, and a point right at the edge misses.
    constexpr double kEdgeX = 0.95;
    constexpr double kTop = 0.92;
    constexpr double kBottom = -0.70;

    void send(DWORD flag)
    {
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = flag;
        SendInput(1, &in, sizeof(in));
    }

    bool onScreen(double nx, double ny)
    {
        return std::abs(nx) <= kEdgeX && ny <= kTop && ny >= kBottom;
    }

    // The game window's client area on the screen.
    bool clientRect(RECT& r)
    {
        HWND w = GetForegroundWindow();
        if (!w || !GetClientRect(w, &r))
        {
            return false;
        }
        POINT tl{r.left, r.top};
        ClientToScreen(w, &tl);
        OffsetRect(&r, tl.x, tl.y);
        return r.right > r.left && r.bottom > r.top;
    }

    bool pointAt(const World::Vec3& p)
    {
        double nx = 0;
        double ny = 0;
        RECT r;
        if (!World::toScreen(p, nx, ny) || !onScreen(nx, ny) || !clientRect(r))
        {
            return false;
        }
        const int x = r.left + static_cast<int>((nx + 1) / 2 * (r.right - r.left));
        const int y = r.top + static_cast<int>((1 - ny) / 2 * (r.bottom - r.top));
        SetCursorPos(x, y);
        return true;
    }

    // A chest or an item as a target (World::Creature::creatureId), aimed lower than a body.
    constexpr uint32_t kThing = 0xFFFFFFFFu;
    constexpr double kThingHeight = 15.0;
    constexpr double kThingReach = 400.0;   // 10 m
    // An item this close lies at the hero's feet: a click there hits the hero, so J collects instead (the game's
    // "Aufsammeln" key, Q by default).
    constexpr double kCollectReach = 120.0;
    bool g_collect = false;   // set by findTarget: the target is such an item
    std::string g_why;        // set by findTarget: why the thing in view is not clicked (said instead of "Kein Ziel")

    // Presses the game's collect key (keybindings.txt binding_autocollect).
    bool collect()
    {
        const std::string k = Bindings::keyOf("binding_autocollect");
        if (k.size() != 1)
        {
            return false;
        }
        const WORD vk = static_cast<WORD>(static_cast<unsigned char>(k[0]));
        INPUT in[2]{};
        for (int i = 0; i < 2; ++i)
        {
            in[i].type = INPUT_KEYBOARD;
            in[i].ki.wVk = vk;
            in[i].ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
            in[i].ki.dwFlags = KEYEVENTF_SCANCODE | (i ? KEYEVENTF_KEYUP : 0);
        }
        SendInput(2, in, sizeof(INPUT));
        return true;
    }

    // Set while a target is looked for that need not be on the screen (the order goes to the hero directly).
    bool g_anywhere = false;

    bool visibleAt(const World::Vec3& p, double up)
    {
        double nx = 0;
        double ny = 0;
        return g_anywhere || World::toScreen({p.x, p.y, p.z + up}, nx, ny) && onScreen(nx, ny);
    }

    bool visible(const World::Creature& c)
    {
        double nx = 0;
        double ny = 0;
        return g_anywhere || (World::toScreen({c.at.x, c.at.y, c.at.z + kBodyHeight}, nx, ny) && onScreen(nx, ny));
    }

    // What J acts on when both are there: the entry chosen in the list, or the person the game's hint ("Reden") is
    // about - whichever came last. A hint that appeared after the entry was chosen wins: the list's cursor stays
    // where it was put (a chest opened minutes ago), and J went there instead of to the person in front of the hero.
    bool chosenInList(uint32_t& chosen)
    {
        if (!Nearby::selected(chosen))
        {
            return false;
        }
        uint32_t hinted = 0;
        if (Prompt::subject(hinted) && hinted != chosen && Prompt::since() > Nearby::selectedAt())
        {
            return false;
        }
        return true;
    }

    // `only`: the creature held on to while the key stays down (0: choose anew).
    std::optional<World::Creature> findTarget(uint32_t only)
    {
        World::Pos hp;
        if (!World::heroPos(hp))
        {
            return std::nullopt;
        }
        const World::Vec3 h = World::global(hp);
        std::vector<World::Creature> all = World::creatures();
        uint32_t chosen = only;
        if (only || chosenInList(chosen))
        {
            for (const World::Creature& c : all)
            {
                if (c.ref == chosen && visible(c))
                {
                    return c;
                }
            }
        }
        if (only)
        {
            return std::nullopt;   // gone (dead) or off the screen: the next press chooses again
        }
        // Nothing chosen, but the game's interaction hint is shown ("Aktivieren", "Sprechen"): the person it is about.
        if (uint32_t hinted = 0; !chosenInList(chosen) && Prompt::subject(hinted))
        {
            for (const World::Creature& c : all)
            {
                if (c.ref == hinted && visible(c))
                {
                    return c;
                }
            }
        }
        // A chest or an item chosen in the list.
        World::Vec3 at;
        std::string name;
        // A thing on the other side of a house wall: the click would hit the wall or the door (and open or close the
        // door) instead.
        const auto otherSide = [&]() {
            if (g_anywhere)
            {
                return false;   // an order names the thing itself: the hero finds the way through the door
            }
            if ((chosen & 0x40000000u) == 0 && std::hypot(at.x - h.x, at.y - h.y) < kCollectReach)
            {
                return false;   // an item at the hero's feet is collected by key, wall or not
            }
            const uint32_t mine = Indoors::buildingOf(h, hp.sz);
            const uint32_t its = Indoors::buildingOf(at, hp.sz);
            if (mine == its)
            {
                return false;
            }
            g_why = Lang::format(its ? Lang::tr("{} ist im Haus, erst hineingehen", "{} is in the house, go in first")
                                     : Lang::tr("{} ist draußen, erst aus dem Haus gehen", "{} is outside, leave the house first"), name);
            LOG("Clicks: '{}' on the other side of a house wall (hero in {}, it in {})", name, mine, its);
            return true;
        };
        const auto thing = [&]() {
            // An item (not a chest: those carry the list's container bit) at the hero's feet.
            g_collect = (chosen & 0x40000000u) == 0 && std::hypot(at.x - h.x, at.y - h.y) < kCollectReach;
            World::Creature t;
            t.ref = chosen;
            t.at = at;
            t.name = name;
            t.creatureId = kThing;
            return t;
        };
        if (chosenInList(chosen) && Nearby::selectedThing(at, name) && visibleAt(at, kThingHeight))
        {
            if (otherSide())
            {
                return std::nullopt;
            }
            return thing();
        }
        std::optional<World::Creature> best;
        double bestD = 0;
        for (const World::Creature& c : all)
        {
            const double d = std::hypot(c.at.x - h.x, c.at.y - h.y);
            if (!c.hostile || d > kRange || std::abs(c.at.z - h.z) > kHeightRange || !visible(c))
            {
                continue;
            }
            if (!best || d < bestD)
            {
                best = c;
                bestD = d;
            }
        }
        // No enemy: the nearest chest or item close by (a chest at the start, loot on the ground).
        if (!best && Nearby::nearestThing(kThingReach, at, name, chosen) && visibleAt(at, kThingHeight))
        {
            if (otherSide())
            {
                return std::nullopt;
            }
            return thing();
        }
        return best;
    }

    // Puts the pointer on the target (again each frame while the key is held: the target moves). False when
    // there is nothing to point at.
    bool aim(const Button& b, bool held)
    {
        if (held && !g_hadTarget)
        {
            return false;
        }
        if (const std::optional<World::Creature> t = findTarget(held ? g_lastTarget : 0))
        {
            const double up = t->creatureId == kThing ? kThingHeight : kBodyHeight;
            if (!pointAt({t->at.x, t->at.y, t->at.z + up}))
            {
                return false;
            }
            if (!g_hadTarget || t->ref != g_lastTarget)
            {
                Speech::say(t->name.empty() ? Lang::tr("Gegner", "Enemy") : t->name, true, "target");
            }
            g_lastTarget = t->ref;
            g_hadTarget = true;
            return true;
        }
        if (held)
        {
            return false;
        }
        g_hadTarget = false;
        if (b.vk == 'N')
        {
            // Combat arts without a target (buffs): on the hero.
            World::Pos hp;
            if (World::heroPos(hp))
            {
                const World::Vec3 h = World::global(hp);
                return pointAt({h.x, h.y, h.z + kBodyHeight});
            }
        }
        return false;
    }

    // J while the game shows its hint ("Reden") and nothing is chosen in the list: the hint is about what the game
    // has under the pointer, so the click goes right there. The game looks under the pointer only on real mouse
    // events (the mod aims with SetCursorPos), so the pointer is first stirred where it stands; a few frames later
    // the click follows if the game still has something there, else J aims as usual.
    int g_hintClick = 0;

    // J without the mouse (Order): the hero is told to act on the target as on a left click on it. The target is
    // the one J would click on, and it need not be on the screen. False when there is no target or no order is to be
    // given (then J clicks with the mouse as before). `only`: the target held on to while the key stays down.
    //
    // Tried in the game: talking to people (25 m away), attacking enemies (next to the hero and 16 m away; a short
    // press is one blow, the held key goes on), opening containers (30 m away, into a house); no effect at 47 m.
    // Not tried: items on the ground away from the hero - those are clicked with the mouse while they are on the
    // screen, as before, and get an order only when they are not ([World] DirectOrders=2: always an order).
    constexpr int kOrderFrames = 3;
    bool g_ordering = false;   // J is down and gives orders

    // After an order: did the hero set off? Said when not (too far, or no way).
    constexpr double kNear = 300.0;        // 7.5 m: close enough to act without walking
    constexpr double kSetOff = 40.0;       // 1 m
    constexpr int kWatchFrames = 90;
    int g_watchFrames = 0;
    World::Vec3 g_watchFrom;
    World::Vec3 g_watchTarget;
    std::string g_watchName;

    void watchOrder()
    {
        if (g_watchFrames <= 0 || --g_watchFrames > 0)
        {
            return;
        }
        World::Pos hp;
        if (Menu::active() || !World::heroPos(hp))
        {
            return;   // a conversation, a trader's window
        }
        const World::Vec3 h = World::global(hp);
        if (std::hypot(h.x - g_watchFrom.x, h.y - g_watchFrom.y) < kSetOff && std::hypot(h.x - g_watchTarget.x, h.y - g_watchTarget.y) > kNear)
        {
            LOG("Clicks: the hero did not set off to '{}'", g_watchName);
            Speech::say(Lang::format(Lang::tr("{}: zu weit entfernt oder kein Weg dorthin", "{}: too far away, or no way there"), g_watchName),
                false, "target");
        }
    }

    bool order(uint32_t only)
    {
        if (!Order::ready() || Config::settings.directOrders <= 0)
        {
            return false;
        }
        g_collect = false;
        g_why.clear();
        g_anywhere = true;
        const std::optional<World::Creature> t = findTarget(only);
        g_anywhere = false;
        if (!t || g_collect)
        {
            return false;
        }
        const bool item = t->creatureId == kThing && (t->ref & 0x40000000u) == 0;
        if (item && Config::settings.directOrders < 2 && visibleAt(t->at, kThingHeight))
        {
            return false;   // an item on the screen: the mouse click, as before
        }
        const void* entity = t->ptr;
        uint32_t ref = t->ref;
        int kind = 2;
        if (t->creatureId == kThing)
        {
            entity = nullptr;
            if (ref & 0x40000000u)   // a chest of the world list
            {
                ref &= ~0x40000000u;
                kind = 1;
                for (const World::WorldObject& o : World::worldObjects())
                {
                    if (o.ref == ref)
                    {
                        entity = o.ptr;
                    }
                }
            }
            else
            {
                for (const World::GroundItem& it : World::groundItems())
                {
                    if (it.ref == ref)
                    {
                        entity = it.ptr;
                    }
                }
            }
        }
        if (!entity || !(only ? Order::hold(entity, ref, kind, t->hostile, kOrderFrames)
                              : Order::leftClick(entity, ref, kind, t->hostile, kOrderFrames)))
        {
            return false;
        }
        if (!g_hadTarget || t->ref != g_lastTarget)
        {
            Speech::say(t->name.empty() ? Lang::tr("Gegner", "Enemy") : t->name, true, "target");
            LOG("Clicks: J orders the hero to '{}' (ref {}, kind {})", t->name, ref, kind);
        }
        World::Pos hp;
        if (!only && !t->hostile && World::heroPos(hp))
        {
            g_watchFrom = World::global(hp);
            g_watchTarget = t->at;
            g_watchName = t->name;
            g_watchFrames = kWatchFrames;
        }
        g_lastTarget = t->ref;
        g_hadTarget = true;
        return true;
    }

    void stirPointer()
    {
        for (LONG dx : {1, -1})
        {
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dx = dx;
            in.mi.dwFlags = MOUSEEVENTF_MOVE;
            SendInput(1, &in, sizeof(in));
        }
    }

    void press(Button& b, bool afterHint = false)
    {
        uint32_t chosen = 0;
        if (!afterHint && !Menu::active() && b.vk == 'J' && !chosenInList(chosen) && Prompt::underPointer())
        {
            stirPointer();
            g_hintClick = 4;
            return;
        }
        if (afterHint && Prompt::underPointer())
        {
            g_hadTarget = false;   // held: nothing to follow
            LOG("Clicks: J on what the game's hint is about (under the pointer)");
        }
        else if (!Menu::active() && b.vk == 'J' && order(0))
        {
            g_ordering = true;
            return;
        }
        else if (!Menu::active())
        {
            g_collect = false;
            g_why.clear();
            const bool aimed = aim(b, false);
            if (aimed && g_collect && b.vk == 'J' && collect())
            {
                LOG("Clicks: J collects (item at the hero's feet)");
                return;
            }
            if (!aimed)
            {
                if (b.vk == 'J')
                {
                    Speech::say(g_why.empty() ? std::string(Lang::tr("Kein Ziel", "No target")) : g_why, true, "target");
                    LOG("Clicks: {} without a target", b.key);
                    return;
                }
            }
        }
        b.down = true;
        send(b.downFlag);
        POINT p{};
        GetCursorPos(&p);
        LOG("Clicks: {} {} button down at {},{}", b.key, b.name, p.x, p.y);
    }

    void release(Button& b)
    {
        if (b.down)
        {
            b.down = false;
            send(b.upFlag);
        }
    }

    // On entering the game world: which of J/N the game already uses (the options may have changed).
    void checkBindings()
    {
        Bindings::load();
        for (Button& b : g_buttons)
        {
            const std::string action = Bindings::actionOf(b.key);
            const bool wasFree = b.free;
            b.free = action.empty();
            if (!b.free && wasFree)
            {
                LOG("Clicks: {} is bound by the game ({}), the mod leaves it alone", b.key, action);
                Speech::say(Lang::format(Lang::tr("{} ist im Spiel belegt: {}", "{} is bound in the game: {}"), b.key, Bindings::spoken(action)),
                    false, "clicks");
            }
        }
    }
}

void Clicks::frame()
{
    const bool inWorld = World::hero() != nullptr;
    // Also when a window of the game closes: the player may have bound J or N in the options meanwhile.
    static bool menuBefore = false;
    const bool menu = Menu::active();
    if (inWorld && (!g_inWorld || (menuBefore && !menu)))
    {
        checkBindings();
    }
    menuBefore = menu;
    g_inWorld = inWorld;
    // Not while the gamepad drives the game: the mod's mouse events would switch it to the mouse (see Mouse).
    const bool allowed = inWorld && Keys::gameHasFocus() && !Menu::typing() && !Keys::alt() && World::inputDevice() != 1;
    watchOrder();
    for (Button& b : g_buttons)
    {
        // Ctrl+J only in the game's windows: Ctrl and a click sell an item at a trader at once.
        const bool ctrlOk = !Keys::ctrl() || (b.vk == 'J' && Menu::active());
        const bool held = allowed && ctrlOk && b.free && Keys::down(b.vk);
        if (b.vk == 'J' && CrossKey::ready())
        {
            // J alone in the world is the gamepad's Cross: the game's own code runs, with its own choice of target
            // (CrossKey). The mod only tells whether the key is down - every frame, so a release always arrives.
            // With Shift, J is the mod's own order as it used to be (the entry chosen in the list, however far).
            // Which of the two it is, is settled when the key goes down, and it ends with the key or with what
            // interrupts it (a window, the focus): a key still held afterwards does not start anew.
            // One wait: a key that goes down while the gamepad is the device makes the game switch to the keyboard a
            // frame or two later; the decision is taken then.
            const ULONGLONG now = GetTickCount64();
            if (Keys::pressed(b.vk))
            {
                g_crossDown = false;
                g_crossUndecided = true;
                g_crossDownAt = now;
            }
            if (g_crossUndecided && Keys::down(b.vk))
            {
                if (World::inputDevice() != 1 || now - g_crossDownAt > 300)
                {
                    g_crossUndecided = false;
                    g_crossDown = held && !Menu::active() && !Keys::shift();
                }
            }
            else
            {
                g_crossUndecided = false;
                if (!held || Menu::active())
                {
                    g_crossDown = false;
                }
            }
            CrossKey::setKey(g_crossDown);
            if (g_crossDown || CrossKey::active())
            {
                release(b);
                g_ordering = false;
                g_hintClick = 0;
                continue;
            }
            // In the world without Shift nothing of the old way begins (Ctrl+J, or J is not allowed now); what
            // began with Shift goes on below until the key is up, whether Shift is still held or not.
            if (!Menu::active() && !Keys::shift() && !g_ordering && !b.down && g_hintClick == 0)
            {
                continue;
            }
        }
        if (b.vk == 'J' && g_hintClick > 0 && --g_hintClick == 0 && allowed && !Menu::active())
        {
            press(b, true);   // let go below once the key is up
            continue;
        }
        if (b.vk == 'J' && g_ordering)
        {
            // Held: the order stands as long as the key is down and the target is there.
            if (!held || Menu::active() || Keys::pressed(b.vk) || !order(g_lastTarget))
            {
                g_ordering = false;
            }
            if (g_ordering)
            {
                continue;
            }
        }
        if (!held)
        {
            release(b);
        }
        else if (Keys::pressed(b.vk))
        {
            press(b);
        }
        else if (b.down && !Menu::active())
        {
            aim(b, true);   // follow the target while the key is held
        }
    }
}
