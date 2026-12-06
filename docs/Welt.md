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
- Gemessen in 35 Sektoren um den Startort der Hochelfen: 7815 Knoten, mittlere Kantenlänge 171 Einheiten (4 m), 19
  von 27810 Kanten kreuzen einen Hindernis-Umriss (die Umrisse passen also zum Wegenetz). 1822 Kanten stehen nur in
  einer Richtung in den Dateien, 315 Knoten haben gar keine Kante, und es gibt kleine Inseln (5 bis 150 Knoten auf
  Mauern und Felsen) ohne Verbindung zum Rest. Die Wegsuche geht Kanten deshalb in beiden Richtungen, schließt nur an
  Knoten mit Kanten an und versucht es bei „kein Weg“ noch einmal mit allen Knoten in der Nähe.
- Wegsuche seit 28.11.2026 (`src/navgraph.cpp`): Ziele bis 30 m auf einem feinen Raster (25 Einheiten) um die
  Hindernis-Umrisse, sonst durch den Graphen mit mehreren Ein- und Ausstiegsknoten zugleich; Suche begrenzt auf
  Luftlinie × 4 + 300 m (eine Suche ohne Ergebnis las vorher die ganze Welt, 98 Sekunden). Prüfprogramm außerhalb des
  Spiels: `tools/navtest` (build.bat; `navtest x y z x y z` zeigt einen Weg, `navtest rand 400 1000` prüft Zufallspaare).
- Geprüft: A* vom Start im Kloster zum Tor, 17 Knoten, 43 m, durch den Hof; im Spiel geführt bis „Angekommen“.
- Engstellen (5.12.2026, Räuberlager von „Das beste Omelette“, (87796, 85283)): eine Kante des Wegenetzes geht
  zwischen dem Ende einer Palisade und einem Felsen durch, wo der Held nicht hindurchpasst. Der Ton zeigte auf den
  Wegpunkt unter seinen Füßen, der nächste lag hinter einem Umriss. Steht der Held so 3 s, ohne voranzukommen, merkt
  sich `src/guide.cpp` dort einen Meidekreis (vom Helden aus hinter die Ecke gelegt, weil die Suche Kreise um den
  Start verwirft) und sucht neu: der Weg geht dann um die Palisade herum, im Spiel bis „Angekommen“ geprüft.
- Sammelquests (`questCollect`): ein Gegenstand, den Gegner fallen lassen (`dropper` mit `dropchance` > 0), hat in
  `createTaskItem` nur eine Platzhalter-Stelle. Die Führung geht zu den Trägern (beim Omelette Räuber 1174).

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

## Ton: Lautsprecher (27.11.2026)

- Das Spiel spielt über XAudio2 (`plugin = "XAUDIO2_SOUND"` in `options.txt`; OpenAL Soft 1.19.1 liegt als „Legacy“
  bei). Einstellung „Anzahl der Lautsprecher“ = `sound.speakers` in `%LOCALAPPDATA%/Sacred2Remaster/options.txt`,
  im Code auf 0..6 begrenzt (0x1401fd42c), Namensliste in 0x1402f0120: **0 Systemeinstellung, 1 Stereo, 2 vier
  Lautsprecher (4.0), 3 sechs (5.1), 4 sieben (6.1), 5 acht (7.1), 6 neun (8.1)**. Beim Spieler steht 0.
- Die Mod (`src/speakers.cpp`) liest den Wert (alle 2 s, wenn sich die Datei geändert hat) und die Kanalmaske ihres
  XAudio2-Ausgangs: Stereo bei Wert 1 oder ohne hinteres Lautsprecherpaar, sonst Verteilung auf vorn links/rechts
  (±30°) und hinten links/rechts (±110°; „Back“-Paar, sonst „Side“-Paar) nach der Richtung der Quelle, gleiche
  Leistung. Center und Subwoofer bleiben leer. Richtung = (Pan, Tiefe): bei Weltklängen Bildschirm-x und -y relativ
  zum Helden, bei Wänden und Leitton Sinus/Kosinus des Winkels zur Kamera.
- Geprüft: Rechentest des Moduls für Stereo (unverändert), 4.0, 5.1 (beide Masken), 7.1; Start im Spiel auf dem
  Stereo-Gerät des Spielers. Nicht geprüft: Anhören auf einer Raumklang-Anlage.
- Vorher übergab die Mod bei den Weltklängen immer nur zwei Zielkanäle; auf einem Gerät mit mehr Kanälen wäre das
  ein ungültiger Aufruf gewesen (jetzt wird ein Fehler einmal ins Log geschrieben).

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
- **Fragezeichen und Ausrufezeichen** (Symboltypen 1–3 `questionmark_mq/sq/cq`, 4–6 `exclamationmark_mq/sq/cq`;
  Tabelle in 0x14036e870), aus den Logs des Spielers vom 30.11.2026 belegt: **Fragezeichen = dort wird eine Quest
  angeboten, die noch nicht angenommen ist** (Zustand 2: `questionmark_mq` bei (69100, 85600) = Ortsvorsteher
  Throdeth, Quest 1545 im Zustand 2). **Ausrufezeichen = bei dieser Figur geht eine schon laufende Quest weiter**
  (Zustand 8, zu melden: `exclamationmark_cq` „Gefallene Helden“ beim Verwalter, Aufgaben-Figur 5493, Quest 1947 im
  Zustand 8; ebenso Figur 5450 mit Quest 2005; „Die streunende Katze“ bekam ihr Ausrufezeichen gleich nach dem
  Annehmen). Die Kommentare in `queststate.h` und `worldsounds.*` hatten es bis 1.12.2026 umgekehrt.

### Kameraoptionen (Optionen → Gameplay → Kamera)

- **Verfolgerkamera** (`cameraConfigFollow`, beim Spieler aus): Aus = die Kamera dreht nur mit A/D, Laufen mit
  W/S/U/O ändert den Winkel nicht (gemessen). An = U/O/S schwenken die Kamera hinter den Helden (U drehte etwa 100°),
  „vorn“ verschiebt sich ständig. Empfehlung: aus.
- Drehgeschwindigkeit 0,1–5 (Spieler: 3, sehr schnell), Zoom, Kollision, Achsen umkehren. Kein eigener
  Draufsicht-Modus; Herauszoomen (Bild runter) macht den Blick steiler.
- Geänderte Optionen gelten erst nach **„Änderungen übernehmen“** (letzte Schaltfläche, nach „Einstellungen
  zurücksetzen“). Die Mod warnt noch nicht, wenn man ohne Übernehmen geht.
- `options.txt` enthält `binding_camera_looknorth` (nicht im Menü); Spieltext „Stick-Taste: nach Norden“.

### Gamepad im Spiel (27.11.2026, mit Test-Pad geprüft)

- Das Spiel fragt Gamepads über `XInputGetState`/`XInputSetState` ab (TheForge_OS.dll importiert XInput1_4.dll,
  Ordinalzahlen 2 und 3) und zusätzlich über HID. Der DualSense des Spielers ist systemweit **kein** XInput-Gerät
  (alle vier XInput-Plätze leer), das Spiel liest ihn also über HID; als HID-Gerät ist er sichtbar (VID 054C, PID
  0CE6). Die Mod kann ihn über XInput nicht abfragen.
- **Test-Pad** (`src/testpad.cpp`, `[Debug] TestPad=1`): Detour auf `XInputGetState`, Platz 0 ist dann ein Pad, das
  die Datei `Sacred2A11y-pad.txt` im Spielordner steuert (`b <Tasten hex> <ms>`, `s lx ly rx ry <ms>`). Das Spiel
  schaltet damit in den Gamepad-Betrieb (`Zustand+0x198` = 1) und zeigt PlayStation-Symbole.
- Im Gamepad-Betrieb: Steuerkreuz rechts = Buff, Select = Inventar, L1/R1 = Reiter. Inventar: eigene Auswahl des
  Spiels per Steuerkreuz mit Tooltip (Klassen `GPRElementSelectHelper`, `BaseHoverElementSelectHelper`: vermutlich
  über ein künstliches Darüberfahren). Weltkarte: „L-Stick Bewegen, Kreuz Auswählen, R-Stick Zoom, R2 durch
  Markierungen wechseln“; das Steuerkreuz tut dort nichts.
- Tastensymbole: `div.nav-button` mit `decorator: image(Ps-Ex contain)` aus `PlaystationPrompts.rcss` bzw.
  `XboxPrompts.rcss`; `Element::GetProperty("decorator")->ToString()` liefert den Bildnamen (Ps-Ex, Ps-Triangle,
  Ps-LStick-click, Xbox-A …).
- **Absturz „pure virtual function call“** (ucrtbase `abort`, 0xc0000409): `Context::ProcessMouseMove` →
  `UpdateHoverChain` → `SendEvents` → `Element::DispatchEvent` → zerstörter Listener. Tritt auf, wenn das Spiel
  zwischen Gamepad und Maus wechselt, während ein Fenster offen ist und der Mauszeiger auf einem seiner Elemente
  steht (das Fenster wird neu gebaut: 14 ↔ 15 Bedienelemente). Auslöser waren die Mausereignisse der Mod im
  Gamepad-Betrieb, aber auch der Wechsel durch den Spieler. Abhilfe: keine Mausereignisse der Mod im
  Gamepad-Betrieb (`src/mouse.cpp`), und ein Detour auf `ProcessMouseMove`, in dem ein eigener
  `_set_purecall_handler` (VCRUNTIME140.dll) eine Ausnahme wirft, die der Detour fängt (`src/main.cpp`). Geprüft:
  vier Wechsel hin und zurück, viermal abgefangen, Ansagen danach in Ordnung.
- Absturzberichte: `%LOCALAPPDATA%/CrashDumps/sacred2.exe.*.dmp`; `cdb.exe` aus dem WinDbg-Paket (in einen eigenen
  Ordner kopieren, aus `WindowsApps` startet es nicht).

### Eingabeschicht des Spiels und der R3-Umschalter (27.11.2026, mit Test-Pad geprüft)

- Das Spiel meldet seine Aktionen bei TheForge an: `addInputAction(const InputActionDesc*, target)` (Export von
  TheForge_OS.dll; `InputActionDesc` = Kennung u32, Rückruffunktion, Nutzerdaten, Nutzer; alle Anmeldungen mit
  Nutzerdaten 0 und Ziel 0) und `addActionMappings(ActionMappingDesc*, Anzahl, target)` (Sätze von 0x34 Bytes: Typ
  `+0`, Gerät `+4` (1 = Gamepad), Aktion `+8`, bis zu vier Tasten ab `+0xC`). 263 Aktionen, beim Laden eines
  Spielstands werden alle noch einmal angemeldet. Dieselbe Kennung kann zwei Rückruffunktionen haben (z. B. 0xb9:
  allgemeine `+28808` und eigene `+22a2f0`); beide werden aufgerufen.
- Rückruf: `bool f(InputActionContext*)`; im Kontext Kennung `+0x4C`, Phase `+0x50` (0 begonnen, 1 ausgeführt,
  3 losgelassen), Gerät `+0x51` (1 Gamepad, 3 Tastatur). **Die Nutzerdaten im Kontext sind nicht verlässlich die
  der Anmeldung** (bei Tastatur-Ereignissen ein anderer Zeiger): Ein Haken, der seine Daten dort erwartet, stürzt ab.
  Die Mod (`src/pad.cpp`) gibt deshalb jeder Anmeldung ein eigenes Codestück („mov rdx, Satz; jmp dispatch“).
- Tastennummern (Gainput): 0x2c Options, 0x2d Create, 0x2e–0x31 Steuerkreuz links/rechts/hoch/runter, 0x32 Kreuz,
  0x33 Kreis, 0x34 Viereck, 0x35 Dreieck, 0x36/0x37 L1/R1, 0x38/0x39 L2/R2, 0x3a/0x3b L3/R3, 0x3d Touchpad; Achsen
  0–3 Sticks, 4/5 Trigger. Welche Aktion eine Taste auslöst, hängt von der Lage ab (Welt: Viereck 0xb9, Kreuz 0xb7,
  Kreis 0x4a, Dreieck 0x4b, L1 0x16, R1 0x1b bzw. 0xcb, L2 0x19 bzw. 0xce, R2 0x1a bzw. 0xcd, Steuerkreuz 0x3e/0x49/
  0x17/0x18 bzw. 0xd9/0xda/0xd7/0xd8; R3 immer 0xdc, L3 0xdb). Die Mod liest deshalb die Zuordnungen mit und rechnet
  jede Aktion auf ihre Taste zurück.
- **Unterdrücken:** Ruft der Haken die Rückruffunktion nicht auf, tut das Spiel nichts (geprüft für alle Tasten).
  R3 allein: beim Loslassen ohne Kombination ruft die Mod die Rückruffunktion mit den Phasen 0, 1, 3 nacheinander
  auf; das Spiel setzt die Kamera zurück (cos 1, sin 0, „Blick nach Norden“).
- **Karte im Gamepad-Betrieb:** Das Fadenkreuz `#cursor` liegt im Layout bei 50 %/50 % (seine Layout-Ecke ist der
  markierte Punkt, nicht Ecke plus halbe Größe). Nach R2/L2 liegt die Mitte der gewählten Markierung exakt dort
  (gemessen 960,540). Das Spiel geht mit R2/L2 nur durch einen Teil der Markierungen (im Test 3 von 14).
  `#worldmap-controller-label` wird für Markierungen ohne Namen versteckt und behält den alten Text: nur lesen, wenn
  sichtbar. Kreuz allein auf dem Fragezeichen der Hauptquest: kein Absturz, kein Fenster; was das Spiel im Kompass
  ändert, wurde nicht geprüft.
- Aus dem Code (nicht im Spiel geprüft): Kreuz auf der Karte = 0x1403694a0 (Teleporter/Seelenstein →
  `cEventUsePortal`, Quest-Symbol → `cEventCompass`); `MapClick` 0x140369820; der „Beacon“ (Symboltyp 0x29, Position
  bei 0x14160bfa0) hat keinen erreichbaren Aufrufer. `worldMapUiManager`: Modus `+0x160`, Index `+0x164`, Liste
  `+0x168` (Sätze von 0x98 Bytes).

### Fenster im Gamepad-Betrieb: Auswahl des Spiels (27.11.2026, mit Test-Pad geprüft)

- Das Spiel bewegt mit dem Steuerkreuz eine eigene Auswahl und markiert das gewählte Element mit der Pseudoklasse
  `:hover` (der Hover des Kontexts bleibt dabei woanders, der Fokus oft auch). Der zugehörige Tooltip wird an fester
  Stelle gezeigt. Die Mod sucht das Element mit `:hover` und sagt es an (`padFollow` in `combatarts.cpp`,
  `attributes.cpp`, `logbook.cpp`); Mausereignisse der Mod gibt es im Gamepad-Betrieb nicht.
