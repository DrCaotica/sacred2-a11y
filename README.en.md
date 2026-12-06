# Sacred 2 Remaster: Accessibility Mod

The mod makes Sacred 2 Remaster playable with a screen reader (NVDA) or with the Windows voices. It covers all menus
(main menu, character selection, character creation, options with key bindings, videos, credits, confirmation
questions and the game menu you open with Escape in the game), the game world (what is around you, guidance to a
target, sounds for characters, enemies, chests, items and walls, exploration of caves) and the game's windows
(inventory, world map, combat arts, character attributes, logbook, traders, blacksmith, horse trader, combo master),
with keyboard and gamepad.

## Installation

Extract the zip into the Sacred 2 Remaster folder. To find it in Steam: right-click the game, Manage, Browse local
files (usually `...\steamapps\common\Sacred 2 Remaster`). The zip holds:

- `dinput8.dll` (the mod)
- `nvdaControllerClient.dll` (64 bit, from NV Access)
- the folder `Sacred2A11y` (sounds, this guide, the NVDA license)

At the first start the mod creates `Sacred2A11y.ini` in the game folder. If NVDA is running, the mod speaks through
NVDA, otherwise through the Windows voices.

To remove the mod: delete `dinput8.dll`.

## Language

The mod speaks German, English, French, Spanish, Italian, Russian, Polish or Hungarian. It follows the game's
language as set in Steam (right-click the game, Properties, Language).

The game itself has no Russian, Polish or Hungarian translation and shows English texts in those languages. So with
Russian, Polish or Hungarian, the names of items, places and people that come from the game are English, while the
mod's own words are in the chosen language.

The setting `[Speech] Language` in `Sacred2A11y.ini` overrides the Steam language: `auto` (follow Steam), `de`, `en`,
`fr`, `es`, `it`, `ru`, `pl` or `hu`.

With the Windows voices (when NVDA is not running) the mod picks a Windows voice of that language, if one is
installed.

## Updates

At each game start the mod asks GitHub (github.com/DrCaotica/sacred2-a11y, releases) whether there is a newer
version. Nothing else is sent.

If there is a newer version, a Windows dialog appears over the main menu at the start (the game waits meanwhile);
your screen reader reads it. It has
the buttons Install, Show what is new and Later, and a check box "Do not offer this version again".

- Show what is new: opens a text field with the notes of all newer versions (read it with the arrow keys) and the
  buttons Install and Back.
- Install: downloads the package, checks its SHA-256 checksum and replaces the mod's files. Your settings, the learnt
  names of weapons and skills, and the logs are kept. The replaced files are kept in
  `Sacred2A11y\update\backup-<old version>`. Then the game restarts through Steam, and after the restart the mod says
  "Mod updated to version X".
- If the update fails, the dialog names the reason and the game starts with the version it had.

Without internet the game simply starts. If the answer comes late (slow network), the dialog appears as soon as it
is there, but never in the middle of a running game, only in the main menu. To turn the check off, set `[Update] Check=0` in `Sacred2A11y.ini`.

## Keys in menus

- Up / Down arrow, W / S: previous / next element (all elements in order, wrapping around).
- Left / Right arrow, A / D: on a setting, change the value; on tabs, change the tab; otherwise like Up / Down.
- Enter, Space: activate (press a button, toggle a check box, step a setting on).
- Tab / Shift+Tab: move between the areas of a screen (in Options: categories and settings); on tabs, next /
  previous tab.
- Page Up / Page Down, Ctrl+Tab: previous / next tab.
- Home / End: first / last element.
- Escape: back (if the game itself does not react, the mod presses the Back button).
- F6: repeat the current element.
- Shift+F6: read the whole screen.
- Ctrl+F6: repeat the game's last message.
- Ctrl: stop speech.
- Ctrl+Shift+F6: write a diagnostic dump (for bug reports).

W, A, S and D work like this only outside the game world (in the world they walk) and not while typing in a name
field. F12 also works instead of F6, if Steam does not take that key for screenshots.

What is announced: name, role (button, tab, choice, edit, check box, key binding), state (selected, checked,
unavailable), value and position ("3 of 7"). Also headings when you enter a section, the name of a new screen,
confirmation questions with their text, descriptions that change (classes, gods, difficulty), the loading screen,
cut scenes, messages the game shows, and place names.

Character creation: among the gods, moving the cursor selects the god at once, followed by his description. In
Customization the mod gives a colour name for the game's numbers (hair, skin, and the Carrier Imp, the little
creature that carries the player chest) and describes the hairstyles (Seraphim, Dryad, High Elf; the other classes
have none).

## Accessibility menu (the mod's sounds)

In the game's options (main menu → Options, and in the game Escape → Options) there is a fifth entry
**"Accessibility"** below Display, Gameplay, Sound and Controls. Switch to the categories with Tab, choose
"Accessibility" and press Enter; the mod moves straight to the first row. There you set all of the mod's sounds:

- **All of the mod's sounds:** on / off (all together; each sound keeps its own switch).
- **Overall volume of the mod:** 0 to 100% in steps of ten; the arrival chord plays as a sample.
- Two rows for **each sound**: "Chests and containers: on" and "Chests and containers, volume: 100%" (0 to 200%).
  The sounds are grouped: Enemies, Characters and places, Items on the ground, Guidance, Combat.

Left / right arrow changes the value; when you change a volume or switch a sound on, you hear it at once. The
**glossary** is in the rows: on a sound's on/off row the mod says what it means, and **Enter** (on either row) plays it
once, even when it is off. The settings apply at once and are kept in the ini (`[A11y.Volumes]`); "Apply Changes" is
not needed for them. The guide tone and the arrival chord now follow the overall volume too (at 80% they sound as
before). **V** still turns the walls on and off and is the same switch as "Walls" in the menu. **Shift+V** still turns
all surrounding sounds off for a while (until the game is restarted).

**Options with the gamepad:** the game itself cannot be driven by the gamepad in its options; there the mod takes
the D-pad, Cross, Circle and L1/R1 (L2/R2 work too). D-pad up / down goes from row to row (also to "Reset Settings"
and "Apply Changes" at the end of the list), left / right changes the value, **Cross** works like Enter (switches,
presses buttons, plays the sound in "Accessibility"), **L1 / R1** switch the category (Display, Gameplay, Sound,
Controls, Accessibility), **Circle** closes the options. The game's own settings only apply after "Apply Changes"
(Cross on it); keys are bound with the keyboard.

## In the game world: surroundings

