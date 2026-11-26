# Spielwelt: was die Mod liest (Forschungsnotizen)

Stand: 24.11.2026, Steam-Remaster `CL22247_RelWithDebInfo`. Alles hier wurde im laufenden Spiel geprüft (Testheld,
Kloster des Lichts). Werkzeuge: `tools/s2mem.py` (liest den Speicher des laufenden Spiels, nur lesend),
`tools/s2near.py` (Figuren um den Helden mit Winkel zur Kamera), `tools/s2re.py` (statische Analyse der exe).

## Positionen

- Struktur (Objekt + 0x18, auch `getHeroPosition`): `int32 sx, int32 sy, int8 layer, 3 Byte Füllung, float px, py, pz`.
- Ein Sektor ist **3200 Einheiten** groß (beim Überschreiten springt px von 3189 auf 3 und sx um 1).
  Globale Koordinate = `sx * 3200 + px`, `sy * 3200 + py`; `pz` ist die Höhe.
- Die Navigationsdaten (`pak\navidata.zip`, `XXX_YYY_B0_navi.obj`, binär: `Sect`, `Graf`, `GrNd`) haben dieselben
  globalen Koordinaten (Wegpunkt-Graph). Grundlage für die Wegsuche später.
- Größe: Eine Wache ist laut `logicBox` 73 Einheiten hoch → etwa **40 Einheiten pro Meter**. Der Held rennt rund
  134 Einheiten pro Sekunde.

## Wegenetz (`pak\navidata.zip`)

- Je Sektor und Ebene eine Datei `SSS_TTT_B0_navi.obj` (B0 = Oberfläche; D1/D2 vermutlich Höhlen-Ebenen, Zuordnung
  zu `Pos.sz` noch ungeprüft). Abschnitte mit 4-Zeichen-Kennung, Version, Größe: `Sect`, `Graf`, `GrNd`, `GrEd`, `Mesh`.
- `GrNd`: Anzahl, dann je Knoten `uint32 id, float x, Höhe, y` (Weltkoordinaten, ~230 Knoten je Sektor, ~5 m Abstand).
- `GrEd`: Anzahl, dann je Kante `uint32 von, nach, Kosten` (Kosten = Länge × 16). Bit 31 einer ID markiert einen
  Knoten im Nachbarsektor und gehört nicht zur ID (auch bei den Knoten selbst maskieren).
- `Mesh`: das begehbare Netz (noch nicht gelesen; Grundlage für Wände/Radar).
- Geprüft: A* vom Start im Kloster zum Tor, 17 Knoten, 43 m, durch den Hof; im Spiel geführt bis „Angekommen“.

## Kamera

- Tasten des Spiels: A/D drehen die Kamera, W/S laufen vor/zurück in Blickrichtung, U/O seitwärts. F7 = Speichern
  (bei Tests nicht drücken), F8 = Heimteleport, Bild hoch/runter = Zoom.
- `cCameraController` (gefunden über seine RTTI-vtable und einen Zeiger in `.data`, zurzeit `exe+160ae28`):
  `+8` = cos(Winkel), `+0xC` = sin(Winkel). Blickrichtung am Boden = (−sin, cos), rechts = (cos, sin).
  Geprüft: W läuft entlang (−sin, cos), O entlang (cos, sin).
- `cCameraIngame2 + 0x7C` ist der Winkel selbst (Bogenmaß). `+0x10` Blickziel (Position = Held + 8 Höhe), `+0x28`
  Auge, `+0x78` Abstand (Zoom, 591,5), `+8` Zeiger auf den `cCameraController`.
- **Welt → Bildschirm** (`cCameraController`): `+0x8`, `+0x18`, `+0x28` rechte, obere und hintere Achse der Kamera
  (Zeilen zu 4 float), `+0x38` Auge in Sektor-Koordinaten, `+0x48` die View-Matrix, `+0x108` / `+0x11C` x- und
  y-Faktor der Projektion (1,732 = 60° waagerecht; 3,079 = ×16/9), `+0x188` das Auge als Position (Sektor + Ort; die
  Render-Koordinaten gelten im Sektor des Auges). x = d·rechts, y = d·oben, Tiefe = −d·hinten; ndc = x·Px/Tiefe,
  y·Py/Tiefe. Geprüft: Held → Bildmitte; Klick auf den Punkt 200 Einheiten neben dem Helden lief dorthin (±3).

