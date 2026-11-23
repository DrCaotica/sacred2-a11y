# Leitfaden: Sacred 2 barrierefrei machen

Stand: 14.11.2026. Dieser Leitfaden ist für ein neues Projekt gedacht: einen Mod, der **Sacred 2** für blinde
Spielerinnen und Spieler genauso spielbar macht wie unser Mod für **Sacred 1** (Sacred Gold, Projekt
`C:\sacred\sacred-bild`, Branch `a11y`, privates Repo DrCaotica/sacred-bild). Er ist so geschrieben, dass er ohne das
alte Projekt verständlich ist.

**Was ins neue Projekt gehört:** diese Datei, `Sacred2-Analyse.md` (warum Remaster, was offen ist, Quellen) und
`Leitfaden-Navigation.md` (allgemeiner Navigations-Leitfaden aus Diablo III: Koordinaten, Wegsuche, Leitton, Radar).
Alle drei liegen in `C:\Sacred`.

## Inhalt

1. Ziel und feste Regeln
2. Ausgangslage und Wahl der Version
3. Schritt 0: Prüfungen am ersten Tag
4. Architektur
5. Funktionsumfang: der Stand von Sacred 1 als Checkliste
6. Fahrplan in Phasen
7. Wie man die Daten des Spiels findet
8. Was aus dem Sacred-1-Mod übernommen wird
9. Zusammenarbeit mit dem Spieler
10. Lektionen aus Sacred 1

---

## 1. Ziel und feste Regeln

**Ziel:** Ein blinder Spieler spielt Sacred 2 ohne sehende Hilfe, mit NVDA, mit Tastatur oder Gamepad: Menüs,
Charaktererstellung, Spielstände, Kampf, Erkundung, Quests, Handel, Ausrüstung, Fertigkeiten.

**Regeln, die der Spieler festgelegt hat** (gelten ohne Ausnahme):

- **Nicht mehr verraten, als ein sehender Spieler sieht.** Listen, Klänge und Orte zeigen nur, was auf dem Bildschirm
  ist oder was die Karte des Spiels aufgedeckt zeigt. Im Zweifel strenger. Ausnahme ist, was das Spiel selbst überall
  zeigt (zum Beispiel die Markierung des Questziels).
- **Ansagen in der Sprache des Spiels.** Jeder Text des Mods gibt es auf Deutsch und auf Englisch; welcher gilt, folgt
  der Spielsprache, nicht der Windows-Sprache. Wo möglich werden die eigenen Texte des Spiels vorgelesen.
- **Der Spieler spielt selbst.** Der Mod liest vor, führt mit Tönen und klickt nur auf Tastendruck des Spielers dort,
  wo ein Sehender klicken würde. Keine Automatik, die für den Spieler kämpft oder läuft.
- **Tastatur und Gamepad** gleichwertig; die Tasten des Spiels bleiben, die des Mods kommen dazu, ohne sie zu stören.
- **Mit dem Spieler wird Deutsch gesprochen.** Code, Kommentare und Commit-Texte auf Englisch.

## 2. Ausgangslage und Wahl der Version

Für Sacred 1 gab es SacredBild, eine fertige Erweiterung (Hook-DLL, Signatur-System, Controller-Steuerung), auf der der
Mod aufbauen konnte. **Für Sacred 2 gibt es nichts Vergleichbares.** Das Fundament muss man selbst bauen.

Es gibt zwei Versionen, beide mit einem Kauf (das Remaster enthält Gold als Bonus, GOG-Version ohne Kopierschutz
empfohlen):

- **Sacred 2 Remaster** (2025, 64 Bit, Direct3D 12): Oberfläche in `.rml`/`.rcss`, also ein Elementbaum mit Text
  (Bibliothek RmlUi, erschlossen). Lua offen, eigener UI-Debug-Zweig, wird noch gepatcht. Code-Einstieg unbekannt.
- **Sacred 2 Gold** (2009, 32 Bit, Direct3D 9): DLLs mit exportierten C++-Namen, eingebauter Plugin-Lader,
  öffentliches ModKit. Die Oberfläche ist vermutlich Flash (Scaleform, unbestätigt) und damit schwer vorzulesen.