- **Kampfkünste:** markiert werden `button#combo-button-N`, `button#combo-edit-button-N`, `img.combat-art-icon`, und
  in den HUD-Dokumenten `button#slot-N` (hud_taskBarActionSlots) und `button#slot-r-N` (hud_taskBarCenter); für die
  Schnellplätze kein Tooltip. L2 / R2 wechseln den Aspekt (Auswahl springt auf Kombo 1; beim Öffnen immer Aspekt 1).
  Kreuz auf erlernter Kunst: sie hängt in `mouse_Inventory` (`#mouse-item`), passende Plätze bekommen die Klasse
  `usable`; Kreuz auf Platz legt ab, Kreis legt zurück. Kreuz auf Kombo zeigt `#combo-edit-panel`. Modifikationen
  waren im Test nicht anwählbar (keine freigeschaltet): ungeprüft.
- **Charakterwerte:** markiert werden die Plus-Schaltflächen (`#str-learn-button` …), `#enemy-next-button`; auf dem
  Reiter Fertigkeiten `div.skill-slot` und `img.skill-icon`. L2 / R2 wechseln den Reiter.
- **Logbuch:** die gewählte Quest trägt die Klasse `hover` (und `focus`), auch ohne `:hover`. **Die Seite rechts
  gehört zur zuletzt geöffneten Quest (`:checked`), nicht zur gewählten** (29.11.2026 gemessen; die frühere Notiz
  „ihre Seite steht sofort da“ war falsch und ließ die Mod bei jedem Schritt denselben Text lesen). Kreuz =
  `OnQuestClick`: die Seite wechselt gut 100 ms später (die Mod wartet, bis sich der Seitentext ändert). In
  `#active-quests-list` stehen zwischen den Quests Überschriften der Questreihen (`li.intended` ohne
  `active-quest-list-item` und ohne `onclick`, Text in `div.active-quest-title-element-text`, z. B. „Leidige
  Piraten“); die Quests darunter tragen `intended`. Die Mod zählt sie nicht mehr als Einträge und sagt sie als
  „Questreihe: …“ bei der Quest. L2 / R2 wechseln den Reiter; Statistik ohne Auswahl. Bücher ungeprüft (der Held hat
  keine).
- **Inventar (29.11.2026 gemessen):** markiert (`:hover`) werden `div.inventory-item` (leere Felder überspringt das
  Spiel), `div.equipment-slot` (`#Equip-Slot-Helmet` …, auch leere und die Orb-Plätze), `div.orb-preset-selector-button`,
  die Waffenplätze `button#slot-N.hudSlot` (hud_taskBarActionSlots), die Trankplätze `button#slot-l-N.potionSlot`
  (hud_taskBarCenter) und die Knöpfe unter dem Rucksack (`#smithy-button` …; der Fokus bleibt dabei auf
  `#mounts-button`). Das Spiel merkt sich die Auswahl über das Schließen hinweg. Ein Waffenplatz mit Waffe und Schild
  zeigt zwei `items_Tooltip`. **Kreuz kurz** auf einem Gegenstand legt ihn an; das alte Teil liegt danach an seiner
  Stelle im Rucksack (neues Element, gleiche Lage). **Kreuz gehalten** (900 ms im Test) nimmt ihn auf
  (`mouse_Inventory #mouse-item`): Die Auswahl geht dann zellenweise (`div#cell-ZEILE-SPALTE.background-grid-cell-no-hover-feedback`,
  dazu `#highlight-overlay.item-B-H-positive`; eine „negative“ Klasse wurde nicht gesehen) und springt zu den Plätzen
  mit der Klasse `usable`. Kreis legt zurück; ohne Getragenes schließt Kreis das Fenster. Nach dem Tragen kann eine
  Zelle der Klasse `background-grid-cell` ein veraltetes `:hover` behalten. Beim Druck auf Kreuz verschwindet der
  Tooltip kurz. Kreuz auf einem Orb-Satz wählt ihn (`:selected`). Mod: `padFollow` in `inventory.cpp` (Platzname,
  Bereich, „Rand“, „Angelegt: …“ aus dem Vergleich der Bilder in den Plätzen).
- **Waffenplätze mit zwei Gegenständen (4.12.2026 gemessen, Schattenkrieger, Tastatur; Kreuz kurz am Gamepad wirkt
  wie N):** Die Bilder im `button#slot-N.hudSlot` heißen nach der Hand: `img#N-1` Waffenhand, `img#N-3` Schildhand
  (`icon-item-square`), `img#N-2` beidhändig. Ein Platz mit zwei Gegenständen zeigt zwei `items_Tooltip` (Schild
  zuerst). N (Ausrüsten) legt immer in den **aktiven** Platz: Schild in die Schildhand, Einhandwaffe in die Waffenhand
  (ersetzt auch eine Zweihandwaffe), das Verdrängte kommt ins erste freie Rucksackfeld; zweite Einhandwaffe ersetzt
  die erste (kein Zweiwaffenkampf); Zweihandwaffe bei Waffe + Schild: nichts geschieht. Beim Tragen tragen die Plätze
  `usable` / `unusable` (Schild: unusable bei Zweihandwaffe; Zweihandwaffe: unusable bei zwei Gegenständen). Ablegen
  auf eine belegte Hand tauscht (das andere Teil hängt am Zeiger, `#mouse-item` mit neuem Bild, `carrying()` bleibt
  wahr), Ablegen auf eine freie Hand kommt dazu; Ablegen macht den Platz aktiv. Enter mit dem Zeiger in der Mitte des
  Platzes nimmt den Schild. Mod: `Tooltip::Watch` liest nur das erste Dokument, daher `secondTooltip`/`addSecondItem`
  in inventory.cpp; Tausch über `carriedPicture`, Namen aus gesehenen Tooltips (`g_seenNames`) bzw. `Weapons::nameOf`;
  Anlegen per N über `padWatchSlots` (jetzt in beiden Betriebsarten), Inhalt über `Weapons::contents`.
- **Schrittfunktion der Gamepad-Auswahl (29.11.2026, CL22247: +0x3bedc0):**
  `bool step(Auswahl* self, std::vector<Rml::Element*>* kandidaten, int richtung, int modus, bool, bool)`; Richtung
  1 hoch, 2 runter, 3 links, 4 rechts. Sie fragt jeden Kandidaten über die virtuelle Funktion 2 von `self`
  (`bool isSelected(Element*)`), liest `forced-nav-up/-down/-left/-right` (eigene Funktion, einziger Aufrufer = die
  Schrittfunktion; so findet die Mod sie ohne feste Adresse), sonst nimmt sie das Element mit der nächstgelegenen
  Mitte in der Richtung, und endet mit der virtuellen Funktion 3: `setSelected(alt, false)`, `setSelected(neu, true)`
  (setzt `:hover` und zeigt den Tooltip). Elf Fenster rufen sie auf; das Auswahl-Objekt liegt im Fenster bei +0xA0.
  Gemessen im Rucksack des Spielers (38 Gegenstände): in 24 von 110 Versuchen führte die Gegenrichtung nicht zum
  Ausgangsgegenstand zurück (z. B. Zeile 3 Spalte 3 → links → 2×2-Teil in Zeile 2 → rechts → Zeile 2 Spalte 3);
  die Ansage der Mod stimmte dabei immer mit `:hover` überein. Mod: `padnav.cpp` hängt sich in die Funktion und
  wählt von einem Gegenstand eines Rasters aus selbst (`Inventory::padStep`: Merkzelle im Gegenstand, entlang ihrer
  Zeile/Spalte); ohne weiteren Gegenstand bekommt das Spiel nur die übrigen Elemente als Kandidaten.
- **Kein Tooltip außerhalb der Auswahl im Gamepad-Betrieb:** `Context::ProcessMouseMove` auf einen Waffenplatz des
  HUD setzt kein `:hover` (`body.no-pointer-events`), und die Ereignisse `mouseover`/`mousemove`/`focus` per
  `DispatchEvent` zeigen keinen `items_Tooltip` (Achtung: `focus` hinterlässt `:focus :hover` auf dem Knopf). Der
  Namensgenerator des Spiels ist als `getNameFromNameGenerator` exportiert, wird aber nur über die Klasse benutzt;
  der Tooltip (+0x441150) holt seine Zeilen als Liste von Einträgen (Typ 0 = Name) über +0x12715. Die Mod merkt sich
  die Namen der Waffen deshalb (`weapons.cpp`, `Sacred2A11y-weapons.txt`; Bild des Tooltips `#tooltip-item-icon`,
  Bild im Rucksack `img.item-icon`, beide `src` wie im Waffenplatz).
- **Reliquien (29.11.2026 im Spiel geprüft):** `#orbsets-container` mit vier `div.orb-preset`: Knopf
  `div#orb-preset-N.orb-preset-selector-button` (`:selected` = aktiver Satz) und `#inventory-equip-panel-orb-N` mit
  drei `div#Equip-Slot-Orb{1..12}.equipment-slot` (Klasse `panel-1-1-orb` im aktiven Satz, sonst
  `panel-1-1-orb-inactive`). Das HUD (`hud_characterDetails`) zeigt den aktiven Satz als `Equip-Slot-Orb1..3`.
  Gamepad: Kreuz auf dem Knopf wählt den Satz; Kreuz kurz auf einer Reliquie im Rucksack legt sie in den ersten
  freien Platz des aktiven Satzes; **Kreuz kurz auf einem belegten Platz nimmt das Teil auf** (gehaltenes Kreuz,
  1300 ms, tat dort nichts – der Tooltip sagt trotzdem „Kreuz: Halten: Bewegen“); beim Tragen springt die Auswahl
  zu den passenden Plätzen (`usable`), nach links in den Rucksack zellenweise. Nach dem Ablegen stand die Auswahl
  auf dem Satz-Knopf bzw. einem anderen Gegenstand. Mod: `slotLabel`, `relicSetLabel` in `inventory.cpp`; die
  Satz-Knöpfe stehen auch in der Tastatur-Liste der Ausrüstung (Enter klickt).
- **Fertigkeiten (29.11.2026 am Schattenkrieger gemessen):** `#skill-slots`: erlernt = `div#N.skill-slot` mit
  `button#skill-slot-button_N.plusButton.skill-increase-button`, `div.learned-skill-icon-frame` >
  `img#learned-skill-icon_N` (`sprite="icon-skill-…_do"`) und `div.skill-level-value`; freier Platz = `div.skill-slot`
  mit `div.no-skill-text` „Auswählen“; gesperrt = `div.skill-slot-locked`. Auswahl: je `div.skill-group` zwei
  `div.skill-subgroup` (Grund- und weiterführende Fertigkeiten); `div#new-N.skill-icon-frame` >
  `img.skill-icon` mit `.skill-learn-button` (lernbar, `id="skill-learn-button_N"`) oder `.not-available`; schon
  Erlerntes als `div.skill-icon-frame-already-learned` > `div#new-N.skill-icon-frame-smaller`. Eine neu gelernte
  Fertigkeit kostete im Test keinen Punkt (2 blieben 2), das Steigern einen. Der Schattenkrieger hat als allgemeine
  Fertigkeiten Reiten, Schmied, Göttliche Ergebenheit, Alchemie, Geschärfte Sinne (kein Handeln).
- **Namen der Fertigkeiten:** Die Texte zu `SKILL_…` (Schlüssel = Hash113 des großgeschriebenen `skill_name` aus
  creatures.txt, z. B. `SKILL_SWORD_LORE` → „Schwerter“) sind NICHT die Namen der Oberfläche („Schwertkämpfer“);
  deren Schlüssel sind unbekannt (weder Präfix + Nummer aus `new-N` noch der Name mit üblichen Zusätzen). Die Mod
  lernt die Namen deshalb je Bild (`skillnames.cpp`, `Sacred2A11y-skills.txt`): aus `skill_Tooltip` (erste Zeile)
  und aus dem Gegenstands-Tooltip (`#requirement-skill-icon` + `#tooltip-item-mastery-requirements` „Modifiziert
  durch: X“). Der Bonus „Nicht freigeschaltet“ ist `div.bonus-stat-container` > `img.stat-value-icon` (Bild der
  Fertigkeit) + `div.stat-value-not-learned`.
- **Pferdehändler** (`trader_horsetrader`; am 3.12.2026 beim Pferdehändler von Thylysium, Kreatur 2532/3265 bei
  (80300, 91650), im Spiel gemessen): `#prev` / `#next` (`OnPrevHorse` / `OnNextHorse`) um
  `.mount-portrait-background`, `#horse-name`, `#horse-level` (nur die Zahl), `#dynamic-bonus-stats`
  (`div.bonus-stat-container` > `.stat-name` + `.stat-value`; Fähigkeiten wie „Sprung“ nur als Wert; „(Reiten)“ rot =
  Fertigkeit fehlt), `#buy-button` (`#buy-sell-message`, `#horse-price` mit `.can-be-purchased`), Schließen
  `OnCloseTrader` (`#close-button-text` „Auf Wiedersehen.“).
  - Das Fenster erscheint **zusammen mit `ingame_Inventory`** (Reiterleiste `trader_Topbar`: Inventar / Kaufen),
    deshalb ist es in der Mod ein Inventar-Bereich (`Horses`, wie der Runentausch); `Horsetrader::frame` stellt den
    Bereich beim Öffnen 20 Bilder lang ein (`Inventory::goToHorses`).
  - **Nur ein Reittier:** Besitzt der Held eines, zeigt der Knopf bei jedem Reittier „Verkaufen <Preis des eigenen>“
    (nach Kauf eines Kleppers für 10997: 2772); Klick verkauft, danach wieder „Kaufen“ mit neuem Angebot. Kauf und
    Verkauf ändern das Gold sofort (`World::heroGold`), daran hängen die Ansagen.
  - Gamepad: die Auswahl des Spiels (`:hover` auf `button`) erreicht `#next`, `#prev`, `#buy-button` und den
    Schließen-Knopf mit dem Steuerkreuz; Kreuz auf `#next` blättert, Kreis schließt.
  - **Hängende Reiterleiste:** mit Umschalt+J (Befehl als Mausklick, `Clicks`) geöffnet, bleibt nach Esc ODER dem
    Schließen-Knopf `trader_Topbar` allein sichtbar (auch im Bild); mit J/Kreuz geöffnet schließen Esc, Kreis und der
    Knopf sauber. Ein Klick der Mod auf den Reiter „Kaufen“ dieser Leiste ließ das Spiel abstürzen (rmlui.dll,
    0xc0000005). `menu.cpp` übergeht `trader_Topbar` seitdem, wenn kein Inventar/keine Truhe/kein anderes
    `trader_*`-Dokument sichtbar ist. Ob gewöhnliche Händler sich mit Umschalt+J ebenso verhalten: nicht gemessen.