## Eingabe

- Das Spiel importiert `DirectInput8Create` (über die Mod), ruft es aber nie auf: Maus und Tastatur kommen über
  Windows. Mausklicks der Mod sind deshalb `SendInput`. Die Welt nimmt den Zeiger aus `GetCursorPos` (SetCursorPos
  genügt zum Zielen); die Oberfläche (RmlUi) hovert nur bei echten Mausereignissen. Ein Klick, dessen Drücken und
  Loslassen im selben Bild ankommen, geht im Inventar verloren.
- Die gültige Tastenbelegung steht in `scripts\keybindings.txt` (`binding_x = KEYBOARD_BUTTON_K | GAMEPAD_…`), die
  das Optionsmenü schreibt; die `key_bindings`-Tabelle in `options.txt` gilt nicht (dort Kampfkünste = E, im Spiel K).
  Frei sind u. a. B, E, J, N, V.

## Weltkarte

- `ingame_WorldMap.rml`: Symbole in `#worldmap-static-icons` und `#worldmap-dynamic-icons`, Art als Klasse
  `icon-<art>`, der Held `icon-self`. Der Layout-Versatz eines Symbols ist in Kartenpunkten (Zoom/Verschieben per
  Transform ändern ihn nicht): Kartenpunkt x = Welt x / 100, y = 2048 − Welt y / 100 (an zwei Orten geprüft).
- Quest-Namen zeigt die Karte nur beim Durchschalten mit dem Gamepad (`#worldmap-controller-label`).

### Kameraoptionen (Optionen → Gameplay → Kamera)

- **Verfolgerkamera** (`cameraConfigFollow`, beim Spieler aus): Aus = die Kamera dreht nur mit A/D, Laufen mit
  W/S/U/O ändert den Winkel nicht (gemessen). An = U/O/S schwenken die Kamera hinter den Helden (U drehte etwa 100°),
  „vorn“ verschiebt sich ständig. Empfehlung: aus.
- Drehgeschwindigkeit 0,1–5 (Spieler: 3, sehr schnell), Zoom, Kollision, Achsen umkehren. Kein eigener
  Draufsicht-Modus; Herauszoomen (Bild runter) macht den Blick steiler.
- Geänderte Optionen gelten erst nach **„Änderungen übernehmen“** (letzte Schaltfläche, nach „Einstellungen
  zurücksetzen“). Die Mod warnt noch nicht, wenn man ohne Übernehmen geht.
- `options.txt` enthält `binding_camera_looknorth` (nicht im Menü); Spieltext „Stick-Taste: nach Norden“.

### Gamepad (abgeleitet, nicht im Spiel geprüft)

Aus `Remaster/ui/Global/Prompts/PlaystationPrompts.rcss` (Symbol je Aktion) und `scripts/keybindings.txt`:
linker Stick laufen; rechter Stick Kamera/Zoom; Kreuz Angriff/Benutzen (auch R1); Quadrat Kampfkunst; L2 Waffe
wechseln; R2 Kampfkunst wechseln; Steuerkreuz links Trank, hoch Göttliche Gabe, rechts Buff; Create (SELECT) Inventar;
Options Spielmenü; R3 vermutlich Kamera nach Norden; L3 Info/Vergleichen. Menüs: Kreuz bestätigen, Kreis zurück,
L1/R1 Reiter, Dreieck zurücksetzen/ablegen. Der Spieler meldet Kreis = Tränke und Steuerkreuz runter = Pferd rufen
(nicht in den Symbolen); mit einem Tasten-Log der Mod im Spiel prüfen.

## Figuren (`cEntityCreature`)

| Feld | Bedeutung |
|---|---|
| `+0xA0` | Referenz (Index im Vektor des Objektmanagers) |
| `+0xB0` | itemtype (`scripts\shared\itemtype.txt`) |
| `+0x140` | Kreatur-Nummer (`scripts\server\creatures.txt`, `id`) |
| `+0x15C` | Fraktion **jetzt** (Quests ändern sie; Held 8 = `FACTION_HERO_GOOD`) |
| `+0x1B0` | Gesundheit (float; Held bei Erstellung 143) |
| `+0x1D8` | Nummer der Aufgaben-Figur (`quest.txt`, `createTaskCreature(N, …)`), sonst 0 |