**Empfehlung: Remaster**, weil das Vorlesen der Oberfläche bei Sacred 1 die meiste Arbeit war und der Elementbaum des
Remasters genau das leicht macht. **Gold** ist die Rückfallebene. Die Entscheidung fällt nach Schritt 0. Einzelheiten
und Quellen stehen in `Sacred2-Analyse.md`.

## 3. Schritt 0: Prüfungen am ersten Tag

Bevor eine Zeile Mod-Code entsteht, werden beide Versionen installiert und untersucht. Nur lesen, nichts ändern;
Ergebnisse in eine Datei `docs/Schritt0.md` des neuen Projekts schreiben.

1. **Dateiliste** beider Versionen: exe, DLLs (Namen, Größe, 32/64 Bit), Ordner `system`, `scripts`, `pak`, UI-Ordner,
   Konfigurationsdateien (`options.txt`, `optionsCustom.txt` in `%LOCALAPPDATA%`).
2. **Exporte:** `dumpbin /exports` (aus den VS Build Tools) für jede DLL und die exe des Remasters. Viele C++-Namen
   (`?getHeroRef@cObjectMgr@@...`) wären ein Glücksfall: dann funktioniert der Gold-Weg (Namen statt Adressen) auch hier.
3. **RTTI:** nach `.?AV` suchen (Klassennamen wie `cEntityCreature`, `cObjectMgr`). Die Klassennamen von Gold
   (aus dem ModKit) dienen als Suchliste.
4. **Plugin-Lader:** Gibt es im Remaster `system/plugins.cfg` und das Symbol `dllStartPlugin`? Wenn ja: Einstieg
   ohne Stellvertreter-DLL.
5. **Oberfläche:** in exe/DLLs nach `Rml::`, `RmlUi`, `Rml::Context`, `Rml::ElementDocument` suchen (bestätigt RmlUi,
   zeigt, ob statisch eingebunden und welche Version). Bei Gold nach `GFx`, `Scaleform`, `.gfx`, `.swf`.
6. **Lua:** Version (`Lua 5.x`-Zeichenkette), `scripts\init.txt` (Patch 5) lesen: Kann ein eigenes Skript beim Start
   laufen? Welche Funktionen stellt das Spiel Lua zur Verfügung (Liste der registrierten Namen)?
7. **Navigationsdaten:** Wo liegen sie, welches Format? Beim Remaster laut Entwicklern die „alten Nav-Daten“.
8. **Texte:** `global.res` des Remasters (Format, Sprachen; bei Sacred 1 war es eine Tabelle Hash → UTF-16-Text).
9. **UI-Debug-Zweig** des Remasters (Steam-Beta): Was zeigt er (Elementnamen, Baum)? Er ist das beste Werkzeug, um die
   Oberfläche kennenzulernen.
10. **Schutz:** Ist die exe gepackt (SteamStub bei Steam)? Bei GOG sollte es keinen Schutz geben.

**Entscheidungsregel:**

- Remaster mit bestätigtem RmlUi und mit Exporten oder RTTI: **Remaster.**
- Remaster mit RmlUi, aber ohne Exporte und RTTI: trotzdem Remaster. Der Code-Zugriff wird über Signaturen und
  Zeichenketten aufgebaut (mehr Arbeit, aber die Oberfläche spart mehr).
- Remaster ohne lesbaren Elementbaum (RmlUi nicht bestätigt, Text nur als gezeichnete Schrift): neu abwägen; dann ist
  **Gold** mit seinen Exporten vermutlich schneller.

## 4. Architektur

- **Eine DLL im Spielordner**, 64 Bit für das Remaster (32 Bit für Gold), C++20, CMake + vcpkg, MSVC (wie Sacred 1:
  VS Build Tools liegen auf `A:\BuildTools`, vcpkg auf `A:\vcpkg`, weil C: fast voll ist).
