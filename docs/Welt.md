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

## Kamera

- Tasten des Spiels: A/D drehen die Kamera, W/S laufen vor/zurück in Blickrichtung, U/O seitwärts. F7 = Speichern
  (bei Tests nicht drücken), F8 = Heimteleport, Bild hoch/runter = Zoom.
- `cCameraController` (gefunden über seine RTTI-vtable und einen Zeiger in `.data`, zurzeit `exe+160ae28`):
  `+8` = cos(Winkel), `+0xC` = sin(Winkel). Blickrichtung am Boden = (−sin, cos), rechts = (cos, sin).
  Geprüft: W läuft entlang (−sin, cos), O entlang (cos, sin).
- `cCameraIngame2 + 0x7C` ist der Winkel selbst (Bogenmaß).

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

- `locale\<sprache>\global.res`: Kopf `L10C`, Version, Anzahl (160 336), dann eine nach Schlüssel sortierte Tabelle
  `{uint32 Schlüssel, uint32 Bit-Versatz, uint32 Länge}`, danach Huffman-kodierter Text. Die Mod dekodiert nicht
  selbst: `Rml::GetSystemInterface()->TranslateString("<Schlüssel>")` liefert den Text in der Spielsprache.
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