Feindlich: `scripts\server\faction.txt`, `addFactionRelation { id1, id2, relation = "FRT_ENEMY" }` (482 Paare),
gegen die Fraktion des Helden.

## Namen

- `locale\<sprache>\global.res` (vollständig entschlüsselt, `tools/s2texts.py`): `L10C`, Version 0x102, n (160 336),
  m (65 454); `uint32[n]` (sortiert, Zweck unklar); m Einträge `{uint32 Schlüssel, uint32 Bit-Versatz, uint32 Länge
  in Zeichen}`; Huffman-Baum (Anzahl, Knoten `{uint16 Kind0, uint16 Kind1, uint32 Zeichen}`, Wurzel = Knoten 0, Blatt
  ohne Kinder); dann der Bitstrom, je Byte vom niedrigsten Bit an, Bit 0 = Kind0. Der Schlüssel ist die zehnstellige
  Zahl der Oberfläche („0798219183“ = „Quests“).
- Die Mod nimmt Texte über `Rml::GetSystemInterface()->TranslateString("<Schlüssel>")`; das liefert aber nur einen
  Teil (27 000 der Texte) – für alles andere den Entschlüsseler.
- Spielbegriffe aus der Tabelle: Wiederbelebungspunkt auf der Karte (`icon-respawnstone`) = **Seelenstein** (98 Steine
  mit diesem Namen; „Du bist gestorben und am zuletzt aktivierten Seelenstein auferstanden.“, englisch „resurrection
  monolith“). „Du kannst dich über die Weltkarte jederzeit zu einem aktiven Teleporter … teleportieren.“
- Schlüssel sind ein Hash `h = h * 113 + Byte` über ein Präfix und eine Dezimalzahl. Präfix-Hashes (durch Abgleich
  gefunden, nicht das Präfix selbst):
  - Aufgaben-Figuren: **2669135773** + Aufgaben-Nummer (5149 von 5210 vierstelligen Nummern haben Text)
  - alle Kreaturen: **3380293674** + Kreatur-Nummer (1599 von 1886)
- Beispiel: Kreatur 132 → „Wolf“, Aufgabe 2981 → „Wache der Inquisition“.

## Navigationsnetz: Ebenen und Hindernisse

- Ebenen: `B0` = Oberfläche (Pos.sz 0), `D1`/`D2` = Höhlen-Ebenen (6385 Dateien: 2417 B0, 632 D1, 140 D2). Die Höhlen
  liegen in **denselben Weltkoordinaten** wie die Oberfläche darüber (z. B. `017_025_D1`: x 54400–56704, y 79737–83141).
  Zuordnung Pos.sz = N ↔ `DN` ist angenommen, im Spiel noch nicht in einer Höhle geprüft.
- `Mesh`: Kopf (Anzahl, Sektor-Kennung, Begrenzungsrahmen), dann je begehbarem Bereich die Unterabschnitte `LMap`,
  `ILnk`, `OLnk`, `IObs`, `OObs`, `Shps` (je 4 Zeichen, Version 1, Größe, Anzahl).
- `IObs` / `OObs`: Hindernis-Umrisse. Anzahl, dann je Umriss `uint32 n` und n Punkte `(x, Höhe, y)` in
  Weltkoordinaten (meist n = 2, also ein Segment). 018_027 hat 1818 Segmente; der Startpunkt des Testhelden liegt
  4 Einheiten neben dem Rand des Kristallbrunnens. Grundlage für die Wandtöne (`src/walls.cpp`).

## Fenster: weitere Befunde

- Charakterwerte (`ingame_Attributes` + `ingame_damageArmorPanel`): Attribut-Werte mit IDs (`strength` …), Plus-Knöpfe
  `*-learn-button` (`:disabled` ohne Punkte), Tooltip `atribute_Tooltip` nur bei echtem Darüberfahren. Fertigkeiten
  dynamisch: `#skill-slots` (`skill-slot-locked` mit Stufe), `#available-skills-container` → `skill-group` →
  `skill-icon-frame` (`img.skill-icon.not-available`), Tooltip `skill_Tooltip`.