- **Einstieg:**
  - Plugin-Lader, falls vorhanden (`plugins.cfg`).
  - Sonst eine Stellvertreter-DLL, die das Spiel ohnehin lädt (`version.dll`, `winmm.dll`, `dinput8.dll` oder `dxgi.dll`
    – vorher prüfen, welche das Spiel aus dem eigenen Ordner lädt), die alle Aufrufe an die echte System-DLL
    weiterreicht.
  - Hooks mit Microsoft Detours (in Sacred 1 bewährt).
- **Signaturen statt fester Adressen** von Anfang an: Das Remaster wird noch gepatcht, und es gibt verschiedene Stores.
  Jede Adresse wird beim Start über ein Byte-Muster gefunden; fehlt eines, schaltet sich nur die betroffene Funktion
  ab und das Log sagt welche. In Sacred 1: `tools/gen_sigs.py`, `tools/sigs.py`, `src/game/sacred_addr.h`. Für 64 Bit
  muss man RIP-relative Adressen auflösen.
- **Threads:**
  - Spiel-Thread: Hooks, Lesen des Spielzustands.
  - Eigener Sprach-Thread: `say()` kehrt sofort zurück.
  - Eigener Audio-Thread: XAudio2, räumliche Klänge.
  - Wegsuche im Hintergrund.
  - Spieldaten nur dort lesen, wo das Spiel sie nicht gerade ändert. Bei Sacred 1 war das der Präsentations-Thread
    einmal pro Frame.
- **Sprachausgabe:** NVDA über `nvdaControllerClient` (**64-Bit**-DLL für das Remaster), sonst SAPI. Alles Gesagte ins
  Log.
- **Konfiguration:** eine ini neben der exe (Abschnitte wie `[A11y]`, `[Controller]`, `[A11y.Volumes]`); jede Option
  dokumentiert.
- **Diagnose von Tag 1 an:**
  - Ausführliches Log, das vorherige Log wird aufbewahrt.
  - **Dump auf Tastendruck** (Strg+Umschalt+F12): Bildschirm, Fokus, Elementbaum, Objekte, Held, Fenster.
  - Absturz-Dumps.
  - Der Spieler schickt nach jedem Test Log und Dump; das ist die wichtigste Informationsquelle.
- **Mod-Menü** (F11, Pad R3 + Start), nur gesprochen: Klangliste mit Lautstärke je Klang, Gesamtlautstärke, Klänge an
  oder aus, Tastenübersicht.

## 5. Funktionsumfang: der Stand von Sacred 1 als Checkliste

Das ist alles, was der Sacred-1-Mod kann. Für Gleichstand muss jeder Punkt in Sacred 2 eine Entsprechung bekommen.
In Klammern die Datei im Sacred-1-Projekt, in der man nachsehen kann, wie es dort gelöst ist.

### Menüs und Oberfläche

- [ ] Fokus vorlesen mit Rolle, Zustand und Position („Spiel laden, Schaltfläche, 5 von 7“); neuer Bildschirm mit Titel
  (`a11y.cpp`, `describe.cpp`)
- [ ] Tastatur in Menüs: Pfeile in Richtung, Tab/Umschalt+Tab, Pos1/Ende, Enter/Leertaste klicken, Links/Rechts für
  Regler und Auswahllisten (`game/ui_nav.cpp`)
- [ ] F12 Fokus wiederholen, Umschalt+F12 ganzen Bildschirm, Strg+F12 letzte Meldung, Strg Sprache anhalten
- [ ] Tooltips, Tutorial-Fenster, Meldungen und Dialogtexte von NPCs vorlesen, sobald sie erscheinen
- [ ] Charaktererstellung (Klasse, Name, Schwierigkeit, Hardcore), Spielstände laden/speichern/löschen, Optionen
  einschließlich Pad-Belegung („nicht belegt“ ansagen)
- [ ] Gespräche mit NPCs: Text und Antworten
- [ ] Rückfragen des Spiels (Kaufen/Verkaufen, Hinweise) mit Bestätigen/Abbrechen

### In der Welt: Steuerung