- Wechselt das Eingabegerät bei offenem Fenster, baut das Spiel das Fenster neu auf (Reiter zurück auf den ersten);
  der erste Tastendruck des neuen Geräts wirkt dabei teils nur als Umschalten.
- Test-Pad: Zeile `d` in `Sacred2A11y-pad.txt` schreibt einen Abzug ohne Tastatur (die Tastatur würde das Gerät
  umschalten).

### Gamepad-Belegung (abgeleitet, nicht im Spiel geprüft)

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

### Noch nicht gesetzte Figuren und Reichweite der Fernwaffen (28.11.2026, im Spiel geprüft)

- **Höhe genau 0 oder 1 = vom Spiel noch nicht gesetzt.** Am Seelenstein bei den Wegelagerern standen 105 von 162
  Kreaturen auf Höhe 1,0 (die nächste 34 m entfernt, alle anderen weiter); auf dem Bild sind sie nicht. In den ersten
  0x600 Bytes unterscheidet sie nur die Höhe. Liegt der Held selbst tief (dort Höhe 351), fielen sie nicht durch den
  Höhenfilter (±10 m) und klangen als Gegner („7 bis 10 Gegner“ statt 1 bis 3; in der Liste „unten“). Seit 28.11.:
  `Creature::active`; `World::creatures()` lässt nicht gesetzte Gegner weg, Klänge und Liste auch die übrigen ohne
  Aufgaben-Nummer. Echte Figuren nahe Meereshöhe haben krumme Höhen (1,99; 13), keine genaue 1.
- **Angelegte Waffe:** Gegenstände des Helden tragen bei `+0xAC` seine Ref; `+0xA4` = 0x84 angelegt, 0x80 im
  Rucksack (geprüft an Bogen, Helm, Brust, Stiefeln, Ring gegen Hammer, Blasrohr, Tränke im Rucksack). Mit mehreren
  Waffenplätzen ungeprüft (die Mod nimmt dann die größte Reichweite).
- **Reichweite:** `balance.txt` `RangeDistance = 525`, `RangeMidrange = 300`, `RangeNear = 45`. Der Held hat
  Geschoss-Zauber mit Reichweite bei `+0x44` (Liste `cMagicSlotData`, je 0xA0 Bytes, Held `+0x380`; Name bei `+0x10`):
  `Arrow` 525, `Throw_generic` 300, `magicstaff_projectile` 325, `tenergie-gun` / `-rifle` 525. Gemessen mit dem
  Kurzbogen: auf einen Angriffsbefehl hin läuft die Dryade heran und bleibt 543 bis 555 Einheiten vor dem Gegner
  stehen (525 + Figurengröße); weicht er zurück, rückt sie nach. Die Mod: „in Reichweite“ bis 545, wieder draußen ab 585.
- **Hindernisse halten Schüsse nicht auf:** vom Podest des Seelensteins (rundum Hindernis-Umrisse des
  Navigationsnetzes) traf die Dryade einen Gegner in 7 m ohne einen Schritt. Die Wandprüfung (`Walls::blocked`) taugt
  dafür also nicht; die Mod geht nur nach der Entfernung. Ob eine Hauswand Schüsse aufhält, ist ungeprüft.
- Kampfkünste haben eigene Reichweiten (z. B. `dr_vo_quaelen` 525, `dr_hu_wirbeln` 140); die Mod wertet sie nicht aus.

### Seelensteine und andere benutzbare Weltobjekte (28.11.2026)

- Der Seelenstein am Start der Dryade: Weltliste Ref 1937, `cEntityObject`, Typ 9641, genau am Ort aus
  `scripts\server\worldobjects.txt` (`mgr.addWorldObject(id, { name=[[Respawn-Stone]], px, py, pz = Höhe, sx, sy,
  sz, type })`). Die Namen dort sind Editor-Namen und je Typ uneinheitlich (258 von 583 Typen mehrdeutig); die Mod
  führt deshalb eine feste Typ-Tabelle (`landmarkOf` in `src/worldsounds.cpp`): Seelenstein 8265, 9639, 9640, 9641,
  11721; Portal 7544, 8682, 8684, 8685, 998; Spielertruhe 8957; Runenstein 8765, 8766, 12455, 12456; Altar 1443,
  4038, 4040; Buch 2934, 622; Konsole 1894, 1895, 1907–1911; Schalter 7040. Im Spiel geprüft ist nur der Seelenstein
  (Klang, Liste, „Aktivieren: Seelenstein“ im Gamepad-Betrieb); die anderen Typen stammen nur aus der Tabelle.
- Der Hinweis erscheint am Gamepad erst nach einem kurzen Stick-Druck zum Stein hin (wie bei Figuren).
- Strg+Umschalt+F6 listet jetzt auch die Weltliste im Umkreis von 25 m (alle Klassen: `cEntityTree3D`,
  `cEntityTriggerVol` ...). Findet der Hinweis nichts mit Namen, steht das nächste Weltobjekt im Log („Prompt: nothing
  with a name near ...“).
- Pegel der Klangdateien (Spitze): Gold/Magic/Rare/Normal 0,04–0,05, Potion 0,07, Soulstone 0,05, Chest 0,12,
  Legendary 0,18, NPC 0,34, NPC-Quest 0,33, Door 0,67; Enemy 0,90, Nav1–3 0,91–0,98. Die Mod normalisiert die
  Objekt-Klänge beim Laden (Einzelklänge 0,9, Schleifen 0,4 × 0,7).
- `Sounds\Portals\Portal.wav` hat der Spieler nach `Sounds\Objects\Soulstone.wav` verschoben; `LoopKind::Portal`
  benutzt niemand.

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
  Positionen von `createTaskCreature` / `createTaskItem` / `questgiver` gibt es in **zwei Schreibweisen**:
  `position = { sx, sy, Ebene , x, y, Höhe, Drehung }` (Sektor und Ort darin; 1479 Figuren, 135 Gegenstände) und
  `position = { x = .., y = .., z = .., layer = .., orientation = .. }` (Weltkoordinaten; 4498 Figuren). Geprüft an
  lebenden Figuren: Zamanar (8242, `{ 21,27,0 , 2850.900,861.852,99.691 }`) steht bei (70051, 87262, 100), der Soldat
  der Hochelfen (3562, `{ 18,25,0 , 3002.650,2472.200,453.221 }`) bei (60603, 82472, 453). Bis 28.11.2026 las die Mod
  die Kurzform als x, Höhe, y (Orte bis 80 m falsch) und die benannte Form gar nicht (Ziel bei 0, 0).
- Rettungsquests (`questRescue`): das Opfer wird erst erzeugt, wenn der Held in die Nähe kommt, und folgt ihm danach
  (`groupchanges { id, …, "Hireling_coward" }`). Beispiel 2891 „Des Runenmeisters Sohn“: Opfer 8253 bei
  (74082, 89973), 128 m nordöstlich des Questgebers Zamanar in Thylysium; im Spiel geprüft, dass die Führung dorthin
  zeigt (der Weg dorthin ist nicht abgelaufen worden).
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

## Vergleichen (27.11.2026, im Spiel geprüft)

- Die **linke Alt-Taste ist ein Umschalter**, kein Halten: jeder Druck (beim Drücken, nicht beim Loslassen) schaltet
  das Vergleichen an oder aus. Rechte Alt-Taste: nichts. Der Schalter wird auch in der Welt und auf Gegenständen ohne
  Gegenstück umgeschaltet, bleibt über Schließen/Öffnen des Inventars erhalten und steht nach einem Neustart des Spiels
  auf aus. Keine Tastenbelegung dafür in `scripts\keybindings.txt` (`binding_infoall = 56` in `options.txt`).
  Ein von außen mit SendInput (Scancode 0x38) gesendetes Alt wirkt.
- Ist er an, zeigt das Spiel für einen Gegenstand mit angelegtem Gegenstück ein **zweites Dokument `items_Tooltip`**
  (gleicher Titel, gleiches `#tooltip-panel`): der Tooltip des angelegten Gegenstands, `#input-prompts-panel` versteckt,
  mit eigenem Preis. Im Inventar steht es rechts vom ersten (x 1145 statt 788), beim Händler links davon. In der
  Dokumentenliste kommt der Tooltip des Gegenstands unter dem Zeiger zuerst. Keine Differenzwerte, keine Farben: nur
  die zwei Tooltips nebeneinander.
- Geprüft: Waffen im Rucksack und in der Händlerware gegen die aktive Waffe. Nicht geprüft: Rüstungsteile mit
  Gegenstück, Ringe (zwei Plätze), Spielertruhe.
- Die Zeile `#compare-item-line` („Vergleichen“) sagt **nicht**, ob es ein Gegenstück gibt: Ein Schild beim Händler hat
  sie ohne angelegten Schild (kein zweiter Tooltip), ebenso die Waffe im nicht aktiven Waffenplatz der Leiste. Tränke,
  Bücher, Runen und angelegte Rüstungsteile haben sie nicht.
- Die Anzeige folgt dem Tastendruck teils sofort, teils erst, wenn der Zeiger neu auf den Gegenstand kommt (wovon
  das abhängt, ist offen; gleich nach dem Laden kam sie sofort, später in derselben Sitzung nicht mehr). Am Waffenplatz der Leiste kann beim Druck kurz ein zweiter Tooltip
  erscheinen, egal wie der Schalter steht. Die Mod nimmt deshalb nach jedem Druck den Zeiger vom Gegenstand und setzt
  ihn zurück, zählt die Drücke und berichtigt den Zählstand nur aus dem, was sie im Rucksack oder in der Ware sieht.
- `#set-bonus-title` („Setwerte 1/10“) ist bei Gegenständen ohne Set mit `opacity: 0` unsichtbar, aber nicht
  `display: none`: der Tooltip-Leser überspringt Elemente mit Opazität 0.

## Zielwahl des Spiels: Maus und Gamepad (27.11.2026)

Adressen als VA bei Basis 0x140000000 (das laufende Spiel lädt woanders, ASLR).

- **Zustandsobjekt des Clients**: Getter 0x140483d90 (die Mod findet ihn über das Muster „call; cmp dword [rax+198h], 1;
  sete al“, zwei Fundstellen, beide derselbe Getter). `+0x198` Eingabegerät (1 = Gamepad laut Code, 3 mit Maus und
  Tastatur gemessen), `+0x260/+0x264` Mausposition, **`+0x2CC` das Objekt unter dem Mauszeiger ohne den Helden**,
  `+0x2D4` dasselbe mit Held. Format: u32 Ref, Byte Art (2 = Objektmanager: Kreatur, Gegenstand; 1 = Weltliste: Tür,
  Truhe), danach drei Füllbytes ohne Bedeutung. Im Spiel geprüft: Sklave und Jägergehilfe Art 2, Tür Art 1
  (`cEntityDoor`, Ref = Ref der Weltliste), Held Art 2.
- Das Feld folgt nur **echten Mausereignissen** (SendInput); `SetCursorPos` allein lässt es stehen.
- **Interaktionshinweis** (`ingame_InteractPrompt`): Funktion 0x140254be0. Im Maus-Modus gilt er dem Objekt aus
  `+0x2CC`; im Gamepad-Modus dem ersten Eintrag einer Kandidatenliste (`this+0x50..0x58`, je Eintrag Ref + Art, bei
  `+0x10` die Art des Hinweises). Wie die Liste gefüllt wird: siehe „Kreuz per Taste“ (1.12.2026).
- **Gamepad Angriff/Interaktion**: 0x14025d1e0 (nur im Gamepad-Modus). Nimmt den ersten Kandidaten (oder ohne Ziel
  den Ort des Helden) und schickt dem Helden die Nachricht **0x14E** (erste virtuelle Funktion von `cEntityCreature`,
  Verteiler 0x140722f40). Aufbau der Nachricht (0x46 Bytes): `+0` Ziel-Ref und Art, `+8` dasselbe noch einmal, `+0x10`
  und `+0x28` Position des Ziels (je 24 Bytes), `+0x40..0x43` Schalter (`+0x41` Bit 0 = Ziel vorhanden; `+0x42/+0x43`
  = 2 bei Weltlisten-Objekt; `+0x43` 0x10/0x20/4 im Maus-Weg), `+0x44` Gamepad ja/nein, `+0x45`.
- 0x14E legt die Nachricht nur beim Helden ab (`+0x318`); 0x140961f1c holt sie mit 0x14F ab, kopiert sie in ein
  Ereignis und leert sie. Der Maus-Weg (0x140269530, schreibt auch `+0x2CC`) und der Stick (0x14025ead0) benutzen
  dieselbe Nachricht.
- **Ablauf in jedem Bild** (mitgeschnitten über einen Detour auf den Verteiler, mit Rücksprungadresse): der
  Bewegungs-Code liest (0x14F, +25eb96) und setzt (0x14E, +25f00a) den Befehl, dann setzt ihn der Maus-Code
  (+269e26: Ziel = Objekt unter dem Zeiger, Position = Weltpunkt unter dem Zeiger), dann holt ihn 0x140961ee0 ab
  (+961f66) und setzt einen leeren (+962003); zuletzt liest die Anzeige (+31bfe4). Wer davor selbst 0x14E schickt
  (die Mod läuft in `Rml::Context::Update`), wird überschrieben – daran scheiterte der erste Versuch.
- **Schalter, im Spiel mitgeschnitten:** Linksklick = `+0x41` = 1, Rechtsklick = `+0x41` = 2 (mit dem Ziel unter dem
  Zeiger oder Ziel 0); Zeiger auf einer Tür = `+0x42/+0x43` = 2 ohne Klick; `+0x43` = 0x10 zeitweise ohne Ziel;
  `+0x45` = 1 vom Bewegungs-Code, solange der Held zu einem angeklickten Punkt läuft. Die drei Bytes nach der Art in
  der Ziel-Kennung sind Füllmüll (0x30 0x30 0x30 gesehen): nur Ref und das Byte danach zählen.
- **Lösung (`src/order.cpp`):** Detour auf die Nachrichtenfunktion der Kreaturen. Steht ein Auftrag an, ersetzt die
  Mod bei jedem 0x14E an den Helden den Inhalt durch ihren Befehl (Ziel-Ref, Art, Position des Ziels, `+0x41` = 1,
  `+0x42/+0x43` = 2 bei Weltlisten-Objekten, = 1 bei Gegnern, sonst 0), bis er einmal mit 0x14F gelesen wurde; den leeren danach lässt sie
  durch. Drei Bilder lang, bei gehaltener Taste jedes Bild neu.