- Kampfkunst-Schnellplätze: zweites `hud_taskBarActionSlots` (das mit `hudSlotCA`), `slot-0..4`, Kunst als
  `img.icon-combatart sprite="se_co_schlaghagel"` mit `progress#slot-N-gauge.cooldown-gauge` (Abklingzeit 0..1);
  Buff-Plätze `slot-r-0..2` in `hud_taskBarCenter`, Göttliche Gabe `#god-spell` mit `progress#god-spell-gauge`.
- Eine Kampfkunst nimmt ein Linksklick auf (sie hängt dann in `mouse_Inventory` als `img.item-icon` mit `sprite`),
  ein Klick auf einen Platz legt sie ab; passende Plätze haben die Klasse `usable`. Ziehen (Drücken–Bewegen–Loslassen)
  geht nicht.
- Kombos im Kampfkunst-Fenster: `combo-button-1..4`, ein Klick öffnet `#combo-edit-panel` mit `combo-edit-button-1..4`
  (gesperrte `:disabled`), Tooltip `combo_Tooltip`. Ablegen von Schlaghagel beim Testhelden: nicht angenommen.
- Händler: `trader_Topbar` (Reiter Inventar / Kaufen), `trader_items` mit demselben Raster wie der Rucksack
  (`background-grid`, `inventory-container`, scrollbar), `#buy-button` mit `#price-value`. Schmied
  (`trader_blacksmith`), Pferdehändler, `trader_combomaster` = im Spiel „Runentausch“.
- Weltkarte: Symbole liegen unter einer Transformation (Zoom/Verschieben); die Bildschirmposition ergibt sich über
  `Element::Project` (zwei Punkte → Maßstab und Versatz). Quest-Symbole haben `.interactable` und
  `onclick="QuestIconClick(n)"`. Den Quest-Namen schreibt das Spiel bei **echtem** Darüberfahren der Maus in
  `#worldmap-controller-label` (ein künstliches `mouseover` reicht nicht); E schaltet durch die Markierungen.
  Spieltext: „Klicken zum Teleportieren“.

## Objekte, Beute, Questgeber (Stand 25.11.2026)

- `cObjectMgr` hat zwei Listen: **+0x38** (Figuren und Gegenstände, Referenz = Index) und **+0x70** (Weltobjekte,
  eigene Nummern: `cEntityTree3D`, `cEntityObject`, `cEntityStaticFx`, `cEntityTriggerVol`, `cEntityMultiState`,
  `cEntityDoor` …). Alle Objekte: Position +0x18, Typ +0xB0 (`scripts\shared\itemtype.txt`, Werkzeug
  `tools/s2types.py`).
- Behälter: `cEntityObject` mit `CLF_STATIC_CHEST` / `CLF_STATIC_BARREL`. **+0xBC** = Beuteliste (903 bei der Truhe im
  Kloster), nach dem Öffnen 0. Die Truhe neben dem Startpunkt liefert Goldbeutel, Wurfsterne und einen Gegenstand.
- Pferde: `cEntityMount` (`SUBFAM_TRANSPORT_HORSE`). Tiere: Kreatur-Typ mit `SUBFAM_LIFE_ANIMAL`,
  `SUBFAM_LIFE_ANIMAL_ATMO`, `SUBFAM_LIFE_INSECT`.
- Trägersklave (X): Kreatur 1854, Fraktion des Helden, Name „Trägersklave“; ein Klick öffnet `ingame_PlayerChest`.
- Gegenstände: **Blueprint +0x164** (`scripts\server\blueprint.txt`). Namen benannter Blueprints: Text-Schlüssel =
  Hash(Präfix **549065396** + Blueprint-Nummer), 1144 von 2539 (Tränke, Sets, Unikate); sonst erzeugt das Spiel den
  Namen (Namensgenerator, `Itemnames.csv`). Seltenheit aus dem Blueprint-Namen (`_normal`, `_magic`, `_rare`,
  `unique_`, `set_`, `tset`, `miniset`, `legendary_`); im Spiel geprüft nur `_normal` (weiß).
- Namensschilder `hud_AltText` (bei gedrückter Alt-Taste und kurz bei neuer Beute): `OnShowAltTextButtonDetails(Ref)`
  und der Name. Eine an das Fenster geschickte Alt-Nachricht schaltet sie nicht ein.
- Questgeber: `quest.txt` `questgiver = { taskcreature = N }` (838 Figuren). Ob die Quest noch offen ist, liest die
  Mod nicht (das „!“ über dem Kopf zeichnet das Spiel selbst).