- [ ] Gehen mit den Pfeiltasten (wie ein Stick), J = Linksklick/Angriff auf das beste Ziel, U = Rechtsklick/aktive
  Kampfkunst (`input/key_drive.*`)
- [ ] Gamepad komplett, mit zweiter Ebene (LT) und Bildschirmleser-Ebene (R3 halten) (`game/controller.*`,
  `input/bindings.*`, `input/gamepad.*`). Das Remaster hat eigene Controller-Steuerung: nutzen statt nachbauen.
- [ ] K: Status (Gesundheit, was auflädt, Tageszeit); Umschalt+K: Begleiter (`daytime.*`, `party.*`, `taskbar.*`)

### In der Welt: Hören

- [ ] Räumliche Klänge für alles Sichtbare, schneller je näher, Seite, tiefer unterhalb: Gegner, NPCs, NPCs mit
  Auftrag (eigener Klang), Truhen/Behälter, Türen (`world_sounds.*`, `audio.*`)
- [ ] Gegenstände am Boden dauerhaft als Schleife, nach Seltenheit (normal, magisch, selten, einzigartig/Set), Gold,
  Tränke; Transportsteine/Portale
- [ ] Wände als Wind aus ihrer Richtung, Abzweige und Biegungen, F7 „freie Wege von hier“ (`terrain.*`)
- [ ] „Bereit“-Glocke, wenn eine Kampfkunst aufgeladen ist (`taskbar.*`)
- [ ] Begleiter: Klang, Ansagen „schwer verletzt“, „gestorben“, „dazugekommen“, „gegangen“ (`party.*`)
- [ ] Aufgehobenes ansagen („Aufgehoben: Heiltrank“) (`pickup.*`)

### In der Welt: Orientierung und Führung

- [ ] Liste von allem auf dem Bildschirm (Bild runter/hoch), Gruppen (Strg+Bild): Gegner, Figuren, Gegenstände,
  Orte, Begleiter; mit Richtung und Entfernung; NPC-Zeichen nach dem Namen („Quest“, „Schmied“, „Händler“)
  (`a11y.cpp`, `world_sounds.cpp`)
- [ ] Markieren (Enter) mit Leitton, der entlang eines gefundenen Wegs führt; Ende = Richtung, Entfernung, Weg;
  Rücktaste löscht (`guide.*`, `path_finder.*`)
- [ ] Wegfindung nur über aufgedeckten Boden (Nebel des Krieges des Spiels) (`fog.*`)
- [ ] Orte jenseits des Bildschirms: Questziele (Hauptquest zuerst), Orte der Weltkarte, aktivierte und aufgedeckte
  Transportsteine, getroffene Händler/Schmiede; gemerkte Orte (Einfg merken, Entf vergessen), pro Held gespeichert
  (`places.*`)
- [ ] Regionsansage beim Betreten (`region.*`); Shift+F7 „wo bin ich“
- [ ] Häuser und Innenräume, Türen offen/zu, „Im Haus“/„Draußen bei …“. Für Sacred 2 gilt das entsprechend für
  Höhlen, Dungeons und Stockwerke.

### Gegenstände und Fenster

- [ ] Fenster in Bereichen (Tab, Pad Y), Feld für Feld (Pfeile), Klick an der Stelle (Enter/Leertaste)
  (`item_nav.*`, `items.*`)
- [ ] Gegenstände vollständig wie im Tooltip: Name, Seltenheit, Werte, Boni, Anforderungen, Preis
- [ ] Händler: Ware als Liste, Kaufen/Verkaufen mit Rückfrage und Ergebnis („Verkauft für 466 Gold, jetzt 719 Gold“)
- [ ] Ausrüstung je Platz; Charakterwerte Zeile für Zeile mit Tooltip, Punkte verteilen
- [ ] Schmied (Sockel/Fassungen, Schmiedekünste, Kosten)
- [ ] Kampfkünste: Liste mit Tooltip, „nicht erlernt“, auf Tasten legen; Waffenplätze; Runen lesen und sagen, ob
  erlernt
- [ ] Aufgenommen/Abgelegt ansagen

### Rund um den Mod