The game's own keys: W / S walk forward / back in the direction the camera faces, U / O sideways, A / D turn the
camera. The mod gives directions as compass points (north, north-east, east and so on; north is up on the world
map). Home tells you where the camera faces; after you turn, the mod says the new direction by itself ("Facing
north-east") as soon as the camera stands still for a moment. If you prefer "ahead, left, behind" relative to the
camera, set `Directions=camera` under `[World]` in `Sacred2A11y.ini`.

- Down / Up arrow: next / previous character nearby (the nearest first).
- Right / Left arrow: change the group: Everything, Enemies, Characters, Chests and items (and Companions, see below).
- End: the current entry again, with new direction and distance.
- Home: the direction the camera faces.
- J: like Cross on the gamepad. Uses what the game offers in front of the hero (talk, trader, door, chest),
  otherwise attacks. Hold it to keep attacking.
- Shift+J: walk to the entry chosen in the list and use or attack it, even if it is 25 metres away.
- N: right-click on the target: the chosen combat art.
- Q: Collect (the game's key): picks up what lies on the ground by the hero.

### J works exactly like Cross on the gamepad

The mod lets the game run its own code for Cross. The game chooses what J acts on, and the mod moves no mouse
pointer.

- Using: when something usable is close in front of the hero, the game shows its hint, and the mod announces it with
  the name: "Talk: Inquisition Guard", "Merchant: Merchant", "Open: Basket", "Open: Door", "Activate: Resurrection
  monolith". J does exactly that. Afterwards the mod says once more whom the command went to.
- Attacking: when an enemy is in reach, J attacks it. The game chooses the enemy, the mod says its name. A short
  press is one blow; while J is held the hero keeps fighting and moves on to the next enemy by himself when one is
  defeated. Enemies come before using.
- Nothing there: with no hint and no enemy, the hero strikes into the air in the direction he faces.
- In front of the hero means in the direction he last walked. If the list says "here" but no hint comes, a small
  step towards the target helps. The hint can disappear again if the character walks away; then J strikes into the
  air.
- While J is held, the walking keys do nothing (as with Cross held). After you let go, they work again at once.
- Items on the ground are picked up with Q, not J. On the gamepad, too, Cross does not pick up what lies right by the
  hero (that is R1).
- Some characters have nothing to say (companions, citizens; "Trader Ryean" in Thylysium is someone to talk to,
  without a shop). Then the hero walks there and nothing more happens; the same on the gamepad.

In `Sacred2A11y.ini` under `[World]`:

- `CrossKey=1`: as described. `0`: J alone works the old way of Shift+J.
- `CrossHint=1`: the hint appears on the keyboard as on the gamepad. `0`: the hint is for whatever the mouse pointer
  is on.

After a game update the mod may fail to find the game's code. Then the log says so ("CrossKey: ... not found"), and J
goes back to the old way by itself.

### Shift+J: to the list entry

For enemies, for characters you talk to, and for chests, barrels and jugs, Shift+J tells the hero directly what to
do: he walks there by himself (also around obstacles and through doors) and attacks, talks to the character or opens
the container. The target does not need to be on the screen, and the mouse pointer plays no part. A short press is
one blow; held, the hero keeps fighting until the enemy is defeated.

Do not walk off yourself afterwards: your own movement (W, S, U, O) cancels the order. If you are then standing at
the target, J is enough. Tested in the game up to 30 metres; at 47 metres the hero no longer reacted. If he stops at
a character or container, after about a second the mod says "... : too far away, or no way there".

Items on the ground are clicked with the mouse by Shift+J, as long as they are on the screen; if something lies right
by the hero, it presses the game's Collect key.

`[World] DirectOrders`: `1` as described, `2` items always direct too (to try out), `0` always a mouse click (the
oldest way).

### Target of Shift+J and N

The target is the entry chosen in the list (character, chest or item). If nothing is chosen and the game is showing
an interaction hint, it is the character the hint is for. Otherwise the nearest enemy (within the range of the list);
if there is none, the nearest unopened chest or the nearest item within 10 metres. A new target is announced by name.

N puts the mouse pointer on the character and clicks, as a sighted player would (the target must be on the screen for
this). If an item lies on the other side of a house wall (you inside and the target outside, or the other way round),
the mod does not click, because the click would hit the wall or door, and says for example "Barrel is outside, leave
the house first". This does not apply to chests: the hero walks to them through the door by himself.

Without a target, Shift+J says "No target" and does nothing; N then acts on the hero (for combat arts without a
target, such as buffs). In the game's windows (inventory and so on), J and N click where the mouse pointer is. If the
game has J or N bound itself (Options, key bindings), the mod leaves the key to the game and says so when you enter
the world. K opens the combat arts in the game, which is why the right-click is on N.

Conversations: the game only accepts "Ok" once the spoken line has ended.

## In the game world: guidance to a target

- Enter (in the surroundings list): the chosen character becomes the target (if it walks on, the target follows it).
- Enter (on the world map): the chosen marker becomes the target.
- Shift+End: announce the target: name, direction, distance, and the length of the way if there is a detour.
- Backspace: clear the target.

A short tone guides you. It comes from the direction in which the way goes on (some metres ahead along the way, not
in a straight line), gets faster the shorter the remaining way is, and sounds lower when the way goes behind you. The
mod finds the way like this:

- Targets up to 30 metres: straight from the hero, on a fine grid (0.6 metres) around the obstacles of the
  navigation mesh (walls, fences, rocks, furniture), keeping some distance from walls and corners. A chest, jug or
  sarcophagus is an obstacle itself; that does not count as a wall in front of it. So the way to a chest four metres
  away goes straight there and not back to one of the game's waypoints first.
- Farther targets: through the game's network of paths (waypoints about five metres apart). The mod gets on and off
  where the whole way becomes shortest (not simply at the nearest waypoint, which is often behind you), and
  straightens the start and the end. Inside houses the network has no waypoints; if you stand in a room (or the
  target is in one), the fine grid leads out through the door or in.
- If you get more than eight metres off the way, or onto the wrong side of a wall (the next corner of the way is no
  longer free in a straight line), the mod searches again from there. If there is a wall between the hero and the
  point ahead, the tone comes from the last corner of the way you can still see freely, so it leads around the
  corner and not through the wall.
- Not reachable: if no way leads all the way to the target (on a pedestal, behind a fence with no gap nearby), the
  way ends at the nearest reachable spot. There you hear "As near as it gets: Chest, north, 4 metres", instead of the
  tone leading you in circles.
- On a detour, Shift+End also says where to go first ("way 60 metres, first north-west").

Floors: if the target is a floor higher or lower (a character on the upper floor of a house, on a battlement, on a
bridge), the mod leads you over the stairs. The way then goes through the game's network of paths, which knows the
stairs, and the mod says so ("The target is higher up, the way leads up: 30 metres, first south-east"). "Arrived"
comes only up at the target, not below it. Shift+End gives the difference in height ("Target: Principal Throdeth,
here, 5 metres higher, way 30 metres, first south-east"). A quest symbol of the world map as target leads to the
character it stands for, with its height. Example: Principal Throdeth in Sloeford stands on the upper floor of his
house; the stairs start on the ground floor at the north wall.

Caves: if a target lies underground (or you stand in a cave and the target is outside), the mod first leads you to
the way in or way out and says so ("The target is underground. First to the way in: south, 65 metres, walk into
it"). At the way in there is no "Arrived"; you walk in, and inside the tone leads on to the target. Shift+End names
the target and the way in. The ways in come from the game's data.

The mod does not know about moving things (characters, closed doors). At the target: a chord and "Arrived". You walk
yourself (W, S, U, O; A and D turn the camera). The tone is always relative to the camera (left in your ear = left on
the screen), even when the announcements give compass points.

What the list announces: the name (as the game calls it), "enemy" for foes, "in range" if your equipped ranged weapon
reaches it, compass direction, distance in metres, a clear difference in height (from 3 metres) as "5 metres higher"
or "4 metres lower" (someone on the floor above you is "here, 5 metres higher"), and the position in the list.

The list reaches 30 metres, and beyond that as far as the screen shows (so everything you hear), and only names what
is on your own level (in a cave, only the cave). The group "Chests and items" (and "Everything") holds containers that
can be opened and are still closed (chest, barrel, box, coffin, sarcophagus, basket, jug; not purely decorative
chests and barrels) and the items on the ground. Not in the list yet: doors, teleporters.

Houses: when you enter a building, the mod says "House entered" (or "Church entered", "Building entered"), and when
you leave, "House left", each after one second, so it does not flicker in the doorway.

Regions: after loading and when you enter a new region, the mod announces it ("Region: Tyr Lysia", "Region:
Artamark") once you have been in it for 1.5 seconds. Smaller places ("Monastery of Light", "Brigand Camp") are shown
by the game itself; the mod reads that message (Ctrl+F6 repeats the last message).

When you go down into a cave or back up, the mod says "Underground, level 1" or "Surface". Guidance to a target then
searches the way on that level.

## In the game world: exploring caves

Many caves and vaults belong to no quest. The exploration guide leads you once through the whole cave, as long as you
have not set a target of your own.

- Shift+G: exploration on and off; a paused exploration goes on.
- Backspace (with no target of your own): pause the exploration.
- Shift+End (with no target of your own): announce the state: percent, nearest way out, boss.

On the gamepad: R3 + D-pad left turns it on and off, R3 + Triangle pauses, R3 + Circle announces the state. G alone
stays the Divine Gift; with Shift+G the game does not get the G key.

- On entering, the mod says what it knows about the cave: "Exploration: cave, 2 ways out, 2 levels". When you come
  back: "Exploration: 60 percent explored" or "Cave already explored" (then it no longer guides).
- The tour: the guiding tone leads from point to point of the cave's network of paths, always to the next one you
  have not seen yet. What lies far from the end of the tour comes first. A point counts as seen when you get within
  six metres of it with no wall in between. Nothing is announced between the points; here the tone comes evenly about
  every 0.6 seconds instead of faster and slower. A short tone (`Nav2.wav`) means: this branch is done, the way goes
  back a bit.
- Several levels: when a level is done, you hear "This level is explored. On to the next level", and the tone leads
  to the passage; walk into it.
- Boss: if the game shows a boss in the cave, its surroundings are left until last. Then you hear "All explored. Now
  to the boss: name", and the tone leads to it. If you come near it before that: "Boss nearby: name, direction".
  Champions and elite enemies do not count as bosses.
- End without a boss: "All explored. Back to the way out, 80 metres". If the cave has several ways out, the mod leads
  to one other than the one you came in by ("All explored. To the second way out"), namely the nearest; if it is on
  another level, it says so. Ways out that come out less than 30 metres apart above ground count as one. If the mod
  knows no way out from the game's data, it leads back to the spot where you came in.
- Your own target: if you set a target (quest, surroundings list, map), the exploration falls silent and only keeps
  count of what you see. After clearing the target (Backspace): "Exploration goes on".
- Not reachable: if no way leads to a point, the mod leaves it out and says once per cave "A part cannot be reached,
  skipped". The next time you enter the cave, it tries there again.
- The state of each cave lasts until the game is closed. Counting goes on even when the exploration is off.

Limits: you open doors in vaults yourself (the game says "Open: Door"; Cross or J). The way search does not know
barrels, boxes and other things standing in the way; if you get stuck on one, step aside. The tour leads past the
passages themselves (ways out, stairs to other levels), so you do not leave the cave by accident. Starting value:
`[World] ExploreGuide` in the ini.

## In the game world: sounds

What is on the screen (the player's view, on your own level) sounds from where it is: left or right as on the
screen, lower when it lies below the hero on the screen (behind him), quieter and less often the farther away it is.

Characters you can talk to (also those with a quest) only sound when they stand at about the hero's height. Someone
on the floor above or below you is silent until you are on their floor (they stay in the surroundings list, with the
difference in height). Enemies sound from above and below as before.

Chests, other containers, doors, items on the ground and Resurrection Monoliths sound, and are in the surroundings
list, only up to 40 metres away and only when they lie at about the hero's height (up to 3 metres higher or lower, on
slopes plus a quarter of the distance). The camera's view has no end towards the back; a chest 100 metres away or on
a rock above you is "in the picture" by the numbers, but a sighted player would not make it out there.

Stereo and surround: the mod follows the game's setting (Options, Audio, "Number of Speakers") and the Windows output
device. With headphones or two speakers, or with the game set to stereo, everything stays as described. If the output
device has rear speakers (4.0, 5.1, 7.1) and the game is set to "Use system setting" or to more than two speakers,
the mod's sounds (characters, enemies, chests, items, walls, guiding tone) also come from the direction of their
source: what is behind the hero comes from the rear speakers. The lower pitch for "behind" stays as a second cue. If
you change the setting in the game ("Apply Changes"), the mod follows within a few seconds; a different output device
only takes effect after restarting the game. This has not yet been listened to on a real surround system.

The sounds:

- `NPC.wav`: characters you can talk to (quest characters, the Carrier Imp), and horses. Animals stay silent.
- `NPC-Quest.wav`: characters who have a quest for you right now (a "!" in the game) or to whom you can hand in a
  finished quest ("?"); the mod asks the game for the quest state. In the surroundings list and in the "Talk" hint
  these characters have "quest" added ("Markus, quest, north, 14 metres"). With the gamepad the mod also says, after
  Cross, whom the game talked to.
- `Enemy.wav`: enemies.
- Two short rising tones (your own file is possible: `Enemy_InRange.wav`): an enemy in range of your ranged weapon.
  With a bow, blowpipe or energy weapon (13 metres), throwing weapon (7.5 metres) or mage staff (8 metres) in hand,
  an enemy sounds like this as soon as the heroine can hit it from where she stands without taking a step. With a
  melee weapon there is no such tone.
- `Chest.wav`: chests and barrels that are not opened yet.
- `Door.wav`: doors (of houses, towers) you can click.
- `Gold.wav`, `Potion_loop.wav`: gold and potions on the ground (continuous sound).
- `Item_Loop_Normal.wav`, `Item_Loop_Magic.wav`, `Item_Loop_Rare.wav`, `Item_Loop_Legendary.wav`: other items on the
  ground, by rarity (Legendary = unique items, set items, legendary items).
- `Soulstone.wav`: Resurrection Monoliths (continuous sound), activated or not. They are also in the surroundings list
  under "Chests and items" ("Resurrection monolith") and can be set as target.

The sound files of the objects (characters, doors, items, gold, potions, Resurrection Monoliths) were recorded at
different volumes; the mod raises them to a common level when loading (single sounds as loud as `Enemy.wav`,
continuous sounds a little below). `Chest.wav` and `NPC-Quest.wav` are exempt on request: they play at their original
volume. Each sound can be made louder or quieter on its own in the Accessibility menu (see above).

When you pick something up, the mod says what it was ("Picked up: Throw star"). Shift+V turns all these sounds on and
off (`[Sound] WorldSounds`).

Carrier Imp: X calls him (the game's key). The mod says "Carrier slave here" with direction and distance, and sets
him as the target in the surroundings list: Shift+J sends the hero to him and opens the player chest (if he stands in
front of the hero and the game shows the hint, J is enough). The mod reads the chest like the backpack (grid,
tooltips; tabs at the top: Inventory / chest). Once the chest has been opened and closed, he leaves ("Carrier slave
gone").

What the hint names: besides characters, chests, items and doors also Resurrection Monoliths ("Activate:
Resurrection monolith"), portals, the player chest, rune stones, altars, books, consoles and switches. On the gamepad
the game does not say what it means; the mod then names the nearest of these within a good 6 metres.

Interaction hint: when the hero stands close enough to something usable, the game shows a hint (gamepad: "Cross /
R1: Open"). The mod announces it with what the game means by it (the object under the mouse pointer; if the mod does
not know it, whatever is nearest the hero): "Open: Chest", "Talk: Merchant". For things the mod does not know (a well,
for example) only the word ("Use").

Cut scenes: during the intro, cut scenes, fades and the loading screen, all of the mod's sounds are silent
(characters, items, walls, guiding tone, ready chord). The mod recognises this by the black bars, the fade, or by the
game hiding its bar and the hero portrait while no window is open.

Combat arts and Divine Gift: when a combat art on a quick slot or the Divine Gift is ready again, a chord sounds and
the mod says "Pelting Strikes ready". B first says your health, then the state of all of them: "Health 120 of 186, 65
percent. Recharging: Divine Gift 258 seconds. Ready: Pelting Strikes" (the mod estimates the seconds from the game's
cooldown bar). If the hero has a shield, "Shield 40 percent" follows.

Buffs (combat arts on the buff slots, such as Battle Stance) last indefinitely in Sacred 2: the key of the buff slot
(6 to 8) turns the buff on or off; it does not run out. While it is on, it improves the hero but makes the
regeneration time of the other combat arts longer (Pelting Strikes: 2.3 seconds without, 3.2 seconds with Battle
Stance). When you toggle it, the mod says "Battle Stance on" or "Battle Stance off", and B gives the state: "Buff on:
Battle Stance". No class in Sacred 2 has mana or a similar power: combat arts only need their regeneration time.

Choosing a combat art: the game's keys 1 to 5 choose the combat art of that slot (it is cast with the right-click,
N). The mod announces the change: "Combat art 2: Pelting Strikes" or "Combat art 2: empty".

## In the game world: walls

Walls and obstacles within about 2.5 metres (inside houses only about 1 metre, otherwise it would rush from
everywhere there) sound as a soft wind (`Wall.wav`) from their direction, relative to the camera like the guiding
tone: louder the nearer, an octave lower behind you. Where there is a gap, it goes quiet. The obstacles come from the
game's navigation mesh. V turns the walls on and off (keyboard only; on the gamepad, R3 + D-pad left has been the cave
exploration since 2 December 2026).

## Windows in the game

The game's windows (Inventory I, World Map M, Combat Arts K, Logbook L, Attributes C) sit under a common bar of tabs:
Page Up / Page Down goes to the previous / next window, Escape closes. F6 repeats the current element.

### World map (M)

- Down / Up arrow: next / previous marker (the nearest first).
- Right / Left arrow: group: Everything, Quests, Traders and teachers, Travel, Enemies, Party.
- Home / End: nearest marker / the current one again.
- Enter: the marker becomes the target of the guidance.
- Shift+Enter: click the symbol: on an active teleporter, teleport there.

What the symbol shows is announced (for example "trader", "teleporter, Thylysium", "resurrection monolith, not
activated"), always with compass direction and distance. Quests come in three forms, the same with keyboard and
gamepad:

- Question mark: a quest you have not accepted yet. Only "question mark, side quest" (or main quest, class quest),
  without a name. The character offering it stands there.
- Exclamation mark: an accepted quest; the character you have to report to: "exclamation mark, Holdup".
- Quest target: an accepted quest; the place, enemy or item it is about: "quest target, The Stray Cat" (also "quest
  target: defeat", "quest area", "quest item", "quest place", "quest target off the map").

The names come from the game's data, also for symbols outside the visible part of the map. If the game has no title
for a quest, it is "quest target, side quest".

### Inventory (I)

- Tab / Shift+Tab: area: Backpack, Equipment, Filters and buttons.
- Arrows: in the backpack, cell by cell (an item covering several cells is one step); in the equipment, slot by slot.
- Home / End: first / last cell.
- Enter or J: left-click: take up an item (it then hangs on the mouse pointer) or put it down.
- N: right-click: use, equip.
- Backspace: put a taken item back in its place.
- Left Alt: turn comparing on or off (the game's key).

Comparing: in the game, left Alt is a switch; you do not need to hold it. While comparing is on, the game shows,
next to an item's tooltip, the tooltip of the equipped counterpart, for example the active weapon. The mod reads it
after the item: "Equipped: Hardened Blade of Hope, Level: 1, ... Damage, 24 - 28" (without the price). The game does
not work out any differences; it only shows both side by side. When you press Alt, the mod says "Compare on" with the
equipped counterpart, or "Compare off"; if there is nothing equipped to compare the item with, "Compare on, no
comparison for this item". This works in the backpack and in a trader's goods; equipped items themselves are not
compared. The game shows the line "Alt: Compare" in the tooltip even for items without a counterpart (a shield, for
example, when no shield is equipped). The switch stays on until you turn it off, even when the inventory is closed;
left Alt also toggles it in the game world, there without an announcement. After restarting the game it is off. When
toggling, the mod moves the mouse pointer off the item for a moment and back, because otherwise the game does not
always refresh the display.

Horse trader: the game shows his window next to the inventory ("Inventory, Buy"). On opening, the mod jumps straight
to the area "Horse trader" and announces the mount shown: name, level, values and price ("Nag, level 12, ..., Buy
12458 Gold"). The area has three lines: the mount; "Buy" with the price (plus "too expensive, you have ... Gold" if
your gold is not enough); and "Farewell" to close.

- Left / Right arrow: previous / next mount (on every line).
- Up / Down arrow, Home, End: choose the line.
- Enter: the line's button: buy, sell, close.
- F6: the line again.
- Tab: to the backpack, to the equipment and back.

After buying, the mod says "Bought: Nag, 10997 Gold, now ... Gold". You can own only one mount: as long as you have
one, the button for every mount shown becomes "Sell: your own mount, ... Gold"; only after selling it ("Mount sold,
... Gold, now ... Gold") can you buy another. Escape closes the window.

On the gamepad, the game's selection moves with the D-pad over the two arrows, "Buy" and "Farewell"; the mod says what
it is on, Cross presses the button (on an arrow: next or previous mount), Circle closes. In addition, R3 + L1 / R1
changes the mount directly, R3 + L2 / R2 goes through the three lines, R3 + Cross presses the line's button.

Open the horse trader with J (like Cross). If it was opened with Shift+J, the game leaves the tab bar "Inventory /
Buy" on screen after closing; the mod then ignores it, and the game world keys keep working.

At the end of the equipment come the weapon slots 1 to 5 ("Weapon slot 2, key F2, active, ..."; locked slots are
named too). A taken item can be put down there with Enter.

Weapon and shield in one weapon slot: a weapon slot has two hands, the weapon hand and the shield hand. A two-handed
weapon (tooltip "Two-handed", bows too) needs both. If there are two items in the slot, the mod first says both names,
then the values of the first and, after "and", those of the second: "Weapon slot 1, key F1, Tower Shield and
Steel-reinforced Hatchet, 29 of 33, ... and Steel-reinforced Hatchet, ...". This is how you equip both (tested in the
game on 4 December 2026 with the Shadow Warrior):

1. Make the weapon slot the active one (F1 to F5, also inside the inventory).
2. In the backpack, choose the one-handed weapon and press N, then choose the shield and press N (in either order).
   N always equips into the active slot: a shield into the shield hand, a weapon into the weapon hand. What was there
   goes to the backpack (into the first free cell). The mod says "Equipped: Tower Shield, Weapon slot 2, active, now
   Tower Shield and Cudgel".
3. A one-handed weapon on a slot with a two-handed weapon replaces it. A shield next to a two-handed weapon is not
   possible (N does nothing); nor is a two-handed weapon on a slot with weapon and shield: take one of the two out
   first.

Without making the slot active, use taking up and putting down: take the item with Enter, go to the weapon slot in
the equipment and press Enter. While you carry it, the mod says "fits" or "does not fit" at each slot and what is in it
("Weapon slot 3, key F3, does not fit, Enlightening Crusher"). A shield goes into the free shield hand ("Put down:
Tower Shield, Weapon slot 2, now Tower Shield and Cudgel"); if there is already a shield, the game swaps: "Put down:
Protector. Taken: Tower Shield". The old shield now hangs on the pointer; put it on a free backpack cell with Enter.
It works the same with a weapon. Enter on a slot with weapon and shield takes up the shield. Two one-handed weapons in
one slot did not work in the test (the second replaced the first).

Relics: relics protect against fire, ice, poison and magic. They go into the relic slots of the equipment, right after
the amulets (the game calls this area "Orb"). There are four sets of three slots each; only the active set works. The
mod announces each slot with set, slot and state: "Relic set 3, slot 1, active, Relic of the Antidote, ..." or "Relic
set 2, slot 1, not active, empty". Before the three slots of each set comes its button: "Relic set 2, button, not
active"; Enter makes the set the active one ("Relic set 2, button, active"). So you can prepare several sets for
different enemies and switch with one press. N (right-click) equips a relic from the backpack, or you take it up with
Enter and put it into a slot with Enter.

Weapon change: when you change weapons (F1 to F5 or the game's switch key), the mod says "Weapon 2: Impaler". For
this it briefly moves the mouse over the weapon slot and then back.

For every item the mod reads the game's tooltip: name, quantity, level, values, bonuses, set, price, and what the
mouse buttons do ("N: Use"). For this the mod moves the real mouse pointer onto the cell.

### Traders

At a trader, the backpack and the trader's goods are open at the same time. Tab switches between Backpack, Equipment,
"Trader, goods" and "Filters and buttons" (tabs Inventory / Buy, filters, "Farewell."). On opening, the mod says how
many items the backpack and the trader have. It reads the goods like the backpack (cell by cell, tooltip with price);
each area remembers its cell.

- Ctrl+Enter or Ctrl+J (in the backpack): quick sale: sells the item at once (the game's Ctrl+left-click).
- Enter, Tab to the trader, Enter: take up the item and put it down at the trader (sell it).
- Enter (in the goods): select one of the trader's items; the mod says "Selected: ..., buy for N Gold, Space buys".
- Space (in the goods): buy the selected item (the "Buy" button).

After every sale or purchase the mod says what it was and how your gold changed: "Sold: Dread, 12 Gold, now 173
Gold". Note: the game saves by itself when you close the trader. The player chest (of the Carrier Imp) works the same
way: "Player chest" is then the second area. The horse trader and the rune exchange have their own areas (see there).

### Blacksmith

Built from the game files and the program code; not yet tried at a real blacksmith. What has been checked is only
that the mod reads and works the game's window correctly (with a test copy of the real window). See also "Blacksmith:
socketing blacksmith arts" below, which was tested in the game.

The window is a list: Down / Up arrow next / previous line, Home / End first / last, F6 repeats, Enter or J clicks
the line. If the backpack is open next to it, Tab switches between Backpack, Equipment and "Blacksmith". The lines:

1. Item slot: "Item slot, empty. Select the item you want to modify." or "Item: name". You put an item in by taking
   it up in the backpack with Enter, switching to the blacksmith with Tab and pressing Enter on this line. Enter on
   the filled slot (while carrying nothing) takes it back.
2. Sockets of the item: "Socket 1 of 3, Bronze, empty". Kinds: Bronze (runes and blacksmith arts), Silver (rings as
   well), Gold (amulets as well), damage channel (trophies: Chunk of Lava, Ice Crystal, Poison Fang, Magic Pearl).
   While you carry something, you hear "fits" or "does not fit". Enter with a carried item sockets it. On a filled
   socket the mod reads the tooltip of the socketed item.
   Removing: Enter on a filled socket while carrying nothing. Only this socket's item comes back; those of the other
   sockets are lost, so the mod asks for confirmation ("Enter again confirms").
3. Three blacksmith arts (Whet, Anneal, Enhance; the mod calls them forge arts) with their values. Enter takes up the
   art, then Enter on an empty socket.
4. The values of the item.
5. "Forge, price N Gold" (appears only when there is something to forge; "too expensive" if your gold is not enough):
   Enter does the work.
6. "Farewell" closes; below it the game's help on sockets.

Whatever the game changes after a click (item put in, socket filled, price), the mod announces by itself. With the
gamepad the mod follows the game's selection (D-pad); R3 + L2 / R2 goes through all lines.

In every item tooltip the mod also announces the sockets, if the item has any ("2 sockets: Bronze empty, silver
filled"). This too has not yet been checked on an item with sockets.

Note: Shift+Tab also opens the Steam overlay, if it is turned on in Steam (Steam, Settings, In Game). If it is open,
another Shift+Tab closes it again.

### Combat arts (K)

- Right / Left arrow: aspect (for example Celestial Magic).
- Down / Up arrow: next / previous combat art: name, level or "not learned", tooltip (description, damage,
  regeneration).
- Tab / Shift+Tab: the combat art's modifications (tier, path, tooltip).
- Enter or J / N: left-click / right-click on the combat art or modification.

Putting a combat art on a quick slot (like an item): Enter on the art takes it up ("Taken: Pelting Strikes"). Right
arrow to the page "Quick slots", Down arrow to the slot; slots that take the art say "fits" (attacks on quick slots 1
to 5, buffs on the buff slots). Enter puts it down. Enter on the art's symbol in the list discards a taken art. The
digits 1 and 3 page to the previous / next tab in the game's windows, so the mod uses no digit keys here.

Modifications: each aspect has two skills. Skill points in them gradually give the aspect modification points
(announced with the aspect, for example "Aspect Celestial Magic, 0 of 3"). With one point you unlock a modification
of a combat art, which changes its effect (for example more damage, poison, area effect). Each combat art has three
pairs (tier 1 to 3, upper and lower path); from each pair you choose one, and the other is locked afterwards. Tab goes
through the modifications, Enter chooses the selected one.

After the three aspects, the Right arrow brings two more pages:

- Combos: combo 1 to 4 with tooltip. Enter opens a combo for editing; its slots then come first in the list ("Combo
  I, slot 1, empty", "locked").
- Quick slots: the five slots for combat arts (keys 1 to 5) and the three buff slots (keys 6 to 8), with what is on
  them, or "empty" / "locked".

Putting a combat art on a slot: Enter on the combat art (it hangs on the pointer: "Taken: Pelting Strikes"), Right
arrow to "Quick slots" or "Combos", choose the slot (slots that fit say "fits"), Enter ("Put down"). In the game,
combos first need the matching skill; the test hero's combo did not accept anything yet.

### Attributes (C)

- Right / Left arrow: tab: Attributes, Skills.
- Down / Up arrow: next / previous line.
- Tab / Shift+Tab: next / previous group.
- Home / End: first / last line.
- Enter: left-click: spend an attribute point, learn a skill.
- G: level, experience, experience missing to the next level, and gold ("Level 11, Experience 66976, another 21124 to
  level 12, Gold 29709"); on the gamepad R3 + Square.

G works like this only while the character window is open; there it does not trigger the Divine Gift. In the world, G
stays the Divine Gift.

Attributes: points to spend, the six attributes with value and tooltip ("can be raised" while points are left), then
damage and armour (by kind: Physical, Fire, Ice, Magic, Poison), regeneration penalty, character statistics and the
last enemy.

Skills: first the points to spend. Then the group "Learned skills" with its ten slots: "Constitution, level 3, can be
raised, slot 2 of 10" (then the effect from the tooltip), "Free slot, slot 3 of 10" or "Locked, from level 8, slot 4
of 10". Enter on a learned skill raises it by one point. Then the skills to choose from, by group (Combat Art Skills,
Offensive Skills, Defensive Skills, General Skills): "Riding, can be learned, Skill 1 of 5, level 1, ...". The state
is "can be learned" (Enter learns it; it goes into the next free slot), "cannot be learned" (not available at the
moment, such as the advanced skills of a group) or "learned already". After learning or raising, the mod announces the
remaining points and the line again. The mod gets a skill's name from its tooltip; so the very first time it comes a
moment after the group heading, and immediately after that (the names are stored in `Sacred2A11y-skills.txt` in the
game folder).

"Locked" on items: some bonuses of an item only work with a certain skill; the game shows only a symbol for it. The
mod names the skill: "Locked, needs the skill Ranged Weapons". If it does not know the name for a symbol yet, it just
says "Locked".

### Logbook (L)

- Right / Left arrow: Quests, Books, Statistics.
- Down / Up arrow: chapters and quests (the quest is opened and read in full: title, reward, story, goals with their
  state); books; character values and achievements.
- Enter: open the entry (a chapter shows its quests); on a quest, the guidance also follows it.

Enter on a quest makes its goal the target of the guidance ("Target set: End of a Journey - A New Journey Begins:
Inquisition Guard"). The mod takes what the game's quest data names, in this order: for a solved quest, the character
you hand it in to; otherwise a living character of the quest (one to defeat, to rescue, or one that drops something;
the nearest one, followed if it walks), a quest item, a place you have to reach, then the place where the quest data
puts a character of the quest who is not nearby yet (the missing son by the river), and last the character you hand
in to, or the quest giver. When the mod leads to such a place from the quest data, the target switches to the
character by itself as soon as it appears nearby ("Target set: The Runemaster's Son: ..."). If a character to be
rescued is already with you (within 8 metres, following the hero), Enter on the quest leads back to whoever is
waiting for them.

## Companions (minions)

Companions are summoned servants, the Carrier Imp, and characters who go with you in quests. Tested in the game with
the Carrier Imp; the mod recognises summoned servants and quest companions the same way, but that is not yet confirmed
in the game.

- Surroundings list: a group of their own, "Companions" (Right / Left arrow), with life, direction and distance. In
  "Everything", "companion" follows the name. Companions never count as enemies.
- Shift+B (gamepad: R3 + L3): "1 companion: Carrier Imp, life 30, south-east, 7 metres. Order: Stay at medium range,
  Attack individually".
- The mod reports when a companion is low on life and when it is gone.

Orders are given by the game itself, with three keys (tested in the game):

- Period (gamepad: Triangle): change the range: Stay near me, then Stay at medium range, then Spread out.
- Minus (gamepad: hold Triangle, not tested): change the attack mode: Attack individually or Attack as group.
- Comma (no gamepad button): show the current order.

The game shows the new order and the mod reads it ("Order: Spread out"). The order applies to all companions at once
and stays saved. Companions attack a single enemy if you click it with Ctrl held (not yet possible through the mod).
There is no "follow", "wait" or order to a single companion in the game.

Note: the # key (on a German keyboard, next to Ä) opens the game's console; while it is open, it swallows all keys.
Pressing # again closes it.

### Potions

When you take a potion (healing potion with Space, the others with their potion keys or on the gamepad), the mod says
which one it was and how many are left ("Light Potion of the Mentor taken. Works for 90 seconds. Left: 2"). Potions
that work for a while (Potion of the Mentor, Potion of Undead Death) are reported when they end ("Light Potion of the
Mentor: has worn off"), and the status key B gives the time left ("..., still 45 seconds"). As far as its files show,
the game itself shows sighted players no duration; the mod works it out from the game data (90 seconds on the first
difficulty level). On higher difficulty levels small potions work for less time, and then the message comes too
late. Selling, dropping or moving potions in a window does not trigger an announcement.

Equipment and healing potions for companions: in Sacred 2 you cannot give companions equipment; the game has no
window for it. You cannot give them a healing potion either, but according to a game tip, a healing potion you take
yourself (Space, on the gamepad the potion button) heals the quest companions too. After a healing potion, the mod
announces the companions' life and the number of healing potions left ("Light Health Potion taken. Tim Nightowl, life
72. Left: 10"). At full health the game does not use up a potion.

## Name field

On the name field you type directly. The suggested name is selected and is replaced by the first letter you type.
Every letter is announced; Backspace and Delete say what was deleted; Left / Right arrow, Home and End say the
character at the cursor.

## Key bindings in the options

Enter on a key binding: the mod says "Press the new key", and the next key goes to the game. Then the new binding is
announced. Escape cancels.

## Gamepad

The game runs the menus with the gamepad itself. The mod reads what gets the focus, and takes the D-pad directions
like the arrow keys (all elements in order). In the game's windows (inventory, combat arts, attributes, logbook), on
the other hand, the D-pad moves the game's selection, and the mod says what it is on.

State on 29 November 2026, tested with a test gamepad (not a real one):

- While the game is controlled by the gamepad, the mod sends no mouse events (otherwise the game switches to mouse,
  rebuilds its windows and crashes at the next mouse event).
- Inventory, trader's goods, chest: with the gamepad the game has a selection of its own (D-pad) and shows its
  tooltip. The mod says the slot and reads the tooltip, with the gamepad buttons ("Cross: Use", "Triangle: Drop"; the
  names come from the button symbols the game is showing). Details below under "Inventory with the gamepad". Trader
  and chest have not yet been tested with the gamepad in the game.
- Switching between gamepad and keyboard while a window is open: the game has a bug here that could end it ("pure
  virtual function call"). The mod catches it; the log then has a line "Guard: ...".
- Not yet built for the gamepad: attacking the entry chosen in the surroundings list (Cross takes the target the game
  chooses).

### Mod functions: hold R3 and press a button

R3 is the right stick pressed as a button. First press and hold R3, then the second button. While R3 is held, the
game does not get the other buttons (R3 + Square does not trigger a combat art, R3 + L1 does not open the map). R3
alone, pressed briefly, keeps the game's function: reset the camera (facing north); the game gets the press when you
let go.

- R3 + Square: health and status; in the character window: level, experience, gold. Keyboard: B; in the character
  window G.
- R3 + Cross: the chosen entry of the surroundings list, or the chosen marker of the map, becomes the target of the
  guidance. Keyboard: Enter.
- R3 + Circle: announce the target: name, direction, distance; with no target in a cave: the state of the
  exploration. Keyboard: Shift+End.
- R3 + Triangle: clear the target; with no target in a cave: pause the exploration. Keyboard: Backspace.
- R3 + L1 / R1: previous / next group (world: surroundings list; map: marker groups). Keyboard: Left / Right arrow.
- R3 + L2 / R2: previous / next entry of the group (held: keeps paging). Keyboard: Up / Down arrow.
- R3 + D-pad up: the current entry again. Keyboard: End.
- R3 + D-pad down: the direction the camera faces (world only). Keyboard: Home.
- R3 + D-pad left: cave exploration on / off (world only); a paused exploration goes on. Keyboard: Shift+G.
- R3 + D-pad right: the game's last message. Keyboard: Ctrl+F6.
- R3 + L3: companions and their order. Keyboard: Shift+B.

In the game's windows, R3 + D-pad up repeats the current announcement (inventory, combat arts, attributes, logbook);
R3 + Square, Circle, Triangle and D-pad right work everywhere.

To turn this off: `[Gamepad] Modifier=0` in `Sacred2A11y.ini`.

### Blacksmith: socketing blacksmith arts

Tested in the game on 29 November 2026 at the Master Blacksmith (keyboard and test gamepad). His window has the tabs
Inventory, Buy and Blacksmith; the blacksmith area is to the right of the backpack.

How it goes: put an item into the item slot, take up one of the three blacksmith arts (Whet, Anneal, Enhance), put it
on a socket of the item, then "Forge" for the announced price. Afterwards the item is back in the backpack, and the
mod says "Forged: 588 Gold, now 5894 Gold".

Which socket takes what (the mod says it with every socket):

- Damage channel: trophies only, no blacksmith art. An item that has only damage channels can be put in, but not
  forged; the mod then says "None of this item's sockets takes a forge art".
- Bronze: runes and blacksmith arts. Silver: rings as well. Gold: amulets as well.
- Which sockets an item has is in its tooltip ("2 sockets: silver empty, damage channel empty").

Gamepad:

- On opening, the selection is on the item slot. To its left are the three blacksmith arts one below the other, to its
  right the sockets one below the other, below them "Forge" and "Farewell".
- Cross on the empty item slot goes to the backpack. There, Cross on the item: it hangs on the pointer and the game
  jumps back; Cross again puts it in.
- D-pad left to the blacksmith arts; Cross takes one up ("Taken: Forge art Anneal"; the sockets are announced with
  "fits" / "does not fit"). D-pad right to the sockets (up / down between them); Cross puts the art in.
- D-pad down to "Forge, price ... Gold"; Cross forges.
- R3 + L2 / R2 goes through all lines (also the item's new values, which the game's selection does not reach); R3 +
  D-pad up repeats.

Keyboard:

- In the backpack, Enter on the item, Tab to "Blacksmith", Enter on the item slot.
- Down arrow to a blacksmith art, Enter takes it up; Up arrow to the socket, Enter puts it in.
- Down arrow to "Forge, price ... Gold", Enter forges.
- Enter on a filled socket removes what is socketed (Enter twice: the items of the other sockets are lost).

### Combo master: rune exchange

The Combo Master (in the surroundings list "Zamanar, combo master", in the hint "Merchant: Zamanar, combo master")
exchanges runes: you hand over up to four runes of your own, choose the rune you want by class, aspect and combat art,
and buy it. The more runes you hand over, the cheaper: with one rune 125,000 gold, with two 25,000, with three 5,000
(seen in the game on 29 November 2026; four runes not tried). His window has three tabs: Inventory, Buy (his goods)
and Combo Master (the rune exchange, to the right of the backpack).

The mod reads the rune exchange as a list of nine lines: rune slots 1 to 4, Class, Aspect, Combat art, Buy with the
price, "Farewell". Changes are announced ("Rune slot 1 of 4, Familiar. Buy: Scything Sweep for 125000 Gold, 1 rune
given, too expensive"), a purchase with "Bought: rune ..., ... Gold, now ... Gold".

Keyboard:

- In the backpack, Enter on a rune takes it up. Tab switches to the area "Rune exchange" (Backpack, Equipment, Rune
  exchange, Filters and buttons). Enter on an empty rune slot puts it in, Enter on a filled one takes it back.
- Up / Down arrow goes through the lines, Home / End to the first / last.
- On Class, Aspect and Combat art, Left / Right arrow choose the previous / next one; changing the class resets
  aspect and combat art; everything is announced.
- Enter on "Buy" buys the rune; the runes you handed over are gone afterwards.
- The keys 1 and 3 change the window's tabs.

Gamepad:

- L1 / R1 change the tabs. On the Combo Master tab the D-pad moves the selection through the rune slots, the arrow
  buttons of class, aspect and combat art, and the buttons at the bottom.
- Cross on an empty rune slot goes to the backpack. There, Cross on a rune ("Cross: Transfer"): it hangs on the
  pointer, and the game jumps back to the rune slot. Cross again puts it in. Cross on a filled slot takes it back.
- Cross on an arrow button chooses the previous or next class, aspect or combat art.
- R3 + L2 / R2 goes through all nine of the mod's lines, R3 + D-pad up repeats the line.

### Weapons, combat arts and potions with the gamepad

Tested in the game on 29 November 2026 with the test gamepad.

- L2 briefly: next weapon slot. The mod says the slot and the weapon ("Weapon 3: Enlightening Crusher"). On the
  gamepad the game shows no tooltip for this, so the mod remembers the names: of every item you put into a weapon slot
  (Cross on the item in the backpack, or take it up and put it down in the weapon slot), and of every weapon slot you
  move to in the inventory. The names are stored in `Sacred2A11y-weapons.txt` in the game folder and are there again
  at once after a restart. Only for a weapon whose name the mod has never seen (equipped before this feature existed)
  does it say a general word for the kind ("Great hammer"): then open the inventory once and move to the weapon slot.
- Hold L2 and briefly press a second button to choose the weapon slot directly: R1 = weapon 1, Triangle = weapon 2,
  Circle = weapon 3, Cross = weapon 4, Square = weapon 5 (locked slots do nothing). Let go of the second button
  first, then L2.
- Cross attacks with the weapon.
- R2 briefly: next combat art ("Combat art 2: Scything Sweep"). Square triggers the chosen combat art.
- Hold R2 and briefly press a second button to choose a combat art for as long as you hold: L1 = combat art 1,
  Triangle = 2, Circle = 3, Cross = 4, Square = 5. When you let go of R2, the choice jumps back to the previous one
  (both are announced). Whether the art is triggered at once is not tested without enemies.
- D-pad right: buff on or off. D-pad up: Divine Gift.
- D-pad down: pressed briefly calls the mount; held, the Carrier Imp with the player chest (both reported by the
  player, not checked with the test gamepad). The mod says "Carrier slave here" with direction and distance.
- D-pad left briefly: takes the chosen potion (in the inventory, the potion slot marked "chosen").
- Hold D-pad left and briefly press a second button to take that slot's potion at once and make it the chosen one:
  Circle = potion slot 1, Cross = 2, Triangle = 3, Square = 4, R1 = 5, L1 = 6. Only tap the second button: if it
  stays pressed, the game takes about four potions per second. A healing potion is not used up at full health.

### Inventory with the gamepad: equipping and changing equipment

Create opens the inventory, Circle closes it. The D-pad moves the game's selection; the mod announces every step. On
the left is the backpack, to the right of it the equipment (armour pieces, rings, amulets, below them the relic sets),
further right at the bottom the weapon slots and the potion slots, below the backpack the buttons. When you change
area, the mod names it ("Equipment", "Weapon slots", "Potion slots", "Backpack").

- In the backpack, the selection jumps from item to item; empty cells are skipped. The tooltip is announced, with row
  and column at the end. The mod decides the steps (the game itself takes the "nearest" item, which is unpredictable
  with items of different sizes and often does not lead back): left and right go along the row, up and down along
  the column, to the next item. For an item covering several cells, the cell by which you entered it counts, so the
  opposite direction always leads back to the previous item. If there is nothing more in the row or column, it moves
  on to the next item further in that direction; if there is none either, the selection leaves the backpack (right to
  the equipment, down to the buttons), or the mod says "Edge". The same applies to a trader's goods and the player
  chest.
- Everywhere in the inventory (also between equipment, weapon and potion slots, where the game decides the steps),
  the opposite direction right after a step leads back to where the step began.
- Equipment slots are announced by name: "Head, empty" or "Chest, Tunic, ...". Likewise "Weapon slot 1, active,
  Tower Shield and Steel-reinforced Hatchet, ..." (with weapon and shield, first both names, then the values,
  separated by "and") and "Potion slot 4, empty".
- Weapon and shield in one weapon slot: as with the keyboard (see "Weapon and shield in one weapon slot" above), but
  with Cross pressed briefly instead of N. Make the slot active in the world with L2 beforehand, then in the backpack
  press Cross briefly on the one-handed weapon and Cross briefly on the shield. The mod says "Equipped: Accelerating
  Gladius, Weapon slot 2, active, now Tower Shield and Accelerating Gladius".
- Relics (tested in the game on 29 November 2026 with the test gamepad): the four relic sets are below the amulets,
  each row with the set's button on the left and its three slots to the right. Announced as "Relic set 3, slot 1,
  active, Relic of the Antidote, ..." or "..., not active, empty"; only the active set works. Cross on the button
  ("Relic set 1, button, not active") makes the set active, and the mod announces it again with "active". Cross
  briefly on a relic in the backpack puts it into the first free slot of the active set ("Equipped: Relic of the
  Antidote, Relic set 2, slot 1, active"). Cross briefly on a filled relic slot takes the relic up ("Taken: ...");
  then go with the D-pad to another slot ("fits") or into the backpack and put it down with Cross. After putting it
  down, the game's selection is often on an element other than the target; the mod says which.
- If a press on the D-pad moves nothing, the mod says "Edge".
- Equipping: Cross briefly on an item in the backpack (the tooltip then says "Cross: Equip"). The game puts it in the
  matching slot; what was there is afterwards in its place in the backpack. The mod says "Equipped: Bracers, Arms" and
  then the item that is now under the selection (the old piece). If "Cross: Equip" is missing from the tooltip, the
  heroine cannot equip the item. For potions it says "Cross: Use".
- Putting down at a chosen place: hold Cross (about a second) to take the item up ("Taken: ..."). Then the selection
  moves cell by cell in the backpack ("row 12, column 9, free" or "taken") and jumps from there to the slots that
  take the item ("Weapon slot 2, fits, ..."). Cross puts it down there, Circle puts it back.
- Taking off an equipped piece without a replacement: still open. The tooltip on the slot says "Cross: Hold: Move",
  but in the test with the test gamepad, holding Cross there did not take the piece up. Swapping works for sure:
  equip the new piece from the backpack with Cross.
- Triangle, according to the tooltip, drops the item on the ground; holding Triangle takes it apart (Scrap); neither
  is tested in the game. L3 toggles comparing ("Compare on" / "off"); while it is on, "Equipped: ..." with the
  equipped counterpart follows the tooltip.
- R3 + D-pad up repeats the last announcement.

### Combat arts, attributes and logbook with the gamepad

Open the game menu with Create (inventory); L1 / R1 switch between Options, Attributes, Inventory, World Map, Combat
Arts and Logbook; Circle closes. In these windows the game has a selection of its own, moved with the D-pad. The mod
announces what the game has selected, with its tooltip.

Combat arts: on opening, the selection is on combo 1. The combos are on the left one below the other, to their right
the five combat arts of the aspect, below them the quick slots (down or left from combo 4 or the lowest combat art).

- L2 / R2: change the aspect ("Aspect Celestial Magic, 0 of 3, 5 combat arts"); the selection jumps to combo 1.
- Cross on a learned combat art takes it up ("Taken: Pelting Strikes"). Then go to a quick slot or combo slot (slots
  that fit are announced with "fits") and put it down with Cross ("Put down: ...", the slot is announced again).
  Circle puts the taken art back.
- Cross on a combo opens its slots ("Combo I: slots open, left of the combos"); D-pad left leads into them.
- The game shows no tooltip for quick slots; slot, key and the art on it are announced.

Attributes: the game's selection goes over the plus buttons of the attributes ("Strength 27, can be raised" with
tooltip); Cross spends a point, and the mod says the new value and the points left. To the right are the buttons of
the enemy info. L2 / R2 switch between attributes and skills; there the selection goes over the learned slots and the
skills to choose from, announced as with the keyboard ("Riding, can be learned, Skill 1 of 5", then the tooltip).
Cross learns or raises.

- The game's selection does not reach damage, armour, character statistics and enemy info. For these: R3 + L2 / R2
  previous / next value of the mod's list, R3 + L1 / R1 previous / next group. With the gamepad there are no tooltips
  in this list.

Logbook: L2 / R2 switch between Quests, Books and Statistics (announced). In the quests, the D-pad moves the
selection; the mod announces each quest with its state and number ("Michel, the Blacksmith's Apprentice, quest chain:
Tutorial Blacksmith, 6 of 14"). In the game, the text on the right always belongs to the quest opened last (announced
with "opened"), not to the one selected. Cross on a quest opens it: the mod then reads its page (difficulty, reward,
text, goals), and the mod's guidance follows it ("Target set: ...").

- Chapters: the logbook sorts the quests into chapters; the class quests are in a chapter of their own (chapter 11
  for a Shadow Warrior). On opening, the mod says which chapter is shown ("Quests, chapter 11, 1 quest, 2 chapters,
  D-pad left: change the chapter"). D-pad left goes from the quests to the chapters, up / down changes the chapter
  there (it is shown at once, and the mod names its quests: "Chapter 1, 19 quests: Back!; Levied Tax; ..."), D-pad
  right goes back into the quests of the chosen chapter. If the logbook suddenly shows only a few quests, it is on a
  different chapter.
- Books: D-pad up / down chooses a book; the mod names it ("Trolls, monster lore, 3 of 4") and reads it in full.
  Cross reads the chosen book again from the start.
- Statistics: on opening the tab, the mod says what there is ("Statistics, 16 values, 49 achievements, 3 reached,
  points: 30"). D-pad up / down reads the entries in order (first the values such as level, experience points,
  survival bonus, time played, then the achievements with description, points and "not achieved"); D-pad right jumps
  to the first achievement, left back to the first value. R3 + L2 / R2 also still goes through the list, R3 + L1 / R1
  changes the tab, R3 + Cross works like Enter.

### World map with the gamepad

L1 opens the map, Circle closes it. The game has a crosshair in the middle of the screen there: R2 puts the next
marker under it, L2 the previous one (L2 is not in the game's button bar); the left stick moves the map. The mod
announces the marker under the crosshair as soon as the map stands still ("quest target, Holdup, north-west, 105
metres, 9 of 42"; quests in the same three forms as with the keyboard: question mark without a name, exclamation mark
and quest target with the quest's name). With R2 / L2 the game does not go through all markers, only through those it
considers selectable.

- Cross alone belongs to the game: on an active teleporter or Resurrection Monolith you travel there; on a quest
  symbol the game tracks the quest in the compass, and the mod also sets the target of the guidance ("Target set:
  quest target, Holdup"). The game cannot set a marker of your own.
- R3 + Cross sets the target of the guidance to the chosen marker without the game doing anything.
- R3 + L1 / R1 changes the group (Everything, Quests, Traders and teachers, Travel, Enemies, Party), R3 + L2 / R2
  pages through the group. This is the mod's list with all markers; the game's crosshair does not move, and with the
  gamepad this list has no quest names.

## Settings (Sacred2A11y.ini)

- `[Speech] Backend` = auto | nvda | sapi | log
- `[Speech] Language` = auto | de | en | fr | es | it | ru | pl | hu (auto follows the game's language in Steam)
- `[Menu] SpeakHover` = 1: also say what the mouse points at
- `[World] Directions` = compass (compass points, default) | camera (ahead, left, behind and so on)
- `[World] CrossKey` = 1 | 0: J works like Cross on the gamepad (0: J works the old way of Shift+J)
- `[World] CrossHint` = 1 | 0: the interaction hint as on the gamepad (0: for what the mouse pointer is on)
- `[World] DirectOrders` = 1 | 2 | 0: Shift+J gives direct orders (2: items too; 0: always a mouse click)
- `[World] WallSounds` = 1 | 0, `[World] WallVolume` = 0 to 100 (default 60): starting values for the walls, until
  the Accessibility menu has its own
- `[World] ExploreGuide` = 1 | 0: cave exploration on at the start (Shift+G or R3 + D-pad left toggles)
- `[A11y.Volumes]`: written by the Accessibility menu (`Master`, `All`, per sound e.g. `Container=100` and
  `Container.On=1`)
- `[Sound] Volume` = 0 to 100 (default 80): starting value of the overall volume, until the menu has its own
- `[Sound] WorldSounds` = 1 | 0: characters, enemies, chests, items audible (Shift+V toggles)
- `[Sound] ObjectVolume` = 0 to 200 (default 100): starting value for the object sounds' volume
- `[Gamepad] Modifier` = 1 | 0: the R3 combinations of the mod
- `[Update] Check` = 1 | 0: look for a new version of the mod at each game start
- `[Debug] Log` = 0 | 1 | 2 (2 = detailed)

## If something goes wrong

Send `Sacred2A11y.log` from the game folder (and the two previous logs, `.prev` and `.prev2`) and a dump
(Ctrl+Shift+F6).
