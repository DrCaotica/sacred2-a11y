#include "a11y.h"
#include "clicks.h"
#include "config.h"
#include "crosskey.h"
#include "hud.h"
#include "keys.h"
#include "lang.h"
#include "updater.h"
#include "log.h"
#include "menu.h"
#include "modmenu.h"
#include "nearby.h"
#include "rml.h"
#include "speech.h"
#include "util.h"
#include "world.h"
#include "worldmap.h"
#include "inventory.h"
#include "logbook.h"
#include "combatarts.h"
#include "attributes.h"
#include "mouse.h"
#include "guide.h"
#include "explore.h"
#include "questguide.h"
#include "cues.h"
#include "walls.h"
#include "worldsounds.h"
#include "gamedata.h"
#include "timers.h"
#include "weapons.h"
#include "prompt.h"
#include "region.h"
#include "indoors.h"
#include "order.h"
#include "minions.h"
#include "potions.h"
#include "pad.h"
#include "smith.h"
#include "combomaster.h"
#include "padkeys.h"
#include "padnav.h"
#include "horsetrader.h"
#include "testpad.h"

#include <windows.h>
#include <vector>

namespace
{
    bool g_started = false;
    int g_frames = 0;

    void writeDump(bool quiet = false)
    {
        std::string out;
        World::dump(out);
        Rmlx::dumpAll(out);
        SYSTEMTIME t;
        GetLocalTime(&t);
        const std::wstring name = std::format(L"{}\\Sacred2A11y-dump-{:04}{:02}{:02}-{:02}{:02}{:02}.txt", Util::gameDir(),
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        if (FILE* f = _wfopen(name.c_str(), L"wb"))
        {
            fwrite(out.data(), 1, out.size(), f);
            fclose(f);
        }
        LOG("Dump written: {} ({} bytes)", Util::utf8(name), out.size());
        if (!quiet)
        {
            Speech::say(Lang::tr("Dump geschrieben", "Dump written"), true, "dump");
        }
    }

    void frame()
    {
        ++g_frames;
        // Steam answers once the game started it; a few frames in, it has. (The language was decided at the start
        // from Steam's manifest; Steam's own answer may correct it, before the game's texts are read.)
        if (g_frames == 30)
        {
            Lang::confirmWithSteam();
            World::init();
            LOG("Pad: {} input actions of the game seen", Pad::registered());
            Order::install();
            PadNav::install();
            CrossKey::install();
            WorldMap::install();
            GameData::start();
            Cues::start(Util::gameDir() + L"\\Sacred2A11y\\Sounds", Config::settings.soundVolume);
            ModMenu::load();     // the volumes (master, each sound's) from the ini
        }
        // Keys only count while the game has the focus (Keys reports none otherwise); what the game shows is said
        // either way.
        TestPad::frame();
        if (TestPad::takeDumpRequest())
        {
            writeDump(true);
        }
        if (TestPad::takeMockRequest())
        {
            Smith::mock();
        }
        if (TestPad::takeHorseMockRequest())
        {
            Horsetrader::mock();
        }
        Keys::poll();
        PadKeys::frame();
        Mouse::frame();
        // Ctrl alone stops speech, like in a screen reader. Before the F6 keys, so
        // that Ctrl+F6 pressed in one go does not cancel its own answer.
        if (Keys::pressed(VK_CONTROL))
        {
            Speech::silence();
        }
        ModMenu::frame();    // before Menu: the button and panel it reads
        Menu::frame();
        Updater::frame();
        // After Menu::frame: the game's update of this frame may have rebuilt lists or closed documents, and the
        // menu's elements must be read afresh before F6 says one of them.
        // F6 (free in the game; F12 is the game's fourth orb and Steam's screenshot key) or F12 where it arrives.
        if (Keys::pressed(VK_F6) || Keys::pressed(VK_F12))
        {
            if (Keys::ctrl() && Keys::shift())
            {
                writeDump();
            }
            else if (Keys::shift())
            {
                Menu::sayScreen();
            }
            else if (Keys::ctrl())
            {
                Hud::sayLastMessage();
            }
            else if (!Horsetrader::sayCurrent() && !Inventory::sayCurrent() && !Smith::sayCurrent() && !Combomaster::sayCurrent() && !Logbook::sayCurrent() && !CombatArts::sayCurrent() &&
                     !Attributes::sayCurrent())
            {
                Menu::sayCurrent();
            }
        }
        Hud::frame();
        Nearby::frame();
        WorldMap::frame();
        Inventory::frame();
        Smith::frame();
        Combomaster::frame();
        Horsetrader::frame();
        Logbook::frame();
        CombatArts::frame();
        Attributes::frame();
        Clicks::frame();
        CrossKey::frame();
        QuestGuide::frame();
        Explore::frame();
        Guide::frame();
        Walls::frame();
        WorldSounds::frame();
        Timers::frame();
        Minions::frame();
        Potions::frame();
        Weapons::frame();
        Prompt::frame();
        Region::frame();
        Indoors::frame();
    }
}

void A11y::onContextUpdated(Rml::Context* context)
{
    if (!g_started)
    {
        g_started = true;
        Speech::start();
        TestPad::install();
        Speech::say(Lang::tr("Sacred 2 Barrierefreiheit geladen", "Sacred 2 accessibility loaded"), false, "start");
    }
    if (context == Rml::GetContext(0))
    {
        frame();
    }
}

bool A11y::takeKeyDown(Rml::Context* context, int key, int modifiers)
{
    const bool taken = context == Rml::GetContext(0) && Menu::takeGameKey(key);
    if (Config::settings.logLevel >= 2)
    {
        LOG("RmlUi key down [{}]: key={} mods={} {}", context->GetName(), key, modifiers, taken ? "taken by the mod" : "to RmlUi");
    }
    return taken;
}