- [ ] Mod-Menü (F11) mit Klangliste, Lautstärken, Tastenübersicht für Tastatur und Pad (`mod_menu.*`)
- [ ] Diagnose-Dump und Log
- [ ] Setup-Assistent (Inno Setup, Spielordner aus Registry, Sicherung fremder DLLs, ini-Einträge, saubere
  Deinstallation) (`installer/*`)
- [ ] Anleitungen auf Deutsch und Englisch mit allen Tasten von Spiel und Mod (`README-Barrierefreiheit.de.md`,
  `README-Accessibility.en.md`)

### Was es in Sacred 2 zusätzlich gibt (in Sacred 1 nicht vorhanden; im Spiel prüfen)

- **Kamera:** Sacred 2 ist 3D; die Kamera lässt sich drehen (aus der Spielkenntnis, im Spiel prüfen). Richtungen müssen
  dann auf die Kamera bezogen sein (wie der Spieler sie hört), oder der Mod setzt die Kamera auf eine feste Ausrichtung
  zurück. Siehe `Leitfaden-Navigation.md`, Abschnitte 4 und 11 (3D).
- **Reittiere** (Pferde und klassenspezifische Reittiere): Aufsitzen und Absteigen ansagen.
- **Gottheit, Fertigkeiten mit Stufen, Kampfkunst-Modifikationen (Runen und Kombinationen), Buffs/Aspekte:** alles im
  Charakter- und Kampfkunstfenster vorlesbar machen.
- **Teleporter, Schreine, Tag und Nacht, Wetter,** wo es spielerisch zählt.
- **Minikarte und Weltkarte mit Markierungen** (Quest, Händler, Teleporter): Quelle für die Orte-Liste, mit der Regel
  „nur was aufgedeckt ist“.

## 6. Fahrplan in Phasen

Jede Phase endet erst, wenn der Spieler sie im Spiel bestätigt hat.

1. **Fundament.** DLL lädt, Log, Signatur-System, Sprachausgabe (NVDA/SAPI), Dump-Taste. *Fertig, wenn:* beim Start
   „Mod geladen“ gesagt wird und der Dump Dateien schreibt.
2. **Menüs.** Elementbaum lesen, Fokus vorlesen (mit Rolle, Zustand, Position), Bildschirmtitel, Tooltips, Rückfragen.
   *Fertig, wenn:* der Spieler ohne Hilfe einen Charakter erstellt, ein Spiel startet, speichert und lädt.
3. **Welt lesen.** Held (Position, Gesundheit), Objekte auf dem Bildschirm, Namen in Spielsprache, Feindlichkeit.
   *Fertig, wenn:* der Dump die Objekte auf dem Bildschirm mit Namen und Position zeigt.
4. **Hören und Liste.** Räumliche Klänge (übernommenes `audio`), Liste mit Gruppen, Markierung mit direktem Leitton,
   Tastatursteuerung in der Welt. *Fertig, wenn:* der Spieler zu einem NPC findet und ihn anspricht.
5. **Wege.** Begehbarkeit aus den Navigationsdaten, Wegsuche (übernommenes `path_finder`), Leitton entlang des Wegs,
   Wände/Abzweige, Nebel des Krieges. *Fertig, wenn:* der Spieler durch eine Stadt zu einem markierten Ort geführt
   wird.
6. **Kampf.** Gegner hören, angreifen (J/U, Pad), Kampfkünste und Aufladung, Status K, Begleiter, Tränke.
7. **Fenster.** Inventar, Ausrüstung, Händler, Schmied, Charakterwerte, Kampfkünste, Fertigkeiten.
8. **Welt jenseits des Bildschirms.** Questziele, Karte, Teleporter, Regionen, gemerkte Orte, Reittiere.
9. **Abschluss.** Mod-Menü, Tastenübersicht, Anleitungen DE/EN, Setup, Release im privaten Repo.

## 7. Wie man die Daten des Spiels findet

### Oberfläche (Remaster, falls RmlUi bestätigt)

