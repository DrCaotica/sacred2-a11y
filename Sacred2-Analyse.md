# Sacred 2: Gold oder Remaster? Analyse für einen Barrierefreiheits-Mod

Stand: 14.11.2026. Grundlage ist eine Recherche im Netz. Sacred 2 war zu dem Zeitpunkt auf diesem PC nicht
installiert, die Spieldateien sind also noch nicht selbst geprüft. Was nur aus einer Quelle stammt oder erschlossen ist,
steht ausdrücklich als **unbestätigt** oder **erschlossen** da. Die Quellen stehen am Ende.

## Kurzfassung

- **Kaufen:** Sacred 2 Gold wird nicht mehr einzeln verkauft. Wer das **Remaster** kauft (Steam oder GOG, rund 20 €),
  bekommt **Sacred 2 Gold als Bonus** dazu. Beide Versionen stehen also mit einem Kauf zur Verfügung. Empfehlung: die
  **GOG-Version** (ohne Kopierschutz).
- **„Das Remaster eignet sich besser zum Modding“ stimmt nur zum Teil.**
  - Für **Daten, Skripte und Oberfläche** stimmt es: Die Oberfläche besteht aus offenen Textdateien (`.rml`, `.rcss`),
    die Lua-Skripte liegen offen, viele Daten sind unverschlüsselt, die Entwickler versprechen eine Dokumentation und
    ein ModdingKit und bieten einen eigenen Debug-Zweig mit einem Inspektor für die Oberfläche an.
  - Für **Eingriffe in den Programmcode** (das, was ein Barrierefreiheits-Mod vor allem braucht) ist dagegen
    **Gold heute deutlich besser erschlossen**: Die Spiel-DLLs exportieren ihre C++-Funktionen mit Namen, das Spiel
    lädt Plugins von selbst, und es gibt ein öffentliches Mod-Werkzeug (Sacred-2-Gold-ModKit), das Helden, Gegner,
    Inventar und Befehle schon gefunden hat. Für das Remaster ist kein einziger Code-Mod bekannt; ob seine DLLs noch
    Namen exportieren, ist offen.
- **Empfehlung für die Barrierefreiheit: das Remaster**, unter einer Bedingung, die man am ersten Tag prüft (Schritt 0
  im Leitfaden). Begründung: Bei Sacred 1 hat das **Vorlesen der Oberfläche** (Menüs, Tooltips, Inventar, Händler,
  Charakterwerte, Kampfkünste) den größten Teil der Arbeit gekostet, weil der Text nur als gezeichnete Schrift
  abzugreifen war. Die Oberfläche des Remasters ist dagegen ein **Dokumentbaum aus Elementen mit Text** (das Format
  von RmlUi, ähnlich wie eine Webseite). Daraus lässt sich vorlesen, was fokussiert ist, ohne Schrift abzufangen. Dazu
  kommt die vom Spiel selbst gebaute Controller-Navigation der Menüs: einen Fokus gibt es also schon.
- **Gold bleibt die Rückfallebene** (derselbe Kauf), falls die Prüfung beim Remaster schlecht ausfällt: Code-Zugriff
  ist dort leicht, die Oberfläche vermutlich schwer (unbestätigt: Scaleform/Flash).

## Vergleich im Einzelnen

### Allgemeines

- **Gold:** 2008/2009 (Fallen Angel, mit Ice & Blood), Entwickler Ascaron. Wird nur noch als Bonus zum Remaster
  ausgeliefert. Kein offizieller Support mehr, aber ein großer Community Patch (CM Patch) und eine aktive
  Modding-Gemeinschaft (DarkMatters, SacredWiki).
- **Remaster:** erschienen am 11.11.2025, von SparklingBit (mit Funatics, Nukklear) für THQ Nordic; PC (Steam, GOG
  ohne Kopierschutz), PS5, Xbox, Switch. Patches bis mindestens Patch 6 (Juli 2026). Im Oktober 2026 haben die
  Entwickler die Weiterentwicklung zurückgefahren (Schwerpunkt Quest-Fehler); die genaue Jahreszahl der
  Oktober-Beiträge ist aus der Reihenfolge der Steam-News erschlossen. Deutsche Vollvertonung bei beiden.

