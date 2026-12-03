#include "padkeys.h"
#include "attributes.h"
#include "combatarts.h"
#include "guide.h"
#include "hud.h"
#include "inventory.h"
#include "lang.h"
#include "logbook.h"
#include "log.h"
#include "menu.h"
#include "minions.h"
#include "nearby.h"
#include "pad.h"
#include "smith.h"
#include "combomaster.h"
#include "horsetrader.h"
#include "speech.h"
#include "timers.h"
#include "walls.h"
#include "world.h"
#include "worldmap.h"
#include "explore.h"

// R3 held and ...                          keyboard
//   Square          health and status          B     (in the character window: level, experience, gold - G there)
//   Triangle        clear the guide's target   Backspace
//   Circle          say the guide's target     Shift+End
//   Cross           the chosen entry / marker becomes the guide's target   Enter
//   L1 / R1         previous / next group (the world: the nearby list; the map: its markers)   Left / Right
//   L2 / R2         previous / next entry of the group   Up / Down
//   D-pad up        the current entry again    End
//   D-pad down      the camera's facing        Home
//   D-pad left      the exploration guide on / off (in a cave; a paused round goes on)   Shift+G
//   D-pad right     the game's last message    Ctrl+F6
//   L3              the companions and their order   Shift+B
// In the game's windows: the log book: L1 / R1 its tabs, L2 / R2 its entries, Cross as Enter; the character window:
// L1 / R1 the groups of lines, L2 / R2 the lines (the mod's list, which also has what the game's selection does not
// reach); D-pad up says the current entry again in these, the combat arts and the inventory.
// Pad keeps these buttons from the game while R3 is held.
void PadKeys::frame()
{
    Pad::frame();
    if (!World::hero())
    {
        return;   // only in a game that runs
    }
    const bool map = WorldMap::active();
    const bool log = Logbook::active();
    const bool attr = Attributes::active();
    const bool smith = Smith::active();
    const bool world = !map && !Menu::active() && !log && !attr && !smith && !CombatArts::active() && !Inventory::active();
    const char* what = nullptr;
    if (Pad::chord(Pad::Square))
    {
        // In the character window: the hero's level, experience and gold (the keyboard's G there).
        what = attr ? "level, experience, gold" : "status";
        if (attr)
        {
            Attributes::sayHero();
        }
        else
        {
            Timers::sayStatus();
        }
    }
    else if (Pad::chord(Pad::Triangle))
    {
        what = "clear the target";
        if (Guide::active())
        {
            Guide::clear();
        }
        else if (Explore::pause())
        {
            what = "pause the exploration";
        }
        else
        {
            Speech::say(Lang::tr("Kein Ziel gesetzt", "No target set"), true, "guide");
        }
    }
    else if (Pad::chord(Pad::Circle))
    {
        what = "say the target";
        Guide::sayTarget();
    }
    else if (Pad::chord(Pad::DpadRight))
    {
        what = "last message";
        Hud::sayLastMessage();
    }
    else if (Pad::chord(Pad::L3))
    {
        what = "companions";
        Minions::sayStatus();
    }
    else if (Pad::chord(Pad::L1) || Pad::chord(Pad::R1))
    {
        what = "group";
        const int delta = Pad::chord(Pad::R1) ? 1 : -1;
        if (map)
        {
            WorldMap::switchGroup(delta);
        }
        else if (log)
        {
            Logbook::switchTab(delta);
        }
        else if (attr)
        {
            Attributes::jump(delta);
        }
        else if (Horsetrader::active())
        {
            Horsetrader::choose(delta);   // the previous / next mount
        }
        else if (world)
        {
            Nearby::switchGroup(delta);
        }
    }
    else if (Pad::chordRepeated(Pad::L2) || Pad::chordRepeated(Pad::R2))
    {
        what = "entry";
        const int delta = Pad::chordRepeated(Pad::R2) ? 1 : -1;
        if (map)
        {
            WorldMap::step(delta);
        }
        else if (log)
        {
            Logbook::step(delta);
        }
        else if (attr)
        {
            Attributes::step(delta);
        }
        else if (smith)
        {
            Smith::step(delta);   // every line of the blacksmith, also the item's values
        }
        else if (Combomaster::active())
        {
            Combomaster::step(delta);
        }
        else if (Horsetrader::active())
        {
            Horsetrader::step(delta);
        }
        else if (world)
        {
            Nearby::step(delta);
        }
    }
    else if (Pad::chord(Pad::Cross))
    {
        what = "set the target";
        if (map)
        {
            WorldMap::setTarget();
        }
        else if (log)
        {
            Logbook::activate();
        }
        else if (Horsetrader::active())
        {
            Horsetrader::activate();   // the mod's line: buy, close
        }
        else if (world)
        {
            Nearby::setTarget();
        }
    }
    else if (Pad::chord(Pad::DpadUp))
    {
        what = "current entry";
        if (map)
        {
            WorldMap::sayCurrent();
        }
        else if (world)
        {
            Nearby::repeat();
        }
        else if (!Horsetrader::sayCurrent() && !Inventory::sayCurrent() && !Smith::sayCurrent() && !Combomaster::sayCurrent() && !Logbook::sayCurrent() && !CombatArts::sayCurrent())
        {
            Attributes::sayCurrent();
        }
    }
    else if (Pad::chord(Pad::DpadDown) && world)
    {
        what = "facing";
        Nearby::sayFacing();
    }
    else if (Pad::chord(Pad::DpadLeft) && world)
    {
        // (The walls' own switch stays on the keyboard, V: the player asked for this chord for the exploration.)
        what = "exploration";
        Explore::toggle();
    }
    if (what)
    {
        LOG("PadKeys: R3 + button: {} ({})", what, map ? "map" : world ? "world" : log ? "log book" : attr ? "character" : "window");
    }
}