- RmlUi ist frei (MIT), die Quellen liegen auf GitHub (mikke89/RmlUi). Damit sind die Datenstrukturen bekannt:
  `Rml::Context` (ein Kontext je Bildschirmebene), darin `Rml::ElementDocument`s, darin `Rml::Element`s mit Tag, Id,
  Klassen, Attributen und Text.
- **Kontexte finden:**
  - Ist RmlUi als DLL dabei, sind `Rml::GetContext`/`Rml::GetNumContexts` exportiert.
  - Ist es statisch eingebunden, die Funktionen über ihre Zeichenketten und Signaturen finden; die passende
    RmlUi-Version selbst bauen und die Muster vergleichen.
- **Vorlesen:**
  - `Context::GetFocusElement()` und `GetHoverElement()`, dazu ein eigener `Rml::EventListener` am Wurzelelement für
    `focus`, `mouseover`, `show` und `hide`. Text über `GetInnerRML()` (Markup entfernen) bzw. die Textknoten.
  - Rolle und Zustand aus Tag, Klassen und Attributen (`button`, `input type=checkbox`, `checked`, `disabled`,
    `select`).
  - Eigene „rml modifiers“ des Spiels (Patch 5) beachten.
- **Elemente, die das Spiel im C++ erzeugt** (Inventar-Zellen, Tooltips), zeigt der UI-Debug-Zweig mit Namen; dort
  zuerst nachsehen.
- **Navigation:** Das Spiel hat Controller-Navigation in den Menüs. Tastatureingaben auf diese Navigation abbilden,
  statt eine eigene zu bauen (bei Sacred 1 musste `ui_nav` alles selbst machen).

### Oberfläche (Gold, falls Scaleform)

- Text abgreifen, wo er gesetzt wird (Textfelder der Flash-Filme, `SetVariable`/`Invoke`-Aufrufe der GFx-Schnittstelle)
  oder wo er gezeichnet wird (wie `screen_text` in Sacred 1). Deutlich mühsamer.

### Spielwelt

- **Gold:** Exporte, siehe ModKit `docs/ENGINE.md`:
  - `cObjectMgr::getHeroRef(0)`, `getDynamic(ref)`, `getNearListElement(i, flags)`.
  - `queryStatus` (Gesundheit über `query_creatureHealth_get`), `cTypeMgr::isItem`/`isCreature`, `cLokaMgr::getText`
    für Namen.
  - Befehle über Ereignisse an `cKernel::pushEvent`.
- **Remaster:** dieselben Klassennamen in RTTI oder Zeichenketten suchen (der Code wurde portiert, die Namen haben
  wahrscheinlich überlebt – erschlossen). Mit x64dbg/Cheat Engine den Helden über seine Gesundheit oder Position finden,
  dann rückwärts die Verwaltung. Ghidra für die statische Analyse; die Lua-Schnittstelle des Spiels zeigt, welche
  C++-Funktionen es gibt.
- **„Was ein Sehender sieht“:** die Liste der in diesem Frame gezeichneten oder anklickbaren Objekte verwenden (bei
  Sacred 1 die Pick-Liste der Weltansicht), nicht die ganze Objektliste.
- **Begehbarkeit:** Navigationsnetz oder -gitter aus den Spieldateien lesen (Gold: Kynapse-Netz über `Kaim::`;
  Remaster: die alten Nav-Daten). Vorher prüfen, ob die eigene Wegsuche des Spiels für einen Punkt abfragbar ist (dann
  genügt es, ihr Ergebnis zu nehmen).
- **Texte:** Namen immer aus der Text-Tabelle des Spiels in der aktiven Sprache (`global.res`/`cLokaMgr`), nie selbst
  übersetzen.

### Werkzeuge

- Ghidra, x64dbg, Cheat Engine, `dumpbin`, Python mit `pefile` und `capstone` (in Sacred 1 die eigenen Skripte in
  `tools/`).
- Selbsttests mit simulierten Tasten (`keybd_event`, PowerShell-Skript) und Bildschirmfotos des Spielfensters.

## 8. Was aus dem Sacred-1-Mod übernommen wird

