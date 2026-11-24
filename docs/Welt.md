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
wechseln; R2 Kampfkunst wechseln; Steuerkreuz links Trank, hoch Gottesgabe, rechts Buff; Create (SELECT) Inventar;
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

## Noch offen

- Türen, Truhen, Teleporter, Schreine: nicht im Objektmanager (der hat nur Figuren und Gegenstände); vermutlich
  `cWorldObjectMgrClient`.
- Gegenstände am Boden: im Objektmanager (`cEntityWeapon`, `cEntityArmor` …; Sektor 0/0 = im Inventar), Namen noch
  offen (`locale\...\Itemnames*.csv`, Präfix-Hash suchen).
- Sichtbarkeit: zurzeit ein Kreis von 30 m und ±10 m Höhe. Besser: Projektion mit der Kameramatrix, Innenräume
  (die Nonnen im Kloster stehen hinter einer geschlossenen Tür und werden von außen nicht genannt, weil sie zu weit
  weg sind, nicht weil die Mod das erkennt).
- Das Spiel nimmt den Mauszeiger für die Welt nicht aus `SetCursorPos`; Namen per Darüberfahren abzugreifen ging nicht.