- Abklingen: `progress#slot-N-gauge` (Kampfkunst-Schnellplätze, Ruhe bei 0), `progress#god-spell-gauge` (Göttliche
  Gabe, Ruhe bei 1, nach dem Wirken von 0 aufwärts, gut 4 Minuten).

## Logbuch und Quests

- Quest-Einträge: `li.active-quest-list-item onclick="OnQuestClick(1287, 1061)"`: Logbuch-Eintrag (Kettenanfang) und
  aktueller Questschritt (`quest.createQuest(1061)`, `continues_quest_id = 1287`).
- Zielangaben in `quest.txt`: `questKill { killN = { taskcreature } }`, `questRescue { victims { victim0 = {id,0} } }`,
  `questCollect { dropN { taskitem, dropperN { taskcreature } } }`, `questReach { stationsN { p1, p2 } }`, `target_area
  { p1, p2 }` (Weltkoordinaten, ohne Höhe), `reportcompletion_to`, `questgiver { taskcreature }`.
  `createTaskCreature(N, { position = { sx, sy, Ebene , x, Höhe, y, Drehung } })`, `createTaskItem(N, { position =
  { x, y, z, layer } })`.
- Geprüft: 1061 → Aufgaben-Figur 2981 „Wache der Inquisition“, Südosten 35 m (wie das Hauptquest-Ziel der Karte).
- Zwischensequenzen: `fadeScreen` `#blackbars` / `#overlay`; im Spiel sind `hud_characterDetails` und
  `hud_taskBarCenter` sichtbar (bei offenen Fenstern nicht).

## Händler und Gebiete (26.11.2026)

- Beim Händler sind `ingame_Inventory` (Rucksack, Ausrüstung, `#gold-amount-text`) und `trader_items` zugleich
  sichtbar, in beiden Reitern von `trader_Topbar` (`#inventory-tab`, `#buy-tab`, `:selected`). Das Händlerraster hat
  **keine** `background-grid-row`: die `inventory-item` liegen direkt in `#background-grid` mit `left/top` in 31dp,
  ihre Größe steht in der Klasse des Hintergrunds (`item-background item-1-5`), Name in `#trader-name`.
- Schnellverkauf: Strg + Linksklick auf einen Gegenstand im Rucksack verkauft sofort (geprüft, auch mit SendInput-Klick
  bei gehaltener Strg-Taste). Das Spiel zeigt die Zeilen `sell-item-line` / `quick-sell-item-line` im Tooltip
  dabei nicht an. Schließen des Händlers speichert („Spielstand gespeichert“).
- Spielertruhe: Gegenstand aus dem Rucksack aufnehmen und in `ingame_PlayerChest` ablegen geht (geprüft).
- Gebiete: `scripts/client/poidata.txt`: `addRegionData { area = "POI_REGION_…", startx, starty, endx, endy }` in
  Welt-Sektoren (Held bei 18,27 / 19,25 → `POI_REGION_HIGHELF`), `addPoIData { id = "POI_TOWN_…" | "POI_PLACE_…",
  screenx, screeny }` (Kartenpunkt). Text-Schlüssel = Hash `h * 113 + Byte` über die ID selbst (Startwert 0):
  `POI_REGION_HIGHELF` → „Tyr Lysia“, `POI_REGION_HUMAN` → „Artamark“, `POI_TOWN_THYLYSIUM` → „Thylysium“,
  `POI_PLACE_BRIGANTENLAGER` → „Brigantenlager“ (diese ID steht nicht in poidata.txt).
- Orte (Kloster des Lichts, Brigantenlager) zeigt das Spiel selbst in `hud_FadingText` (nach dem Laden geprüft; ob
  bei jedem Betreten, ist ungeprüft). `cRegionMgr` (vtable 0x141289da8) hält die 114 Regionen aus `region.txt`
  (+0x10 Feld, +0x18 Anzahl); deren Namen sind nur Arbeitsnamen. „region changed“ (0x1407295ae) betrifft
  Regionstypen (Byte, 12 = keine), nicht die Namen. Beim Laden setzt das Spiel den Helden an einen anderen Ort
  (Kloster des Lichts statt Brigantenlager) – vermutlich den zuletzt aktivierten Seelenstein.

## Gesundheit und Kampfkunst-Wahl (26.11.2026)