Kurzfassung. Die vollständige Liste steht in `Sacred2-Analyse.md`. **Lizenz:** Der Sacred-1-Code steht unter GPL-3.0;
wer ihn übernimmt, macht das neue Projekt zu GPL-3.0.

- **Übernehmen:**
  - `speech` (NVDA/SAPI), `audio` (XAudio2 räumlich), `path_finder` (HPA*), `guide` (Leitton am Weg).
  - `gamepad` (SDL3), das Gerüst von `mod_menu`, die Klangdateien.
  - Setup-Skript und Anleitungsvorlagen, das Signatur-Prinzip.
- **Als Muster:** `world_sounds`, `places`, `region`, `party`, `taskbar`, `item_nav`, `describe`, `terrain`, `fog`,
  `key_drive`, `controller`/`bindings`, `ui_nav`.
- **Neu bauen:** alles, was Spieldaten liest (Adressen, Strukturen), das Vorlesen der Oberfläche (beim Remaster über
  den Elementbaum statt über gezeichnete Schrift), das Lesen der Navigationsdaten.

## 9. Zusammenarbeit mit dem Spieler

- Der Spieler testet im Spiel und sagt dann zum Beispiel „schau dir Log und Dump an“. Dann das neueste Log und den
  neuesten Dump lesen, bevor man etwas vermutet.
- Neue Funktionen klein halten, bauen, ins Spiel kopieren (das Spiel muss dafür beendet sein), und klar sagen, was
  ungetestet ist.
- Vor großen Entscheidungen fragen (zum Beispiel Tastenbelegung, Verhalten im Spiel); Kleinigkeiten selbst sinnvoll
  entscheiden und es dazusagen.
- Was der Spieler bestätigt hat, festhalten; nur wirklich Bestätigtes als „funktioniert“ bezeichnen.
- Commits nur auf Wunsch hochladen; das Repo bleibt privat, bis der Spieler etwas anderes sagt.
- Wenn möglich selbst testen (Spiel starten, Tasten simulieren, Log lesen), aber nie mit den Spielständen des Spielers
  speichern.

## 10. Lektionen aus Sacred 1

- **Signaturen sofort.** Feste Adressen mussten später für die deutsche exe alle umgestellt werden. Gleich beide
  Sprachversionen (und Steam/GOG) prüfen.
- **Nie loggen oder Spieldaten lesen, während Hooks installiert werden.** Ein Log-Aufruf in einer Funktion, die schon
  während der Installation läuft, hat den Start aufgehängt.
- **Sprache des Spiels erkennen,** nicht die der Exe-Datei oder von Windows. Bei Sacred 1 meldete die deutsche exe
  intern „US“.
- **Tooltips erscheinen verzögert** (bei Sacred 1 etwa 0,1 s nach dem Darüberfahren). Warten, bis derselbe Text zwei
  Frames lang steht, und den Text der vorherigen Stelle nicht noch einmal nehmen.
- **Klicks tun nicht immer, was man denkt.** Ein Klick auf eine Kampfkunst hat sie aufgenommen, statt sie auf die Taste
  zu legen; dafür ruft der Mod die Funktion des Spiels direkt auf. Erst im Code nachsehen, was der Klick auslöst.
- **Ablegen mit der Maus:** Das Spiel prüfte die Zelle unter der linken oberen Ecke des getragenen Gegenstands, nicht
  unter dem Klick.
- **Werte, die nur gezeichnet werden** (Charakterwerte), las man durch Darüberfahren Zeile für Zeile. Beim
  Remaster hoffentlich unnötig (Elementbaum).
- **Nur Änderungen ansagen,** sonst wird es zu viel. Den Rest auf Abruf (F12, Ende, K).
- **Der Spieler entscheidet die Tasten.** Freie Tasten vorher im Spielcode prüfen (bei Sacred 1 die Buchstabentabelle).
- **NVDA-Helfer kann abstürzen,** wenn eine NVDA-DLL in den Spielprozess geladen ist. Im Log beobachten.
- **Spielstände sind heilig.** Selbsttests nie speichern; beim Beenden über das Menü wird nicht gespeichert.