- **Im Spiel geprüft (Mauszeiger in der Bildecke):** Jägergehilfe 9 m und Soldat 18 m: der Held läuft hin, das
  Gespräch öffnet sich. Krug 11 m, 25 m und 30 m, auch durch ein Haus: er läuft hin und öffnet ihn. Keine Wirkung:
  Nonne in 47 m, Kobold in 57 m, Kobold 24 m entfernt und 19 m tiefer, Fass 25 m im Obergeschoss einer Hütte. Die
  Grenze liegt also zwischen 30 und 47 m, oder es fehlte ein Weg.
- **Gegner (27.11. abends, im Spiel geprüft):** Ein echter Linksklick auf einen Gegner trägt zusätzlich
  `+0x42/+0x43` = 1 („unter dem Zeiger ist ein Feind“): beim Drücken Schalter `00 01 01 01`, im nächsten Bild
  `00 00 01 01`, bei gehaltener Taste `01 00 01 01`. Ohne `+0x42/+0x43` = 1 greift der Held nicht an (so scheiterte
  `DirectOrders=2` beim Spieler). Mit ihnen: kurzer J-Druck = ein Schlag (39 → 6 Lebenspunkte), gehaltene Taste =
  weiterkämpfen bis zum Sieg; aus 16 m läuft der Held hin und kämpft. Getestet an den Wachen der Inquisition im
  Kloster des Lichts, die nach ihrem Quest-Gespräch feindlich werden. Die Mod schickt in jedem Bild `+0x41` = 1;
  die Nachbildung „ein Bild `+0x41` = 1, danach `+0x40` = 1“ ließ den Helden nicht mehr zu Gesprächspartnern laufen.
- **Eigene Bewegung bricht den Befehl ab** (geprüft: J auf die Wache in 23 m, sofort danach W: kein Gespräch).
- **Nicht geprüft:** Aufheben eines entfernten Gegenstands per Befehl, Rechtsklick per Befehl (N ist unverändert
  Maus), Gamepad-Modus. Gegenstände auf dem Bildschirm klickt J weiter mit der Maus; `[World] DirectOrders=2`
  schaltet auch sie auf Befehle, `0` schaltet Befehle ab.
- **Kreaturen mit Höhe 0 oder 1:** Viele Kreaturen des Objektmanagers haben die Höhe 0 bis 1 (im Kloster des Lichts
  32 von 256; im Brigantenlager die „Wegelagerer, 13–25 Meter, unten“). Sie waren mit dem Mauszeiger nicht zu finden
  und auf dem Bild nicht zu sehen; Befehle auf sie bewirkten nichts. Beobachtet: Inquisitionsgardistinnen hatten in
  50 m Entfernung die Höhe 1 und, als der Held näher kam, ihre echte Höhe – vermutlich sind es noch nicht aktivierte
  Figuren. Jede Kreatur liegt außerdem zweimal im Speicher (zwei `cEntityCreature` mit derselben Ref, vermutlich
  Server- und Client-Seite); bei den Wachen hatte eine Kopie die Höhe 1, die andere die echte. In den ersten 0x460
  Bytes unterscheidet sie nur die Höhe selbst. Die Mod sagt sie zurzeit als Gegner an („unten“). Offen, ob man sie
  ausfiltern soll.
- Aktionen `BINDING_DEFAULT_ATTACK`, `BINDING_INTERACT`, `BINDING_DEFAULT_SPELL` gibt es im Spiel, aber nicht in der
  Namensliste für `keybindings.txt`.
- **Das Spiel speichert beim Schließen des Fensters** (auch `CloseMainWindow`): `hero01.sacred2save` im Ordner
  `user` unter `%LOCALAPPDATA%/Sacred2Remaster`. Vor Testläufen sichern, danach zurückkopieren.
- In der Mod außerdem: `World::hovered()` liest `+0x2CC`; der Hinweis wird mit dem richtigen Namen angesagt, und J klickt bei
  sichtbarem Hinweis (nichts in der Liste gewählt) dort, wo der Zeiger steht (vorher den Zeiger mit einem echten
  Mausereignis „anstoßen“). Geprüft: Held lief zur gemeinten Figur.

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

## Schmied (27.11.2026: aus Dateien und Code; nur mit einem Testaufbau geprüft)

- Datei `Remaster\ui\Ingame\trader_blacksmith.rml`. Auffüllen: 0x140410c00. Feste Teile: `#offence-button`,
  `#defence-button`, `#magical-button` (Schärfen / Härten / Veredeln = `forge_material_weapon/armour/magic`,
  Gegenstandstypen 10379 / 10377 / 10378) mit `#…-tooltip` (das Spiel schreibt beim Öffnen Name und Werte hinein;
  0x140415450), `.target-item` mit `#target-item-icon` und `#item-tooltip`, `#forge-button` mit `#forge-price`
  (`can-be-purchased` / `too-expensive`), `#close-button-text`, `#blacksmith-tooltip` (Hilfe).
- Sockel in `#item-slots-panel`: `<div class="empty-rune-slot rune-<art>-big" id="<index>" onclick=
  "OnBlacksmithItemForgeSlotClick" …>`, belegt nur mit Kind `<img class="forged-in-item">`. Art aus Satz +0x1c:
  2 `rune-damage`, 3 `rune-bronze`, 4 `rune-silver`, 5 `rune-gold`. Klasse `unusable`, solange das Getragene nicht
  passt (0x1404148c0). Werte: `div.bonus-stat-container` > `.stat-name` + `.stat-value` (0x14043a370).
- Ablauf im Code: Heldenbehälter 4 = Mauszeiger, 9 = `cBlacksmithInventory`. Klick auf den Platz mit Getragenem:
  `cEventItemTransfer` 4 → 9; ohne: zurück. `cEventForge` (Typ 0x89): Modus 0 Kunst kaufen (Art 1 Schaden, 0
  Verteidigung, 2 Magie), 1 in Sockel einschmieden, 2 Ausschmieden, 3 Schmieden ausführen (`OnForge`), 5 abbrechen
  (vermutet). Preis: `Forge_PricePerSlot = 500` in `balance.txt`, Faktoren Bronze/Silber/Gold 1000/1070/1150.
  Öffnen: 0x140402430; `#smithy-button` im Inventar öffnet das Fenster mit der Fertigkeit Schmiedekunst ohne Schmied
  (der Seraphim hat sie nicht).
- Gegenstands-Tooltip: `#weapon-slots-panel` > `div.rune-<art>-big.item-forge-slot-big`, belegt mit
  `img.item-forge-slot-forged-in-item-big` (0x140441150). `tooltip.cpp` sagt daraus „N Sockel: …“ (ungeprüft: der
  Testheld hat keinen Gegenstand mit Sockeln).
- Mod: `src/smith.cpp` (Liste, Klick, Rückfrage beim Ausschmieden, Änderungen ansagen, Gamepad über `:hover`),
  Bereich `Forge` in `inventory.cpp`. **Testaufbau:** Zeile `m` in `Sacred2A11y-pad.txt` (`Smith::mock`) lädt die
  echte Datei und füllt sie wie der Code; damit geprüft: alle Zeilen, Navigation, Rückfrage, Tab mit Rucksack, Klick
  ohne Absturz. **Nicht geprüft:** alles, was die Spiellogik braucht (Einlegen, Kaufen, Einschmieden, Preis, „passt“,
  Tooltip belegter Sockel, Gamepad-Auswahl, ob der Rucksack neben dem Schmied offen ist, Fehlermeldungen).

## Vasallen / Begleiter (27.11.2026)

- Im Spiel geprüft (Trägersklave, Kreatur 1854): Kreatur `+0x414` = Ref des Besitzers (46 = Held), `+0x308` =
  Gruppen-Kennung (46; beim Helden selbst ebenfalls 46 = seine Ref). `World::Creature::mine` = Besitzer oder Gruppe
  des Helden. Beschworene Diener und Quest-Begleiter (`addToGroup`) sollten dieselben Felder haben: ungeprüft.
- Befehl: Held `+0x2F8` → Block, Byte `+0x100`: Bits 0–1 Reichweite (0 nah, 1 Halbdistanz, 2 ausschwärmen; Radien
  300 / 500 / 800), Bit 2 = als Gruppe angreifen. Im Spiel geprüft: Punkt (`binding_toggle_minion_attackrange`, 0x4B,
  Gamepad Dreieck) zählt die Reichweite weiter, Minus (`binding_toggle_minion_attackmode`, 0x4C) schaltet Bit 2, Komma
  (`binding_minion_status`, 0x4D) zeigt den Modus. `keybindings.txt` gilt, nicht `options.txt`. Das Spiel zeigt
  „Befehl: …“ in `hud_FadingText` (wird von `hud.cpp` gesprochen) und schreibt das Byte als `minion_behavior` in
  `%LOCALAPPDATA%\Sacred2Remaster\options.txt` (liegt nicht im Spielstand-Ordner: nach Tests zurückstellen).
- `hud_hirelings`: 0x1404c8d30 holt die Gruppe des Helden aus dem `cGroupMgr`; je Mitglied
  `div.hireling-background` > `progress.hireling-hp` (Wert = Leben / Maximum · 0,8 + 0,1) + `img.hireling-icon`; kein
  Name, kein Klick. Das Lebensmaximum liest die Mod nicht; „wenig Leben“ misst sie am höchsten gesehenen Wert.
- Strg + Klick auf einen Gegner (`binding_forced_attack`) = die Begleiter greifen ihn an; von der Mod aus nicht
  gebaut.