- Held: `cEntityCreature` mit Kreatur-Nummer 1, Fraktion 8; `+0x1B0`, `+0x1B4`, `+0x1B8` alle = Gesundheit (185,58 bei
  voller Gesundheit; welches das Maximum ist, ungeprüft – kein Schaden im Test).
- HUD-Code (0x1404cc760 ff.): Werte über `vtable[0](this, 0x58, Art)` (0 = jetzt, 1 = Maximum, ganze Zahlen);
  `#health-gauge` = jetzt / Maximum × 0,8 + 0,1 (voll = 0,9). `#shield-gauge` genauso (leer = 0,1). Kein Mana-Balken:
  `hud_characterDetails` hat nur `xp-gauge`, `health-gauge`, `shield-gauge`.
- Tasten 1–5 (`binding_spell_N`) wählen den Kampfkunst-Platz (`SelectCombatArt(n)`), der dann die Klasse
  `active-spell-slot` und `:selected` hat; auch ein leerer Platz lässt sich wählen (geprüft).
- Buff-Plätze `slot-r-0..2` (`hud_taskBarCenter`): die Kunst als `img.icon-buff sprite=…`, kein Abklingbalken. Buffs
  sind dauerhaft (Spieltipp 0223097758); die Taste des Platzes (`binding_buff_N`, 6–8) schaltet sie an/aus, an = `:selected`.
  Geprüft mit Kampfhaltung: Schlaghagel 47–55 → 51–59 Schaden, Regeneration 2,3 → 3,2 s.
- Gebäude: `cEntityMultiState` in der Weltliste, Typ mit `FAMILY_MULTISTATE`, `SUBFAM_MULTISTATE_HOUSE`,
  `_HOUSE_STONE`, `_CHURCH_STONE`, `_OPEN_SKY` (Turm) und `flags` mit `FLAG_ISENTERABLE`; Grundriss = `logicBox` des
  Typs. Objekt: +0x18 Position (Sektor, Ort), **+0x30 Drehung** (Zeilen einer 4×4-Matrix: +0x30 (c, −s), +0x40 (s, c)).
  Lokale Koordinate: x = dx·m00 + dy·m10, y = dx·m01 + dy·m11 (passt: die Tür der Jagdhütte beim Brigantenlager liegt
  am Rand des Grundrisses). Jagdhütte Typ 5830 (`i_jagdhuette0101`), ihre Tür Typ 7114 (`cEntityDoor`).
- Türen: `cEntityDoor`, 106 Typen `FAMILY_DOOR` / `SUBFAM_INTERN_DOOR`. Ein Feld für offen/zu ist noch nicht
  gefunden (+0x138 ist 0, +0x13C/+0x174 ändern sich laufend – Animation?).
- In den Fenstern (Spielmenü-Reiter) blättern die Tasten **1 und 3** zum vorigen / nächsten Reiter (`left-shoulder` /
  `right-shoulder` in `PCPrompts.rcss`), auch mit Umschalt. Ziffern sind dort also nicht frei.
- Kampfkunst-Fenster: eine aufgenommene Kunst auf ihr Symbol in der Liste klicken verwirft sie; auf einen Platz klicken
  legt sie ab, ein Klick auf einen belegten Platz nimmt dessen Kunst auf. Zwischen Aufnehmen und Ablegen verschwindet
  das Symbol in `mouse_Inventory` kurz, während der Zeiger sich bewegt.

## Noch offen

- Türen, Truhen, Teleporter, Schreine: nicht im Objektmanager (der hat nur Figuren und Gegenstände); vermutlich
  `cWorldObjectMgrClient`.
- Gegenstände am Boden: im Objektmanager (`cEntityWeapon`, `cEntityArmor` …; Sektor 0/0 = im Inventar), Namen noch
  offen (`locale\...\Itemnames*.csv`, Präfix-Hash suchen).
- Sichtbarkeit: zurzeit ein Kreis von 30 m und ±10 m Höhe. Besser: Projektion mit der Kameramatrix, Innenräume
  (die Nonnen im Kloster stehen hinter einer geschlossenen Tür und werden von außen nicht genannt, weil sie zu weit
  weg sind, nicht weil die Mod das erkennt).
- Das Spiel nimmt den Mauszeiger für die Welt nicht aus `SetCursorPos`; Namen per Darüberfahren abzugreifen ging nicht.