### Technik

- **Prozessorarchitektur**
  - Gold: 32 Bit (die Funktionsnamen im ModKit haben die 32-Bit-Form; erschlossen, nicht ausdrücklich angegeben).
  - Remaster: auf **64 Bit** portiert (PC Games, PCGH; Steam verlangt ein 64-Bit-System).
- **Grafik**
  - Gold: Direct3D 9 (`cDX9Advance` im ModKit).
  - Remaster: neuer Renderer mit **The Forge**, Direct3D 12 (PCGamingWiki, Entwickleraussage laut PCGH). Steam nennt
    „DirectX 11“ als Voraussetzung; das ist vermutlich die Mindest-Funktionsstufe der Grafikkarte.
- **Programmaufbau**
  - Gold: die Logik steckt in DLLs (`s2core.dll`, `s2logic.dll`, `s2render.dll`, `orcSystem.dll`), die ihre
    C++-Funktionen **mit Namen exportieren** (`GetProcAddress` genügt). Die Steam-exe ist mit SteamStub geschützt, die
    DLLs nicht.
  - Remaster: laut Entwicklern war der Quellcode unvollständig, große Teile wurden **neu geschrieben**, mehrere
    Subsysteme beim 64-Bit-Umbau verändert. **Offen:** ob es die DLL-Aufteilung und die Exporte noch gibt.
- **Einstieg für einen Mod**
  - Gold: eingebauter **Plugin-Lader**: Eintrag `Plugin=...` in `system/plugins.cfg`, das Spiel ruft
    `dllStartPlugin` auf. Kein Austausch einer System-DLL nötig.
  - Remaster: **offen.** Falls es keinen Plugin-Lader mehr gibt, braucht man eine Stellvertreter-DLL (zum Beispiel
    `version.dll`, `winmm.dll` oder `dxgi.dll`) oder einen ASI-Lader, wie bei vielen 64-Bit-Spielen üblich.
- **Oberfläche**
  - Gold: laut einem Forenbeitrag von 2011 **Scaleform** (Flash-Oberfläche) – **unbestätigt**. Bilder der Oberfläche
    als TGA (SacredWiki). Text aus Flash-Oberflächen vorzulesen ist aufwendig.
  - Remaster: **`.rml`- und `.rcss`-Dateien** (Aufbau und Gestaltung, offen editierbar), Bilder als `.dds`; die Logik
    liegt im C++-Code, manche Elemente werden im Code erzeugt. Patch 5 brachte „rml modifiers“ für die
    Controller-Navigation. Der **UI-Debug-Zweig** (Steam, seit 26.01.2026) zeigt Fehler in `.rml`-Dateien und die im
    C++ erzeugten Elemente **mit Namen und Vererbung**. `.rml`/`.rcss` sind die Formate der freien Bibliothek
    **RmlUi** (MIT-Lizenz), und RmlUi bringt genau so einen Element-Inspektor mit. Dass das Remaster RmlUi verwendet, ist
    daraus **erschlossen**, nicht vom Entwickler genannt.