- VK 0xBF (deutsche Taste #) öffnet die Konsole des Spiels, die dann alle Tasten schluckt.

### Begleiter: Ausrüstung und Heiltrank (28.11.2026)

- Ausrüstung für Begleiter gibt es nicht: kein Fenster unter `Remaster\ui`, `hud_hirelings` ohne Klick, die
  Spieltipps nennen nur Befehle. Diener werden über Modifikationen der Kampfkunst stärker.
- Spieltipp 223097533: der Heiltrank des Helden (`binding_heal`, Leertaste) heilt Questbegleiter mit. **Im Spiel nicht
  bestätigt:** am Ladeort der Dryade verlor in mehreren Minuten niemand Leben, und bei voller Gesundheit verbraucht
  die Leertaste keinen Trank (Zähler blieb 11).
- Zahl der Heiltränke: `hud_taskBarCenter`, `#slot-l-0` > `div.stack-count` (geprüft: 11; Bild `002919a` = Typ 2919
  `potion_heal_small`). Die übrigen Plätze `slot-l-1..5` sind die anderen Tränke (`SelectPotion(n)`).
- `Minions::watchPotions`: sinkt der Zähler, sagt die Mod eine Sekunde später das Leben der Begleiter und den Rest
  („Heiltrank. Till Spiegeleule, Leben 72; … Noch 10 Heiltränke“) und schreibt vorher/nachher ins Log („Minions: after
  the potion …“). Dieser Weg lief im Spiel noch nie durch – beim ersten echten Trank des Spielers das Log ansehen.
- Der Objektmanager-Vektor, den `tools`-Skripte über die Suche nach dem Heldenzeiger finden, ist nicht immer der
  richtige (mehrere Listen enthalten den Helden; eine davon ist nicht nach Ref geordnet und zeigt starre Werte).

### Tränke (28.11.2026)

- Plätze: `hud_taskBarCenter`, `#slot-l-0 … #slot-l-5` (`SelectPotion(n)`), je `div.stack-count` und `img.icon-item`
  mit `src` = `…/00<Typ>a.dds`. Bei der Dryade im Spiel gelesen: Platz 0 Typ 2919 „Schwacher Heiltrank“ 11, Platz 1
  Typ 2910 „Schwacher Trank des Mentors“ 0, Platz 2 Typ 2916 „Schwacher Sog der Hölle“ 0, Platz 3 Typ 2918
  „Heiltrank“ 0, Plätze 4 und 5 gesperrt.
- Typ → Trank (`blueprint.txt`; groß, mittel, klein): Heiltrank 2917/2918/2919 (Blueprint 59/58/57); Trank des
  Mentors 2908/2909/2910 (654/655/656, `BONUS_MENTOR` +50 % Erfahrung); Sog der Hölle 2914/2915/2916 (652/651/650,
  `BONUS_BANISH_UNDEAD_POTENTIAL`); Elixier der Genesung 2911/2912/2913 (657/659/653, `SB_power_mend_dot`); Trank der
  Konzentration 2920/2921/2922 (649/648/647, `SB_power_concentrate`).
- Dauer: `balance.txt` `Potion_small_duration = {9000,8000,7000,5500,4000}`, `_middle_ = {9000,9000,8000,7000,6000}`,
  `_big_ = {9000,9000,9000,9000,7500}` je Schwierigkeitsgrad. Die Mod nimmt 90 Sekunden (Bronze, Einheit als
  Hundertstelsekunden **angenommen**) für Mentor und Sog der Hölle. Nicht im Spiel gemessen.
- Anzeige für Sehende: in `Remaster\ui\HUD` kein Balken und keine Zahl für die Dauer. Die Plätze kennen
  `.potionSlot:selected`; ob das die laufende Wirkung zeigt, ist offen (die Mod loggt bei `Log=2` „Potions: slot N …
  selected a -> b“).
- `src/potions.cpp`: sinkt ein Zähler außerhalb von Fenstern (`Menu::active()`), gilt der Trank als genommen. Im Spiel
  geprüft ist nur das Lesen der Plätze; ein genommener Trank lief noch nie durch (bei voller Gesundheit verbraucht das
  Spiel keinen Heiltrank; andere Tränke hatte die Dryade nicht; den Händler Ryean bekam ich mit J nicht geöffnet –
  nach dem ersten J („J orders the hero to 'Händler Ryean'“) lief die Heldin hin, weitere J-Drücke hinterließen keine
  „Clicks“-Zeile; Ursache nicht untersucht, der Mauszeiger stand dabei auf einem Objekt Typ 1036 mit Hinweis „Öffnen“).
- Unbenannt beim Hinweis gesehen: Weltliste `cEntityObject` Typ 1036, Hinweis „Öffnen“ (beim Händler in Sektor 21/25).

## Noch offen

- Türen, Truhen, Teleporter, Schreine: nicht im Objektmanager (der hat nur Figuren und Gegenstände); vermutlich
  `cWorldObjectMgrClient`.
- Gegenstände am Boden: im Objektmanager (`cEntityWeapon`, `cEntityArmor` …; Sektor 0/0 = im Inventar), Namen noch
  offen (`locale\...\Itemnames*.csv`, Präfix-Hash suchen).
- Sichtbarkeit: zurzeit ein Kreis von 30 m und ±10 m Höhe. Besser: Projektion mit der Kameramatrix, Innenräume
  (die Nonnen im Kloster stehen hinter einer geschlossenen Tür und werden von außen nicht genannt, weil sie zu weit
  weg sind, nicht weil die Mod das erkennt).
- Das Spiel nimmt den Mauszeiger für die Welt nicht aus `SetCursorPos`; Namen per Darüberfahren abzugreifen ging nicht.

## Ebenen und Durchgänge (Höhlen)

- Die Ebene einer Position (`Pos.sz`) ist 0 an der Oberfläche und **-1 / -2** in Höhlen (nicht 1 / 2); die Navi-Dateien
  dazu heißen `D1` / `D2`. Höhlen liegen in denselben Weltkoordinaten unter der Oberfläche.
- `scripts\server\triggervolumes.txt`: `mgr.addTriggerVolume({ pos="x,y,z", …, onenter =
  "teleport:sector(sx,sy,Ebene);dest(x,y,z);" }, sx,sy,Ebene)` – Ort des Auslösers in seinem Sektor und wohin er den
  Helden setzt. 712 solche Durchgänge (251 von 0 nach -1, 269 zurück, der Rest zwischen Höhlenebenen und an der
  Oberfläche). `GameData::passages()`.
- `quest.txt` nennt die Ebene einer Aufgaben-Figur (`layer = -1`). Beispiel Quest 2810 „Die Höhle der Piraten“: Figur
  8034 bei (65300, 79550) auf Ebene -1; Eingang bei (64641, 77031) an der Oberfläche, er führt nach (64886, 77229) in
  der Höhle; von dort 107 m Weg im Netz `020_024_D1`. Vor dem 28.11.2026 sagte die Führung über der Figur „Angekommen“.
- Im Spiel geprüft: an der Oberfläche führt die Quest zum Eingang. Nicht geprüft: dass der Held in der Höhle wirklich
  Ebene -1 meldet und die Führung drinnen weitergeht (außerhalb des Spiels mit `NAVLAYER=-1 navtest …` gerechnet).
- Im Spiel bestätigt (Log des Spielers, 28.11.2026 23:21): in der Höhle meldet der Held Ebene -1, die Führung ging
  drinnen weiter bis „Angekommen: Kapitän Jolin“.
- Zwei Fehler danach behoben: (1) Die Wegsuche hielt die Knoten aller Ebenen in einer Tabelle; in der Höhle schloss
  sie an Knoten der Oberfläche darüber an und führte entlang der Straßen oben (jetzt je Ebene ein eigener Graph,
  `g_byLayer`). (2) Der Ausgang wurde nur nach Luftlinie gewählt und war der einer anderen Höhle (20,26; die
  Piratenhöhle 20,24 hat nur den Ausgang bei (64828, 77146)). Jetzt: findet die Wegsuche zu einem Durchgang keinen
  Weg, nimmt die Führung den nächstbesten (`g_deadEnds`). Die Höhlen-Netze unter 19–22 / 23–27 sind vier getrennte
  Teile (132, 117, 81, 66 Knoten). Außerhalb des Spiels geprüft, im Spiel noch nicht.

## Figuren mit Quest: Kettenquests und der Hinweis „Reden“ am Gamepad (29.11.2026)

- **Fehlmeldung „Quest“ bei Thelal (Schlehenfurt, Task 3285):** Quest 1177 „Der Koboldkoenig 1v3“ hat kein
  `reportcompletion_to`, wird aber von 1176/1180/3433 fortgesetzt (`continues_quest_id = 1177`). Das Spiel führt Teil 1
  im Zustand 8 (TaskFulfilled), solange die Kette läuft; die Figur hat dann nichts zu sagen (Kreuz richtet den
  Befehl an sie, es öffnet sich kein Fenster, über ihr steht kein Zeichen). Regel jetzt (`gamedata.cpp`): abgegeben
  wird bei `reportcompletion_to`; ohne dieses Feld beim Questgeber nur, wenn `report_required = 1` und keine andere
  Quest sie fortsetzt. Das Log nennt je Figur einmal den Grund („WorldSounds: task creature … has a quest: quest …
  is in state …“).
- **Hinweis im Gamepad-Betrieb:** `World::hovered` (+0x2CC) ist dann der stehengebliebene Mauszeiger (Brunnen, Mauer)
  und sagt nichts über den Hinweis; die Mod nimmt die nächste Figur (`whatIsNear`). Wen das Spiel wirklich meint,
  steht erst im Befehl nach Kreuz/R1: 0x14E mit `gamepad` = 1, Ziel-Ref, Schalter `00 01 00 00`. `Order::padTarget`
  merkt ihn sich, `Prompt` sagt danach den Namen der Figur („Prompt: the gamepad's command goes to …“).
- **J:** Der Listencursor bleibt stehen, wo er zuletzt war (eine Truhe von vor Minuten); J ging dorthin statt zur
  Figur mit dem Hinweis. Jetzt gilt, was zuletzt kam: Hinweis nach der Listenwahl → die Figur des Hinweises.
- Umgebungsliste und Hinweis nennen Figuren mit Quest mit dem Wort „Quest“ (`WorldSounds::hasQuest`).

## Reise-Quests mit Figur als Station (29.11.2026)

- `questReach.stationsN` ist nicht immer ein Gebiet (`p1`/`p2`): 584-mal steht dort `taskcreature`, 144-mal
  `worldobject` (Kennung aus `worldobjects.txt`: `px/py/pz` im Sektor `sx/sy`, Ebene `sz`), 8-mal `taskitem`. Die Mod
  las nur Gebiete; Quest 2780 „Tutorial Schmied“ (Station = Figur 7988, Räuberanführer bei (66350, 85450), Ebene -1)
  hatte deshalb kein Ziel, und die Führung fiel auf den Questgeber Michel zurück. Jetzt gelesen (`gamedata.cpp`,
  136 von 144 Weltobjekten gefunden). Die Führung sagt dazu „<Questtitel>: Questziel“ bzw. „: Abgabe“.

## Enge Nischen: Truhe hinter der Wand (29.11.2026)

- Räuberhöhle der Quest „Tutorial Schmied“ (Sektor 20/26, Ebene -1): Truhe 711 bei (65550, 85618). Sie wird aus einer
  Nische geöffnet, die laut Navigationsnetz nur 14–20 Einheiten (0,4–0,5 m) breit ist (Wegpunkte 11652 → 11653 →
  11654 bei (65588, 85611), 39 vor der Truhe). Mit J läuft der Held hinein und steht bei (65584, 85609).
- Das Feinraster (Zellen 25) kommt in so enge Gänge nicht: sein Weg endete 80–100 vor der Truhe an der Wand. Jetzt
  fragt `search` zusätzlich den Graphen, wenn das Raster nicht ankommt, und nimmt dessen Weg, wenn sein letzter
  Wegpunkt näher am Ziel liegt (`navgraph.cpp`).
- „Angekommen“ galt ab 3,5 m Luftlinie, auch durch eine Wand. Jetzt nicht mehr, wenn zwischen Held und Ziel ein
  Hindernis liegt (`Walls::blocked`, bis 30 vor dem Ziel); unter 1,5 m gilt es immer (`guide.cpp`).
- Prüfung außerhalb des Spiels: navtest mit NAVLAYER=-1 (im Scratchpad gebaut; build.bat ließ sich aus PowerShell
  nicht starten, cl direkt aufrufen).

## Sammel-Quests: erledigte Ziele und Schmuck am Boden (29.11.2026)

- Quest 2781 „Tutorial Schmied 1c“: vier `taskitem` (1223 Rune, 1228 Ring, 1230 Amulett, 1231 Buch), jeder mit eigenem
  Ort in `createTaskItem`. Die Ziele der Questseite (`#quest-task-list`) stehen in derselben Reihenfolge wie die
  `drop`-Einträge; erledigte tragen `quest-list-icon-won`. Die Führung nahm den nächstgelegenen Ort aller vier und
  führte so zu schon geholten Gegenständen. Jetzt gibt das Logbuch die erledigten Ziele mit (`goalsDone`), und
  `QuestGuide::track` lässt sie aus, wenn die Zahl der Ziele zur Zahl der Gegenstände (oder Figuren) passt. Mit dem
  Gamepad wird das Ziel erst gesetzt, wenn die Seite nach Kreuz erschienen ist.
- Ringe, Amulette und Runen sind `cEntityForge` (FAMILY_FORGE), nicht `cItemBase`: `World::groundItems` kannte die
  Klasse nicht, der Ring der Quest lag bei (65900, 85750) ohne Klang und ohne Listeneintrag. Jetzt aufgenommen; im
  Spiel geprüft: „Ring, Nordosten, 5 Meter“, J läuft hin, zweites J hebt auf („Michels Ring aufgenommen“).

## Kombomeister / Runentausch (29.11.2026, im Spiel gemessen bei Zamanar in Schlehenfurt)

- Fenster: `trader_Topbar` (Reiter `inventory-tab`, `buy-tab`, zur Laufzeit `combomaster-tab`; öffnet auf
  Kombomeister) + `ingame_Inventory` + `trader_combomaster` („Runentausch“). Auf „Kaufen“ steht statt dessen
  `trader_items`. Tastatur: 1 / 3 wechseln die Reiter, Gamepad L1 / R1.
- `trader_combomaster`: vier `div.rune-slot#0..3` (`OnRuneSlotClick`); eine Rune darin ist
  `img.selected-rune-icon src=…/012418a.dds`. Auswahl: `#hero-text`, `#aspect-text`, `#rune-text`, je zwei Knöpfe
  (`CombomasterOnHeroPrev/Next`, `…AspectPrev/Next`, `…CombatArtPrev/Next`; 7 Klassen, 3 Aspekte, 5 Künste, laufen
  um; Klassenwechsel setzt Aspekt und Kunst neu). `#buy-rune-button` ist versteckt, bis eine Rune eingelegt ist;
  `#rune-price` mit Klasse `too-expensive` bzw. `can-be-purchased`. Preis: 1 Rune 125000, 2 Runen 25000, 3 Runen
  5000 (ohne Rune steht 500 im versteckten Knopf). Kauf: Plätze leer, Gold weniger, Rune im Rucksack (nicht
  nachgesehen, wo).
- Einlegen: getragene Rune + Klick auf den Platz; Klick auf belegten Platz nimmt sie wieder an den Zeiger.
  `Element::Click()` reicht dafür (kein Mauszeiger nötig), auch für die Pfeilknöpfe und Kaufen.
- Gamepad: Auswahl (`:hover`) auf `div.rune-slot`, den Pfeilknöpfen (`button.selector-button-left/right`) und den
  Knöpfen unten. Kreuz auf leerem Platz ohne Getragenes → Reiter Inventar; dort Kreuz auf einer Rune
  („Transferieren“) → Rune am Zeiger, zurück auf den Reiter Kombomeister; Kreuz auf dem Platz legt ein.
- Kombomeister erkennen: `creatures.txt`, Name der Kreatur enthält `combatmaster` / `combomaster` (Zamanar: 116
  `Helf_interact_combatmaster`, JOB_TRADER; andere JOB_CASTER). Ebenso `blacksmith`, `goldsmith`, `horsetrader` /
  `unicorntrader`, `merchant` / `_trader_` (`GameData::job`).
- Mod: `src/combomaster.cpp` (Liste, Tasten, Gamepad, Änderungen, Kauf), Bereich `Runes` in `inventory.cpp`.
  Bekannt: mit dem Gamepad kommt nach dem Einlegen die Zeile zweimal kurz hintereinander (Auswahl und Änderung);
  der Name der Rune im Platz ist der des zuletzt von der Mod angesagten Gegenstands.

## Schmied im Spiel gesehen (29.11.2026, Meisterschmied, hero03)

- Fenster wie beim Kombomeister: `trader_Topbar` (Reiter `inventory-tab`, `buy-tab`, `blacksmith-tab`, öffnet auf
  Schmied) + `ingame_Inventory` + `trader_blacksmith`. Die Ware auf „Kaufen“ wechselt bei jedem Besuch.
- Der Ablauf aus dem Code stimmt: getragener Gegenstand + Klick auf `div.target-item` legt ihn ein
  (`#target-item-icon` bekommt das Bild, `#item-slots-panel` je Sockel ein `div.empty-rune-slot.rune-<art>-big`);
  Klick auf eine Schmiedekunst hängt sie an den Zeiger (`mouse_Inventory` mit Bild 010377–010379); Sockel, die das
  Getragene nicht nehmen, bekommen `unusable`; Klick auf den Sockel schmiedet ein, `#dynamic-bonus-stats` zeigt die
  neuen Werte, `#forge-button` erscheint mit `#forge-price`; „Schmieden“ nimmt das Gold und legt den Gegenstand in
  den Rucksack zurück (Platz wieder leer). Preise gesehen: Härten in Silbersockel 956 Gold (Weste Level 5) und 588
  Gold (Gesellenstück Level 5).
- **Ein Schadenskanal (`rune-damage`) nimmt keine Schmiedekunst** (nur Trophäen). Ein Schild ohne Sockel ließ sich
  gar nicht einlegen (blieb am Zeiger).
- Gamepad: Auswahl (`:hover`) auf `div.target-item`, den Bildern der Künste (`img.blacksmith-art-icon`, links), den
  Sockeln (rechts, untereinander) und den Knöpfen. Kreuz auf dem leeren Platz ohne Getragenes → Reiter Inventar;
  Kreuz auf einem Gegenstand dort → am Zeiger, zurück zum Schmied; Kreuz legt ein.
- Mod (`smith.cpp`): Sockelart mit dem, was sie nimmt; „Kein Sockel … nimmt eine Schmiedekunst“; Name des
  eingelegten Gegenstands (das Bild kommt, während der Gegenstand noch am Zeiger hängt); „Aufgenommen:
  Schmiedekunst …“ (`Smith::carriedArtName`); „Geschmiedet: … Gold“ aus dem Gold des Rucksacks; das Inventar
  schweigt, solange die Auswahl im Schmied steht (`Smith::padSelected`).

## Stockwerke: Figuren über und unter dem Helden (30.11.2026)

- **Meldung:** Hauptquest, „mit dem Ortsvorsteher reden“: Quest-Klang und „Angekommen“ im Haus, aber niemand da; die
  Liste sagte „hier, oben“. Befund: Die Position stimmt. Ortsvorsteher Throdeth (Aufgaben-Figur 1118, Schlehenfurt)
  steht bei (69129, 85619) auf Höhe 472, im **Obergeschoss**; das Erdgeschoss liegt auf 272, der Platz vor dem Haus
  auf 240. Die Führung rechnete flach: Das Feinraster endete unter ihm, „Angekommen“ kam ab 5 m Höhenunterschied
  (Grenze war 200, er stand genau 200 über dem Erdgeschoss).
- **Das Wegenetz kennt die Treppe:** Wegpunkte 162317 (69220, 85316) Erdgeschoss → 162319 → 162321 → 162324 →
  162329 → 162330 → 162331 → 162332 (69111, 85624) oben. Die Treppe läuft im Haus an der Nordwand nach Westen hoch.
  Im Spiel geprüft: J auf Throdeth lässt den Helden genau diesen Weg laufen (nach 3 s bei (68933, 85347, 452)), das
  Gespräch geht auf.
- **Höhen der Navi-Dateien liegen 35 über dem Boden der Figuren** (an sechs Stellen des Logs gemessen: 33 bis 46; Held
  240 ↔ Wegpunkt 275). `Obstacles::kAboveGround` zieht das beim Lesen ab (Wegpunkte und Hindernis-Umrisse).
- **Wegsuche (`navgraph.cpp`):** „anderes Stockwerk“ = Ziel mehr als 100 höher/tiefer als der Held **und** bei einem der
  beiden gibt es innerhalb von 300 (flach) einen Wegpunkt auf der Höhe des anderen. Dann kein Feinraster, sondern
  der Graph; Ein- und Ausstieg nur an Wegpunkten des eigenen Stockwerks (±100 + 10 % der Entfernung), Begradigen der
  Enden nur ohne Stockwerkswechsel (`sameFloor`). `Result::floors` meldet es der Führung.
- **Führung (`guide.cpp`):** kein „Angekommen“ bei mehr als 120 Höhenunterschied (Figuren mit echter Höhe, oder wenn
  die Wegsuche Stockwerke fand); der Wegabschnitt des Helden wird nur unter denen seiner Höhe gesucht (der Weg nach
  oben läuft über dem Erdgeschoss zurück); Ansage „Das Ziel liegt weiter oben, der Weg führt hinauf: …“; Figuren, die
  das Spiel noch nicht gesetzt hat (Höhe 0 / 1), zählen mit der Höhe des Helden (`Target::placed`).
- **Dazu:** Umgebungsliste sagt „5 Meter höher“ statt „oben“; Figuren zum Reden klingen nur auf der Höhe des Helden
  (`WorldSounds::thingInView`, wie Truhen); der Hinweis nimmt keine Figur eines anderen Stockwerks („Öffnen:
  Ortsvorsteher Throdeth“ war die Tür darunter); ein Quest-Symbol der Karte wird zur Figur der Tabellen an der Stelle
  (`QuestGuide::figureAt`, `GameData::taskCreatureAt`, Umkreis 150), mit ihrer Höhe.
- **Im Spiel geprüft (30.11.2026):** Liste, Ziel aus der Liste und von der Karte, Ansagen, Weg des Helden per J bis
  zum Gespräch, „Angekommen“ erst oben. **Nicht geprüft:** der Weg mit dem Gamepad Schritt für Schritt nach dem Ton;
  dass der Quest-Klang unten wirklich schweigt (nur gebaut); ein Ziel weiter unten.
- **Alle Aufgaben-Figuren gegen das Wegenetz geprüft** (Skript nur im Scratchpad): 5976 Figuren haben einen Ort; 1423
  mit Höhe, davon 4 ohne Boden auf ihrer Höhe in 10 m (6736, 2560, 10026, 9903), 310 an Stellen mit mehreren
  Stockwerken (wie Throdeth, jetzt behandelt); 4408 ohne Höhe in der Tabelle (die Führung nimmt die Höhe des Helden,
  bis die Figur auftaucht), 145 ohne Wegpunkt in 10 m. Die Orte selbst (x, y) waren in keinem geprüften Fall falsch.

## Logbuch am Gamepad: Kapitel, Bücher, Statistik (30.11.2026)

- **Meldung:** nach Annahme der Klassenquest „Gefallene Helden“ zeigte das Logbuch „nur noch drei Einträge, die nicht
  vorgelesen werden“; Bücher und Statistik am Gamepad stumm.
- **Kapitel:** `ul#chapter-button-list` hat zwölf `li.chapter-button` (`OnChapterClick(0..11)`, Text „I“ … „XII“),
  sichtbar sind nur die mit Quests: bei hero03 Kapitel I (19 Quests) und **XI (nur die Klassenquest 1926)**. Das
  gezeigte trägt `current-chapter`. Am Gamepad: Steuerkreuz links setzt die Auswahl (`.hover`, `:hover`) von der
  Quest auf den Kapitel-Knopf, hoch / runter wechselt den Knopf, und **das Kapitel unter der Auswahl wird sofort
  gezeigt** (kein Kreuz nötig); rechts geht zurück in die Quests. Die Mod sagte Kapitel-Knöpfe am Gamepad nicht an:
  Der Spieler stand in Kapitel XI, ohne es zu wissen („3 Einträge“ = 2 Kapitel-Knöpfe + 1 Quest). Nach einem Neustart
  zeigt das Logbuch wieder Kapitel I. Jetzt: Ansage des Kapitels beim Öffnen und auf dem Knopf (mit Questnamen),
  römische Zahl als Zahl; am Gamepad zählt „N von M“ nur noch die Quests.
- **Bücher:** das gewählte Buch trägt die Klasse `focus` (`li.book-title.focus`, kein `hover`); `#book-content` zeigt
  es sofort. Kreuz tut dort für das Buch nichts (es setzt nebenbei die zuletzt gewählte Quest auf `:checked`). Die Mod
  sagt das Buch an und liest die Seite; Kreuz liest noch einmal.
- **Statistik:** keine Auswahl des Spiels, das Steuerkreuz bewirkt dort nichts → die Mod nimmt es für ihre Liste
  (hoch / runter, rechts = erster Erfolg, links = erster Wert). Punkte in `#stats-points-content`.
- **Im Spiel geprüft (Test-Pad, Stand des Spielers 18:12):** alle Ansagen oben, Kapitelwechsel hin und zurück, Kreuz
  auf „Gefallene Helden“ (Seite gelesen, Führung zum „Ehemaligen Soldaten“), vier Bücher, Statistik-Schritte.
  **Nicht geprüft:** mit dem echten DualSense; ob sehr lange Bücher von der Sprachausgabe ganz gelesen werden
  (übergeben wird der ganze Text); welches Kapitel das Spiel beim Öffnen wählt (beim Spieler war es XI, nach Neustart I).
- **Nachtrag 30.11.2026 19:25 (Kirche von Thylysium, Klassenquest „Angehörige“):** Die Mod sagte „Das Ziel liegt weiter
  oben“, obwohl es 5 m neben dem Helden lag. Zwei Fehler der Stockwerks-Änderung: (1) `QuestGuide::figureAt` nahm im
  Umkreis 150 die Aufgaben-Figur 3765 einer fremden Quest (91 neben dem Symbol bei (88002, 78391)); alle echten Treffer
  in den Logs lagen genau auf dem Symbol, der Umkreis ist jetzt 40. (2) Orte ohne eigene Höhe behielten die Höhe des
  Helden vom Setzen (90, vor der Kirche); der Kirchenboden liegt in Stufen tiefer (87 / 37 / -13 / -73, Podest beim
  Ziel -47), also galt das Ziel als „anderes Stockwerk“ und „Angekommen“ blieb aus. Jetzt `Guide::heightUnknown()`:
  solche Orte liegen immer auf der Höhe des Helden. Nur übersetzt, im Spiel noch nicht geprüft.
  **Im Spiel geprüft (19:30, Stand des Spielers):** Symbol als Ziel → „Questgegenstand“ auf Heldenhöhe, Feinraster,
  „Angekommen“ auf dem Podest (87993, 78392, -47); dort liegt der Questgegenstand „Buch 1“ (Q nimmt ihn: „Register
  wiederbelebter Helden aufgenommen“). Nach dem Neuladen zeigt die Karte das Ziel als `item` statt `active_cq`.
  Kreuz am Test-Pad nahm ihn im Stand nicht auf (kein Hinweis ohne Stick-Druck zum Gegenstand).

## Kreuz per Taste: J ruft den Gamepad-Code des Spiels (1.12.2026)

Adressen als VA bei Basis 0x140000000, exe vom 26.11.2026. Statisch zerlegt (`tools/s2re.py`, `s2py.py`), danach im
Spiel mit Tastatur und Test-Pad gemessen (`[Debug] Log=2`: nach jedem Kreuz- oder J-Druck schreibt `Order` eine
Sekunde lang jede Ablage und jedes Lesen des Helden-Befehls mit der Stelle im Spielcode ins Log).

**Was Kreuz im Spiel tut**

- **Eingabeobjekt** `g_input` (globaler Zeiger 0x14160ABD0): `+0x50` Vektor der Kandidaten (je 0x18 Bytes: Ref u32,
  Art u8 – 2 Objektmanager, 1 Weltliste –, Entfernung `+8`, Wertung `+0xC`, Art des Hinweises `+0x10`), `+0x68`
  zweite Liste (Markierungen), `+0x80` Map Aktion → Phase, `+0x90` Merker „Aufsammeln mit Interaktion“, `+0x98`
  Vektor der Angriffsziele, `+0xB0` Eingabemodus: 1 Welt, 2 Fenster offen, 3 Zwischensequenz, 0 Menü.
- **Bild-Ablauf** 0x1402603b0: Modus setzen (0x14024e1e0; bei jedem Wechsel 0x14025f940: alle Aktionen neu anmelden
  und den Kreuz-Zustand zurücksetzen, 0x14025f6e0) → Kandidaten sammeln 0x140250320 (**ohne Geräteprüfung**: lebende
  Kreaturen und Weltlisten-Objekte in Reichweite, vor dem Helden – Skalarprodukt mit der Blickrichtung ≥ 0 –,
  sortiert) → `updateInputSystem` von TheForge (ruft die Tastenrückrufe) → Hinweis 0x140254be0 → Bewegung
  0x14025ead0 → Kamera → Angriff je Bild 0x1402607f0.
- **Hinweis-Arten** (Kandidat `+0x10`), im Spiel gesehen: 2 „Reden“, 3 „Händler“, 7 „Öffnen“, 8 „Schliessen“,
  9 „Benutzen“ (Götterstatue), 11 „Aktivieren“ (Seelenstein). Gegenstände am Boden sind keine Kandidaten.
- **Kreuz** = Aktion 0xb7, angemeldet in 0x14024a660 mit dem Lambda 0x14022a3e0 → 0x140248600(x, Kontext).
  Drücken: Angriffsziele sammeln (0x14024ecc0); gibt es keinen Kandidaten oder gibt es Angriffsziele, der
  Angriffs-Zweig 0x14025ccb0 (setzt nur Merker; solange „gehalten“, schickt 0x1402607f0 in jedem Bild den Befehl:
  mit Ziel `01 00 00 01`, ohne Ziel `01 00 00 20` und ein Punkt vor dem Helden); sonst die Interaktion 0x14025d1e0
  (ein Befehl mit dem ersten Kandidaten: `00 01 00 00`, bei Weltlisten-Objekten `00 01 02 02`). Loslassen (Phase 3)
  geht an beide; sind keine Tasten mehr gehalten, setzt 0x14025f460 zurück und schickt einen leeren Befehl.
- Viereck = 0xb9 (Lambda 0x14022a2f0, direkt der Angriffs-Zweig, Befehl mit `flags[1] |= 2`). R1 = 0x1b:
  Aufsammeln-Ereignis und Interaktion (0x140255040). Die Aktionen 0xb7/0xb8/0xb9 sind nur im Modus 1 zugeordnet.
- **Alle diese Stellen arbeiten nur bei Zustand `+0x198 == 1`** (`isGamepad` 0x14025afd0 und direkte Vergleiche).
  Das echte Umschalten (`setInputDevice` 0x140482b60: Oberfläche benachrichtigen, Fenster neu bauen) geschieht nur
  über 0x140254b80 aus drei allgemeinen Rückrufen (0x14025c1f0, 0x14025d690, 0x14025da70), nicht aus dem Lambda.
- **Phasen** (TheForge 0x180032a07 ff.; im Spiel bestätigt, `Log=3`): Druck = Phase 0 und im selben Bild 1,
  Loslassen = 3, dazwischen nichts. Jede Aktion hat zwei Anmeldungen (allgemeine 0x14025b080 und die eigene).
- **Befehl des Helden** (0x14E ablegen, 0x14F lesen): Ablagestellen mit Rücksprung +25d36d (Interaktion), +25f00a
  (Bewegung, jedes Bild; ruht, solange der Merker „losgelassen“ 0x1415D110C auf 0 steht), +25f56c (Zurücksetzen),
  +260adb (Angriff je Bild), +269e26 (Maus-Code), +962003 (Abholen legt nach dem Lesen +961f66 einen leeren Befehl
  ab: Ziel 0, keine Schalter, beide Positionen mit Ebene 0x7F). Das Abholen kopiert auch das Gamepad-Byte ins
  Ereignis.
- **Maus-Code** 0x140269530 legt nur ab, wenn `[X+0x71] != 0` (X aus 0x140471de0). Der Rückruf des linken Sticks
  0x14025d6d0 schreibt dort `Phase == 3`; aus dem Code folgt: nach Lauftasten überschreibt der Maus-Code einen
  Kreuz-Befehl, bis der Stick einmal bewegt wurde (passt zu „Ansprechen per Kreuz gelang im Test ohne Stick-Druck
  nicht“; nicht eigens nachgemessen).
- **Bleibt ein Loslassen aus**, steht „losgelassen“ auf 0 und der Bewegungs-Code tut nichts mehr.
- Aus dem Code, nicht im Spiel geprüft: Zustand `+0x165/+0x166/+0x167` (gesetzt von den Halte-Rückrufen für R2, L2,
  Steuerkreuz) lenken Kreuz auf die Wahl eines Platzes um; `+0x166/+0x167` haben keine Geräteprüfung.

**Die Mod (`src/crosskey.cpp`, `[World] CrossKey=1`)**

- Findet die Kreuz-Funktion über die Anmeldetabelle von `Pad` (`Pad::callbackFor(0xb7)`, mit Byte-Prüfung; sonst
  per Muster), daraus die Adresse von `g_input`; `padAttackFrame` und `updatePrompt` per Muster (je genau ein
  Treffer), `updateInputSystem` per Exportname; die Ablagestelle des Maus-Codes in `Order` („mov edx, 14Eh … call
  [rax]“, auf das binnen 0x40 Bytes „mov edx, 14Fh“ folgt). Fehlt etwas davon, bleibt J der frühere Weg.
- Nach `updateInputSystem`: J runter (einmal je Tastendruck, nur im Modus 1) → Kreuz-Funktion mit künstlichem
  Kontext (Aktion bei `+0x4C`, Phase `+0x50`, Gerät 0), Phase 0 und 1; J hoch → Phase 3, immer; verlässt das Spiel
  den Modus 1, löscht die Mod nur ihren Merker. Während jedes Aufrufs steht Zustand `+0x198` auf 1
  (`World::beginPadDevice`), danach wieder auf dem echten Wert; `World::inputDevice()` meldet stets den echten.
- Solange der Druck aktiv ist (und im Bild des Loslassens): `padAttackFrame` läuft im Umschlag, und `Order`
  verwirft die Ablage des Maus-Codes (am Gamepad legt er nichts ab).
- `updatePrompt` läuft im Tastaturbetrieb im Umschlag (`CrossHint=1`): der Hinweis ist der des Gamepads. `Prompt`
  benennt ihn nach dem ersten Kandidaten (auch im echten Gamepad-Betrieb, statt zu raten) und sagt ihn neu an, wenn
  bei gleichem Wort das Ziel wechselt; Wartezeiten jetzt in Millisekunden (200 sichtbar, 500 verschwunden).
- Wächter: steht „losgelassen“ ohne aktiven Druck länger als 0,5 s auf 0, schickt die Mod Phase 3 nach, danach
  setzt sie den Merker selbst (im Test nie ausgelöst).

**Im Spiel geprüft (1.12.2026, hero03 beim „Hof der glücklichen Kühe“ und hero01 im Kloster des Lichts)**

- Startlog: „CrossKey: Cross +248600 (as registered), attack frame +2607f0, hint +254be0 … hooked“, Maus-Ablage
  +269e26.
- Hinweis im Tastaturbetrieb gleich nach dem Laden („Reden: Soldat Rinarn“), benannt aus dem Kandidaten.
- J und Kreuz am Test-Pad am selben Ziel: gleicher Befehl beim Abholen (Händler Ryean: Ziel 170, `00 01 00 00`,
  gamepad 1); ohne Ziel bei beiden `01 00 00 20` in jedem Bild.
- Reden: Wache der Inquisition → Quest-Fenster 30 ms nach J. Händler (Kreatur 655, Hinweis „Händler“) →
  Händlerfenster. Tür → auf, Held tritt ein. Korb → geöffnet (`closed 14` → 0). Seelenstein: Befehl `00 01 02 02`
  (keine sichtbare Wirkung, der Stein war schon aktiv).
- Angriff: gehaltenes J an zwei Wachen: Ziel 602 `01 00 00 01` je Bild, nach „besiegt (1/2)“ von selbst Ziel 605,
  danach `01 00 00 20`.
- **„Händler Ryean“ (Aufgaben-Figur 331) öffnet weder mit J noch mit Kreuz noch mit dem alten Befehl ein Fenster:**
  sein Hinweis ist „Reden“ (Art 2), er ist kein Laden. Der Laden dort ist „Händler“ (Kreatur 655).
- Begleiter und Bürger: Befehl kommt an, kein Fenster (auch das ist bei Kreuz so).
- Gegenstand zu Füßen des Helden: J schlägt ins Leere, wie Kreuz (Q bzw. R1 heben auf).
- J gehalten, während das Gespräch aufgeht: „the game left the world's input mode (now 2)“, danach alles normal.
  J + W: Held läuft erst nach dem Loslassen von J. Alt+Tab bei gehaltenem J: Loslassen kommt an, W läuft danach.
  Test-Pad während J: J wird losgelassen, Kreuz wirkt; das erste J nach dem Pad wird angenommen.
- Fenster: J im Inventar bleibt der Linksklick. Umschalt+J: alter Befehl (Gegner 6 und 11 m, Händler 25 m durch
  Häuser, Korb 14 m). `CrossKey=0`: J wie früher. `CrossHint=0`: kein Hinweis ohne Mauszeiger, J bleibt Kreuz.

**Nicht geprüft:** der echte DualSense nach der Änderung an `Prompt`; Reiten, Kampf zu Pferd; Truhen mit Fallen;
die Platzwahl über `+0x166/+0x167`; Mehrspieler; lange Sitzungen.

## Karte: Questnamen aus den Sätzen des Spiels; Stufe, Erfahrung, Gold (1.12.2026 abends)

Adressen als VA bei Basis 0x140000000, exe vom 26.11.2026. Im Spiel geprüft am Stand des Spielers (hero03, Stufe 11).

**Karte**

- `worldMapUiManager` (vtable 0x141270958, drei vtables wegen Mehrfachvererbung; die mit Versatz 0). Seine fünfte
  virtuelle Funktion (0x14036c1b0, `f(this, float dt)`) läuft in jedem Bild bei offener Karte: die Mod hängt sich
  dort ein und kennt so den Verwalter (`WorldMap::install`).
- `+0xE8`: Vektor von Sätzen zu 0x98 Bytes für die anklickbaren Symbole; `onclick="QuestIconClick(N)"` bzw.
  `TeleporterClick(N)` nennt den Satz N. Satz: `+0` Position (zwei float, Anteil der Karte), `+0x10` Symboltyp,
  `+0x30` Name (std::wstring, Länge `+0x40`, Kapazität `+0x48`), `+0x50` hat Quest, `+0x54` Quest-Nummer, `+0x58`
  Zustand (2 offen, 0 gewonnen), `+0x5C` Schritt-Nummer. Gemessen: 23 Sätze, darunter „Aktiver Seelenstein“,
  „Schlehenfurt“, „Thylysium“ (Teleporter) und 18 Quests.
- Frage- und Ausrufezeichen haben keinen Satz und im Spiel keinen Namen. Das Etikett `#worldmap-controller-label`
  füllt das Spiel nur aus den Mauskoordinaten (nächste benannte Region im Umkreis von 20 Kartenpunkten,
  0x14036cbd0 → 0x14036b710) und lässt beim Verstecken den alten Text stehen; an den Symbolen hängt kein
  `mouseover`. Daher kamen die Namen bisher uneinheitlich.
- **Questtitel:** Textschlüssel = Hash113 (ab 0) von `QUEST_<nr>_TITLE` (Schlüsselbauer 0x14070ebf0), für manche
  Quests mit Klassen-Zusatz `_SE/_DR/_SW/_IN/_HE/_TG/_DM` nach dem Gegenstandstyp des Helden (`+0xB0`: 1 Seraphim,
  2 Dryade, 3 Schattenkrieger, 4 Inquisitor, 5 Hochelfe, 6 Tempelwächter, 7 Drachenmagier): `QUEST_1287_TITLE_SW` =
  „Zurück!“. Einen Titel hat nur der Logbuch-Eintrag: Schritte verweisen mit `continues_bookentry` bzw.
  `continues_quest_id` darauf (1947 → 1926 „Gefallene Helden“; die rund dreißig „Studio2-Buero“-Gespräche → 2255
  „Büro Megaquest“). `GameData::questTitle` geht diese Kette und die Nachfolger durch. Ohne Titel im Spiel: 2862 /
  2868 („Blind Guardian Groupies“).
- Die Mod (`worldmap.cpp`: `nameOf`, `wordsOf`): Name aus dem Satz; für ein Ausrufezeichen die laufende Quest, die
  die Figur an der Stelle nennt (zu melden zuerst), sonst der Satz eines Questziels am selben Ort. Ansage:
  „Fragezeichen, Nebenquest“ ohne Namen; „Ausrufezeichen, <Quest>“; „Questziel, <Quest>“. Kein Mauszeiger mehr für
  Quest-Symbole. Geprüft: Tastatur (20 Quest-Markierungen) und Test-Pad (R2, R3+Kreuz).

**Held**

- Die Nachrichtenfunktion der Kreatur (erste virtuelle Funktion) liefert: **0x30 Stufe, 0x66 Erfahrung** (HUD-Code
  0x1404cc85d ff.), **0x6B Gold** (Lua `getGold` 0x140652140). Erfahrung, bei der eine Stufe endet:
  `0x14055f1f0(0x14052d0c0(), Stufe)`; beide Aufrufe stehen im HUD-Code gleich hinter der Stufen-Abfrage (Muster
  in `World::experienceForLevel`). Der Erfahrungsbalken des HUD ist (Erfahrung − Schwelle(Stufe−1)) / (Schwelle(Stufe)
  − Schwelle(Stufe−1)).
- Geprüft: „Stufe 11, Erfahrung 66976, noch 21124 bis Stufe 12, Gold 29709“ gegen HUD („11“), Logbuch-Statistik
  („66.976 XP“, „21.124 XP“ bis zur nächsten Stufe) und Inventar („29.709“).
- Im Charakterfenster: Tastatur G (`Attributes::sayHero`), Gamepad R3+Viereck. G löst dort die Göttliche Gabe nicht
  aus (vorher und nachher „bereit“); das Spiel ordnet die Welt-Aktionen bei offenem Fenster nicht zu.

## Höhlen als Ganzes: der Erkundungsguide (2.12.2026)

Auftrag des Spielers: ein ein- und ausschaltbarer Guide, der ohne gesetztes Ziel einmal durch die ganze Höhle führt,
am Schluss zum Boss, sonst zum Ausgang (bei mehreren zum anderen als dem Eingang). Code: `src/explore.cpp` (Ablauf),
`src/explore_tour.h` (die Rechnung, auch für `tools/navtest`), `NavGraph::requestCave` (Höhlenmodell), `Guide::lead`
(stille Ziele der Erkundung).

**Befunde aus den Spieldaten**

- Die Höhlen einer Ebene sind Teile des Wegenetzes ohne Kante zueinander (D1: 42 212 Knoten in 1 087 Teilen, D2:
  11 756 in 190; ab 16 Knoten sind es 353 Teile). „Höhle des Helden“ = Netzteil seines nächsten Knotens, dazu die
  Teile, in die ihre Durchgänge führen (tiefere Ebenen), und deren Durchgänge. Kleine Inseln von 2 bis 15 Knoten
  auf Felsen und Mauern sind eigene Teile; der Einstieg nimmt den ersten Knoten in Sicht, dessen Teil mindestens
  16 Knoten hat.
- Knoten liegen etwa 5 m auseinander; die mittlere Höhle hat 87 Knoten. Große Gewölbe sind viel größer: Thylysiums
  Kanalisation (Eingang bei (84965, 80503), Sektor 26/25) hat mit ihren drei Teilen auf zwei Ebenen 1 154 Knoten,
  11 Durchgänge, davon 7 an die Oberfläche; ein Rundgang ist rund 4 km lang.
- Durchgänge (`triggervolumes.txt`): Quader mit `ext="x,y,z"` als halben Seiten (ein Höhlenmund etwa 2 × 2 × 3 m)
  und `rad` als Kugel darum. `GameData::Passage::radius` ist die halbe Diagonale am Boden (√(x² + y²), meist um 57).
  Eingang und Ausgang liegen dicht beieinander: Der Held erscheint oft nur 2 bis 3 m neben dem Auslöser des Ausgangs.
- Boss: `monstertype = 2` in `creatures.txt` (61 Kreaturen; 1 = Elite, 361). `spawn.txt` enthält keinen einzigen
  Boss; platziert werden sie als Task-Kreaturen in `quest.txt` (`creature = <id>`), 39 davon unter der Erde
  (`GameData::bossPlaces`). Ob einer dort steht, hängt von den Quests ab. `Enemy_boss_*` als `behaviour` haben nur 17.
- Tastatur: Auch die Tasten laufen durch die TheForge-Aktionen, die `pad.cpp` abfängt (Gerät 3 im
  `InputActionContext`, das Gamepad ist 1). G ist Aktion 0x3e (Göttliche Gabe) und kommt bei gehaltenem Umschalt
  genauso (dazu 0x6 und 0xf4 für Umschalt selbst). `dispatch` hält deshalb zurück, was bei gehaltenem Umschalt + G
  beginnt (`kShiftKeys`), bis es endet. Im Spiel gemessen: Umschalt+G „kept from the game“, G allein kommt an.
  Alle Buchstaben sind vom Spiel oder der Mod belegt außer E; E wäre der Ersatz gewesen.

**Wie der Rundgang rechnet**

- Gesehen ist ein Knoten, wenn der Held auf 240 Einheiten (6 m) herankommt, höchstens 120 höher oder tiefer, und
  keine Wand dazwischen liegt (`Walls::blocked`), oder auf 80 (2 m). Geprüft wird alle 200 ms, auch wenn der Guide
  aus oder pausiert ist. Der Stand liegt je Knoten (Ebene, Knoten-ID) im Speicher bis zum Spielende.
- Nächster Halt: der unbesehene Knoten mit der kleinsten Wegstrecke im Netz, wobei 0,3 × seine Strecke zum Ende
  des Rundgangs (Boss, sonst Ausgang) abgezogen wird; entlegene Taschen kommen so zuerst. Der Halt wechselt nur,
  wenn er gesehen ist oder ein anderer weniger als halb so weit liegt (alle 2 s geprüft).
- Die Wegsuche sucht nicht weiter als Luftlinie × 4 + 300 m. Liegt der Halt weiter als 60 m Wegstrecke, führt der Ton
  deshalb zu einem Knoten auf dem Weg dorthin (`ExploreTour::toward`), abschnittsweise.
- Durchgänge nehmen den Helden weg, sobald er in ihren Quader tritt. Im ersten Spieltest führte der Rundgang nach
  fünf Sekunden zu einem Knoten 60 Einheiten neben einem Ausgang, und der Held stand draußen. Deshalb:
  - Knoten am Durchgang (halbe Diagonale + 80, auf der Höhe des Quaders) sind nie Halt und gelten als gesehen
    (`ExploreTour::doors`); Prozentangaben zählen sie nicht mit.
  - Kanten, die durch den Quader führen (näher als 0,85 × halbe Diagonale an seiner Mitte, auf seiner Höhe), zählen
    für die Wegstrecken nicht (`shutEdges`). Was sie vom Rest abschneiden, ist bis 12 Knoten ein Stummel hinter dem
    Ausgang (kein Halt, `markStubs`); ein größeres Stück wird als Letztes in diesem Höhlenteil versucht („behind a
    passage's volume“ im Log), denn die Größe der Quader ist nur geschätzt. Nimmt der Durchgang den Helden dabei
    wirklich weg, gilt das Stück als nicht erreichbar (`tookAway`).
  - Die Wegsuche bekommt die Quader der Ebene als Sperrkreise mit (`NavGraph::Avoid`: im Feinraster ein Achteck,
    im Netz gesperrte Kanten). Ohne das streifte der gerechnete Weg in etwa jeder dritten Höhle einen Quader.
    Ausgenommen sind der Quader, in dem der Held steht, der um das Ziel, und beim Führen zu einem Durchgang dieser
    selbst.
  - Zu einem Durchgang, in den geführt werden soll, zählen die gesperrten Kanten nicht (im dritten Test galt der
    Durchgang zur nächsten Ebene dadurch als unerreichbar, und die Mod gab 994 Halte verloren).
- Wo der Held steht: der nächste Knoten in freier Linie bis 10 m, Knoten am Durchgang nur, wenn kein anderer in
  Sicht ist; sonst der nächste überhaupt. (Ohne die 10 m galt an einer Stelle ein Knoten in 20 m Entfernung als
  Standort, und der Rundgang pendelte im Rechentest zwischen zwei Halten.)
- Ist der Halt selbst ein Wegpunkt und endet das Feinraster vor ihm, gilt der Weg durch das Netz
  (`searchBoth` in `navgraph.cpp`); sonst blieben Wegpunkte in engen Nischen liegen.
- Reihenfolge, wenn in einem Teil kein Halt mehr erreichbar ist: das Stück hinter einem Quader, dann andere Teile
  (der Durchgang dorthin), dann der Platz des Bosses, dann das Ende. Ausgänge, die an der Oberfläche keine 30 m
  auseinander herauskommen, sind ein Ausgang (die Kanalisation hat zwei Quader an einer Treppe).
- Übersprungen wird ein Halt (und was 5 m um ihn unbesehen ist), wenn die Wegsuche keinen Weg findet, wenn der Weg
  vor ihm endet und der Held am Wegende steht (bis 150 Einheiten daneben gilt er stattdessen als gesehen: eine
  Nische, in die das Feinraster nicht hineinkommt), oder wenn der Held viel weiter gelaufen ist, als der Halt entfernt
  war (4 × Strecke + 60 m). Beim nächsten Betreten von der Oberfläche wird Übersprungenes neu versucht.
- Boss: Alle Sekunde wird `World::creatures(true)` nach feindlichen Kreaturen mit `monstertype` 2 an einem Knoten der
  Höhle durchsucht. Um ihn (und um die Plätze aus `quest.txt`) bleiben 15 m Wegstrecke bis zuletzt übrig. Steht an
  einem Tabellenplatz kein Boss, wird der Platz am Ende ein Halt wie jeder andere. Die Kreaturenliste reichte in der
  Kanalisation 150 bis 185 m weit (91 bis 165 Kreaturen auf der Ebene).
- Ende: Boss lebt → zu ihm; sonst Ausgang: bei zwei oder mehr nicht der neben dem Eintrittsort (bis 30 m daneben),
  von den übrigen der nächste; ohne Ausgang in den Tabellen der Eintrittsort; ist auch der unbekannt (Spielstand in
  der Höhle geladen), nur die Ansage.

**Führung (`guide.cpp`)**

- `Guide::lead` setzt ein Ziel der Erkundung: keine Ansage, kein „Angekommen“ (außer es ist verlangt: Boss,
  Eintrittsort), der Weg zum vorigen Halt bleibt, bis der neue da ist. `Guide::active()` heißt weiterhin „der
  Spieler hat ein Ziel“; `setPlace`/`setCreature` ersetzen ein Erkundungsziel, `clear()` rührt es nicht an.
- Der Ton der Halte kommt gleichmäßig alle 600 ms (sie liegen 5 m auseinander, der normale Ton wäre dort immer am
  schnellsten). Die Tonhöhe bleibt wie beim Zielton: Eine eigene Höhe hätte sich mit „tiefer = hinten“ überschnitten.

**Prüfung**

- Ohne Spiel: `navtest explore x y z ebene` läuft den Rundgang Halt für Halt mit der Wegsuche der Mod ab und
  meldet jeden Schritt in einen Quader; `navtest caves tour 4000` alle Höhlen. Piratenhöhle (64886, 77229):
  81 Knoten, alle gesehen, 251 m. Kanalisation: 1 147 von 1 154 gesehen, 3 867 m, kein Schritt in einen Quader.
  Alle 200 Höhlen, in die ein Durchgang führt (29 mit mehreren Teilen, 52 mit zwei oder mehr Ausgängen, die größte
  3 479 Knoten in 10 Teilen): 32 174 von 32 437 Knoten gesehen, kein Knoten übrig, kein Schritt in einen Quader auf
  dem Weg zu einem gewöhnlichen Halt, 124 km Weg, im Mittel 0,59 × Kantenlänge. In fünf Höhlen liegt ein Stück hinter
  einem Quader ((40500, 68480), (67562, 100146), (125288, 115284), (150096, 95043) und eine, in der es gut ausgeht);
  der Rechentest nimmt dort an, dass der Quader den Helden wegnimmt, im Spiel ist das nicht gemessen. Drei Durchgänge
  enden an einer Stelle ohne Wegpunkt in der Nähe ((123062, 151996), (44850, 197550), (58450, 87575)): dort führt
  die Erkundung nicht.
- Im Spiel: Test-Pad mit zwei neuen Zeilen: `g <x> <y> <z> <ebene>` setzt ein Ziel der Führung, `a <sekunden>` lässt
  den linken Stick dem Leitton nachlaufen (`Guide::aim`). Damit läuft der Held ohne Person an den Tasten durch eine
  Höhle; an Türen und Fässern bleibt er stehen (Kreuz bzw. ein Schritt zur Seite, von außen per Skript).
- Nebenbefunde: Die Ebenen-Ansage in `nearby.cpp` nahm -1 als „unbekannt“; nach Ebene -1 wurde „Oberfläche“ nie
  gesagt und die Ebene als „minus 1“ gesprochen (behoben). Das Spiel speichert bei jedem Ebenenwechsel. Der Eingang
  bei (85218, 81086) liegt hinter etwas, an dem der Held 50 Einheiten davor stehen bleibt (nicht untersucht).

## Namen der Kampfkünste

- Die HUD-Plätze und das Kampfkunst-Fenster nennen eine Kunst nur über ihr Bild (`sprite="sk_hc_befreiungsschlag"`,
  deutsche Wörter). Den Namen, den das Spiel selbst zeigt, liefert der Text mit dem Schlüssel
  `UI_TT_<BILD>_NAME` (Hash h*113+Byte über die Großbuchstaben; sacred2.exe setzt ihn aus `UI_TT_` und `_NAME`
  zusammen, `UI_TT_MOUNT_SPRUNG_NAME` steht dort ausgeschrieben). Geprüft am 5.12.2026 an allen 183 Bildern von
  `Remaster/ui/Ingame/spells.rcss` in de/en/fr/es/it: Er nennt jede Kunst aller sieben Klassen, die Formen des
  Drachenmagiers (`dm_form_*`), die Buffs mit eigenem Schlüssel (`UI_TT_TW_CC_KAMPFAURA_BUFF_NAME` „Battle Aura“,
  die Kunst selbst „Combat Alert“) und die Reittier-Künste: `mount_sturmangriff` Überreiten / Charge,
  `mount_aufbaeumen` Aufbäumen / Rear Up, `mount_sprung` Sprung / Leap.
- Im Spiel geprüft (Kampfkunst-Fenster, Sprache en): alle 15 Künste des Schattenkriegers und alle 15 eines neu
  angelegten Drachenmagiers. Die übrigen Quellen weichen ab und kommen nur danach: die Rune der Kunst (Blueprint
  `rune_<bild>`, Text Präfix 549065396 + Blueprint-ID) ist beim Drachenmagier der Name des Gegenstands („Magic Wall“,
  „Flurry“, „Whirlwind“, „Dragon Berserk Form“; das Fenster sagt „Magic Barrier“, „Gust of Wind“, „Tornado“,
  „Dragon Berserk“), und `<BILD>_NAME` ist teils veraltet (`sk_hc_rammstoss` „Ram Burst“, Fenster „Ruinous
  Onslaught“; `sk_hc_willensstaerke` „Willpower“, Fenster „Grim Resilience“). Das Bildwort ist nicht immer der Name:
  `sk_ap_unterstuetzung` ist „Knochenturm“ / „Skeletal Fortification“.
- Göttergaben (`#god-spell`, Bild `gott_<bereich>_<wirkung>`): Schlüssel je Gott `UI_TT_<GOTT>_NAME`, ein Titel in
  RML-Auszeichnung (`<AlignH …/><span …>Kuans Atem</span>`). licht → LUMEN Blenden / Dazzle, chaos → KER Sakkara
  Dämon, krieg → KUAN Kuans Atem / Kuan's Breath, natur → KYBELE Zuversicht / Infusion, philosophie → FORENS
  Inspiration, wissen → TESTA Drohnen / Will-o-Wisp. Oberbegriff: Text 21166262 „Göttliche Gabe“ / „Divine Gift“.
  Im Spiel geprüft: Kuan's Breath (Schattenkrieger), Dazzle (Drachenmagier).
- Ohne Namen sind nur Bilder, die keine Kunst sind: Aspekte `ea_*`, `spell_normal`, `buff_normal`, gestrichene
  Künste (`tw_en_gravitation`, `tw_te_dauerfeuer`, `tw_cc_pfaehlung`, `dr_vo_gegneressenz`), alte Bildnamen
  (`sk_kampfruf`, `sk_kampfrausch`, `sk_hc_unterstuetzung`). Zwei Bilder sind anders geschrieben als ihr Schlüssel:
  `dr_hu_projektilfocus` (fokus), `dm_form_drng_feuerball` (drgn). `dm_mount_reiseform` steht in spells.txt, hat
  aber weder Bild noch Text. Als letzte Rückfallebene gilt der im Fenster gesehene Name
  (Sacred2A11y-skills.txt, `<sprache>|ca|<bild>`), dann das Bildwort.

## Menü Barrierefreiheit: eigene Kategorie in den Optionen (6.12.2026)

Gemessen im Hauptmenü und im Pausemenü (Tastatur, Test-Pad), `src/modmenu.cpp`.

- Die Kategorie-Knöpfe stehen in `#settings-buttons` von `mainMenu_main` bzw. `ingame_Options` (beide Dokumente
  haben dieselben Ids `graphics-button`, `gameplay-button`, `sound-button`, `controls-button`, `exit-settings-button`;
  im Hauptmenü steht vor „Zurück“ ein `div.vertical-spacer`). Die Einstellungen stehen in `shared_gameSettings`
  (`mainMenu_options.rml`), `panel#options-panel` mit vier `div.options-sub-panel`.
- **Das Spiel schaltet die Panels über das eigene `display`** (inline): das gezeigte hat `display: flex`, die
  anderen `display: none`; `visibility` benutzt es nicht. Die Mod lässt `display` der Spielpanels deshalb unberührt
  und setzt, solange ihr Panel gezeigt wird, auf alle vier `visibility: hidden` (danach `RemoveProperty`). Ihr Panel
  `#options-panel-a11y` liegt `position: absolute` über der Fläche (`#options-panel` bekommt `position: relative`).
- `shared_gameSettings` wird bei jedem Öffnen der Optionen neu geladen, `mainMenu_main` beim Zurückkehren ins
  Hauptmenü ebenfalls: Knopf und Panel werden jedes Bild geprüft und bei Bedarf neu eingefügt (Klick-Listener mit).
- Klicks: ein eigener `Rml::EventListener` (Klasse in der Mod, `AddEventListener("click")`) auf dem eigenen Knopf,
  den vier Kategorie-Knöpfen und „Zurück“ (dort: eigenes Panel weg) sowie auf den Zeilen und ihren Pfeilen. Die
  Pfeile klickt `Menu` wie bei den Zeilen des Spiels (`Element::Click`), der Listener ändert Wert, ini und Text.
- Zeilen im Markup des Spiels (`li.option-container` mit `label.option-caption`, `button.button-previous`,
  `label.value-label`, `button.button-next`; Gruppen als `li.sub-category-caption` mit `div.ornament-left`,
  `label.option-sub-element`, `div.ornament-right` – ohne das Label zeigt das Spiel die Überschrift nicht an).
- Gamepad (6.12.2026 mit Test-Pad gemessen, Haupt- und Pausemenü): Wechselt man ins Gamepad, schließt das Spiel die
  offenen Einstellungen. Im Gamepad-Betrieb liegt der Fokus nach dem Öffnen auf der ersten Zeile des gezeigten Panels
  und bleibt dort: Steuerkreuz bewegt **unsichtbar eine eigene Auswahl des Spiels über die Kategorie-Knöpfe**
  (`#settings-buttons`, im Pausemenü `display: none`), Kreuz öffnet dann diese Kategorie, und danach geht der erste
  Kreis nur dorthin zurück (erst der zweite klickt `#exit-settings-button`). Keine Taste kommt dabei als
  `ProcessKeyDown` bei RmlUi an. L2/R2, Dreieck, Viereck, Start, Select tun nichts (auch nicht „Änderungen
  übernehmen“, trotz `#apply-button-prompt.nav-button`); L1/R1 wechseln im Pausemenü die Reiter oben.
  Mod: `Pad::keepForMenu` hält Steuerkreuz, Kreuz, Kreis, L1/R1, L2/R2 vom Spiel fern, solange `shared_gameSettings`
  im Gamepad-Betrieb vorne ist (ein Druck bleibt, wo er begann); `Menu::handlePad` geht mit dem Steuerkreuz durch die
  Liste (`Pad::repeatedAlone` wiederholt wie Pfeiltasten), Kreuz = Enter (`activate`; auf Tastenbelegungen nur ein
  Hinweis, sonst wartete das Spiel auf eine Tastaturtaste), L1/R1 = `ModMenu::switchCategory` (Klick auf den
  versteckten Kategorie-Knopf, „Steuerung“ nur ohne eigenes `display: none`), Kreis = `ModMenu::exitSettings` (Klick
  auf „Zurück“, wie das Kreis des Spiels). Ein Klick auf den ausgeblendeten Knopf wirkt (`OnClick_*`); verworfene
  Änderungen ohne „Übernehmen“ wie bei der Tastatur.
- Lautstärken: `Cues` hat je Klang Lautstärke (0–2) und Schalter, dazu Gesamtlautstärke und „alle an“;
  `Cues::effective` liefert den Wert auch für den Leitton und den Ankunfts-Akkord (`Audio`, `guide.cpp`), mit
  `Audio::kPingLevel` 0,875 und `kArriveLevel` 1, damit sie bei 80 % so laut sind wie vorher (0,7 / 0,8). Wände:
  `walls.cpp` liefert nur noch die Nähe, die Lautstärke (Startwert `WallVolume`) rechnet `Cues` quadratisch wie bisher.
- Nicht im Menü, weil sie nie klingen: `Companion`, `Junction` (Nav1.wav), `Portal` (Datei fehlt), Nav3.wav (der
  Leitton ist der Ton aus `Audio`). `Lootable_Object.wav` lädt die Mod nicht.