- **Skripte**
  - Gold: Lua (Community Patch ändert Lua-Skripte).
  - Remaster: Lua offen zugänglich und auf eine aktuelle Version gebracht; Patch 5 hat eine `init.txt` im
    Skriptordner eingeführt. Mods wie „Unlock all portals“ bestehen nur aus Skripten (`scripts\server\`).
- **Texte und Sprachen**
  - Gold: Namen über `cLokaMgr::getText` (ModKit).
  - Remaster: `global.res` lässt sich laut Entwicklern de- und encodieren (Übersetzungen).
- **Wegfindung**
  - Gold: Middleware **Kynapse** (`Kaim::`) mit Navigationsnetz, über `cAIManager` erreichbar.
  - Remaster: Kynapse ist weg („alte SDKs nicht mehr unterstützt, z. B. Pathfinding“). Die Entwickler haben eine
    **eigene Wegfindung auf den alten Navigationsdaten** gebaut.
- **Physik:** Gold PhysX 1, Remaster PhysX 5.
- **Videos:** Gold Bink, Remaster MP4.
- **Mehrspieler und Anti-Cheat**
  - Remaster: auf dem PC Peer-to-Peer, ohne eigene Server (PC Games). Für keine der beiden Versionen wurde ein
    Anti-Cheat gefunden. Ein Mod sollte trotzdem für Einzelspieler gedacht sein.
- **Modding-Werkzeuge**
  - Gold: Generic Mod Enabler (JSGME), CM-Patch-Werkzeuge, Charakter-Editor, das ModKit (Zig, ImGui), RE-Notizen
    auf DarkMatters (teilweise Pseudocode der DLLs).
  - Remaster: Nexus-Seite (gut 30 Mods, alles Daten- und Skript-Mods), Vortex-Erweiterung, Plugin für Mod Organizer
    2, UI-Editor, Dokumentation von „Nora“ auf DarkMatters (Teilstand), ein ModdingKit ist angekündigt.

### Was das für die Barrierefreiheit bedeutet

- **Menüs, Dialoge, Tooltips, Gegenstände, Charakterwerte** (bei Sacred 1 die größte Arbeit):
  - Remaster: gut lösbar. Man liest den Elementbaum, den Fokus und den Text der Elemente (falls RmlUi bestätigt ist).
    Die Controller-Navigation hat bereits einen Fokus.
  - Gold: schwer. Man müsste Scaleform/Flash-Text abgreifen oder, wie bei Sacred 1, gezeichnete Schrift abfangen.
- **Objekte in der Welt, Held, Gegner, Namen:**
  - Gold: leicht, denn das ModKit hat das schon gefunden (Exporte).
  - Remaster: mittel. Die Objektliste muss erst gefunden werden; die Entwickler-Klassennamen helfen, falls RTTI oder
    Exporte vorhanden sind.
- **Wegfindung und Begehbarkeit:**
  - Gold: Kynapse-Netz abfragen (mittel).
  - Remaster: die Navigationsdaten liegen weiter in den Spieldateien (Entwickleraussage). Man liest sie und nutzt die
    eigene Wegsuche aus Sacred 1 (mittel).
- **Befehle ans Spiel** (gehen, angreifen, aufheben):
  - Gold: Ereignisse wie im ModKit (`cEventMoveTo`, `sEventAttack` …).
  - Remaster: Controller-Steuerung des Spiels selbst nutzen oder Eingaben einspeisen (wie bei Sacred 1).
- **Stabilität gegen Spiel-Updates:**
  - Gold: eingefroren, ändert sich nie mehr.
  - Remaster: wird noch gepatcht. Darum von Anfang an **Signaturen statt fester Adressen** (wie im Sacred-1-Mod).

## Was wir vom Sacred-1-Mod verwenden können

Der Sacred-1-Mod liegt in `C:\sacred\sacred-bild` (Branch `a11y`, Modul `src/a11y`). **Lizenz:** SacredBild steht unter
der GPL-3.0. Übernommener Code bindet das neue Projekt an die GPL-3.0 (Quellcode offenlegen, sobald man es
weitergibt). Das ist für einen Community-Mod üblich, muss aber bewusst entschieden werden.

### Nahezu unverändert übernehmbar (spielunabhängig)

- `src/a11y/speech.*`: Sprachausgabe über NVDA (`nvdaControllerClient`, 64-Bit-Version der DLL für das Remaster) oder
  Windows-Stimmen (SAPI), eigener Thread, alles ins Log.
- `src/a11y/audio.*`: räumliche Klänge über XAudio2 (Windows-eigen), unabhängig vom Spielsound; Wiederholrate nach
  Entfernung, Seite, Höhe.
- Die Klangdateien in `Sounds/` (Gegner, NPC, Quest-NPC, Truhe, Gegenstände nach Seltenheit, Gold, Tür, Portal, Wand,
  Abzweig).
- `src/a11y/path_finder.*`: hierarchisches A* (HPA*) über ein Gitter mit Kosten an Wänden und Glättung. Es braucht nur
  eine neue Quelle für „begehbar“.
- `src/a11y/guide.*`: Leitton entlang des Pfades, mit Neuberechnung beim Abweichen.
- `src/input/gamepad.*`: Gamepads über SDL3 (Xbox, PlayStation, Switch) mit Tastennamen.
- `src/a11y/mod_menu.*`: Aufbau des Mod-Menüs (Klangliste mit Lautstärken, Gesamtlautstärke, Tastenübersicht); die
  Inhalte werden angepasst.
- `installer/SacredBildA11y.iss` und `installer/build-setup.ps1`: Setup-Assistent (Inno Setup), Spielordner aus der
  Registry, Sicherung fremder DLLs, ini-Einträge.
- Die zweisprachigen Anleitungen als Vorlage (`README-Barrierefreiheit.de.md`, `README-Accessibility.en.md`).
- `tools/gen_sigs.py`, `tools/sigs.py`: Signaturen statt fester Adressen. Das Prinzip ist übertragbar; für 64 Bit
  (RIP-relative Adressen) muss man es anpassen.

### Als Muster übertragbar (gleiche Logik, neuer Spielzugriff)

- `world_sounds`: was sichtbar ist, als Klang. Nur Objekte, die auf dem Bildschirm sind.
- `places`: Orte, Questziele, gemerkte Orte; gespeichert pro Held.
- `region`: Regionsansage beim Betreten.
- `party`: Begleiter, mit Ansagen „schwer verletzt“ und „tot“.
- `taskbar`: Kampfkunst-Plätze, aktive Kunst, Aufladung („bereit“-Glocke).
- `item_nav`: Fenster in Bereichen (Händler, Rucksack, Ausrüstung, Charakter, Schmied), Feld für Feld, Klick an der
  Stelle, Ergebnisansagen (verkauft für …).
- `describe`: Rolle, Zustand, Position („2 von 6“) eines Bedienelements in Worten, deutsch und englisch.
- `terrain`: Wände als Wind, Abzweige.
- `fog`: Wegsuche nur über aufgedeckten Boden (Regel „nicht mehr als Sehende“).
- `key_drive`: gehen mit den Pfeiltasten, J/U als Klicks.
- `controller`/`bindings`: Pad-Steuerung mit zweiter Ebene (LT).
- `ui_nav`: Fokus und Navigation in Menüs. Beim Remaster gibt es die schon im Spiel; man muss sie nur vorlesen.
- Arbeitsweisen: Diagnose-Dump auf Tastendruck (Strg+Umschalt+F12), ausführliches Log, Selbsttests mit simulierten
  Tasten, die Testschleife mit dem Spieler.
- `C:\Sacred\Leitfaden-Navigation.md`: der allgemeine Navigations-Leitfaden (aus Diablo III); gilt für Sacred 2
  genauso.

### Nicht übertragbar

- Alle Sacred-1-Adressen und Strukturen (`src/game/sacred_addr.h`, die Offsets in `src/a11y/*`), die Leser der
  Weltdateien (`walk_map`) und der Häuser.
- `screen_text` (Abfangen der gezeichneten Schrift): beim Remaster ersetzt durch den Elementbaum der Oberfläche. Bei
  Gold würde man wieder so etwas brauchen.
- Die DirectDraw/Direct3D-7-Teile von SacredBild (Auflösung, Renderer). Für einen Barrierefreiheits-Mod sind sie nicht
  nötig.

## Offene Punkte (in Schritt 0 des Leitfadens zu prüfen)

1. Hat das Remaster noch DLLs mit exportierten C++-Namen (`s2logic.dll` o. ä.) oder RTTI-Klassennamen in der exe?
2. Gibt es im Remaster noch `system/plugins.cfg` und `dllStartPlugin`?
3. Verwendet das Remaster wirklich RmlUi (Zeichenketten `Rml::` in der exe oder DLL, eine `RmlCore.dll`)? Welche
   Version? Ist RmlUi statisch eingebunden?
4. Verwendet Gold wirklich Scaleform (Zeichenketten `GFx`, `Scaleform`, `.gfx`-Dateien)?
5. Wie sehen die Lua-Version und `init.txt` aus? Kann ein eigenes Skript beim Start laufen und Spieldaten abfragen?
6. Wo liegen die Navigationsdaten des Remasters, und in welchem Format?
7. Ist die Steam-exe des Remasters geschützt (SteamStub)? Bei GOG sollte es keinen Schutz geben.

## Quellen

- Steam: Sacred 2 Remaster (Shopseite, Systemanforderungen, Bonus Gold): https://store.steampowered.com/app/3906660/Sacred_2_Remaster/
- Steam: Sacred 2 Gold (Kauf führt zum Remaster mit Gold): https://store.steampowered.com/app/225640
- Steam-News des Remasters (Patches 3–6, UI-Debug-Zweig, Modding-Beiträge): https://steamcommunity.com/app/3906660/allnews/
- Steam-Diskussion „Reasons for lost content and other differences from original“ (Entwicklertext): https://steamcommunity.com/app/3906660/discussions/0/678482059259288211/
- PCGamingWiki: Sacred 2: Remaster (The Forge, DX12, PhysX 5): https://www.pcgamingwiki.com/wiki/Sacred_2:_Remaster
- PC Games Hardware, Hintergründe vor Release (64 Bit, keine Modding-Tools, MP4): https://www.pcgameshardware.de/Sacred-2-Fallen-Angel-Spiel-491/News/Hintergruedne-vor-Release-1486165/
- PC Games, Test (64-Bit-Port, Mehrspieler Peer-to-Peer): https://www.pcgames.de/Sacred-2-Fallen-Angel-Remaster-Spiel-75314/Tests/Review-PC-PS5-Wertung-1486277/
- Xbox Wire, Behind the Scenes: https://news.xbox.com/en-us/2025/11/13/sacred-2-remaster-behind-the-scenes-of-a-legendary-rpg/
- GOG: Sacred 2 Remaster (DRM-frei): https://www.gog.com/en/game/sacred_2_remaster
- Sacred-2-Gold-ModKit (Plugin-Lader, Exporte, Ereignisse): https://github.com/Rampere-98/Sacred-2-Gold-ModKit und docs/ENGINE.md darin
- DarkMatters, DLL-Modding-Thread zu Gold: https://darkmatters.org/forums/index.php?/topic/72304-modifying-coresystem-game-files-s2coredll-s2logicdll-s2editordll/
- DarkMatters-Forum (Remaster-Dokumentation von Nora im Bereich „Files“): https://darkmatters.org/forums/index.php
- Nexus Mods, Sacred 2 Remaster: https://www.nexusmods.com/games/sacred2remaster/mods ; Vortex-Erweiterung: https://www.nexusmods.com/site/mods/1544 ; MO2-Plugin: https://www.nexusmods.com/sacred2remaster/mods/22
- Steam-Leitfaden „Sacred 2: Collection of Excellent Mods“ (CM Patch, JSGME): https://steamcommunity.com/sharedfiles/filedetails/?id=3686620109
- Nexus-Forum 2011, Scaleform-Hinweis zu Sacred 2: https://forums.nexusmods.com/topic/458230-editing-the-ui
- RmlUi (MIT-Lizenz, Debugger): https://github.com/mikke89/RmlUi und https://mikke89.github.io/RmlUiDoc/pages/cpp_manual/debugger.html
