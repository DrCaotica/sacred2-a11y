# Sacred 2 Remaster: Barrierefreiheits-Mod (Stand: Menüs, erste Schritte in der Spielwelt)

Die Mod macht Sacred 2 Remaster mit einem Screenreader (NVDA) oder mit den Windows-Stimmen spielbar. Dieser Stand
umfasst **alle Menüs**: Hauptmenü, Charakterauswahl, Charaktererstellung, Optionen mit Tastenbelegung, Videos,
Mitwirkende, Rückfragen und das Spielmenü (Escape im Spiel). Die Navigation in der Spielwelt folgt.

## Installation

In den Spielordner (`...\steamapps\common\Sacred 2 Remaster`) kommen:

- `dinput8.dll` (die Mod)
- `nvdaControllerClient.dll` (64 Bit, von NV Access)
- der Ordner `Sacred2A11y` (Klänge)

Beim ersten Start legt die Mod `Sacred2A11y.ini` an. Läuft NVDA, spricht die Mod über NVDA, sonst über die
Windows-Stimmen. Die Sprache folgt der Sprache des Spiels (Steam).

Entfernen: `dinput8.dll` löschen.

## Tasten in Menüs

| Taste | Wirkung |
|---|---|
| Pfeil hoch / runter, W / S | voriges / nächstes Element (alle Elemente der Reihe nach, im Kreis) |
| Pfeil links / rechts, A / D | bei einer Einstellung: Wert ändern; bei Registerkarten: Karte wechseln; sonst wie hoch/runter |
| Enter, Leertaste | auslösen (Schaltfläche, Kontrollkästchen umschalten, Einstellung weiterschalten) |
| Tab / Umschalt+Tab | zwischen den Bereichen eines Bildschirms wechseln (Optionen: Kategorien und Einstellungen); bei Registerkarten: nächste / vorige Karte |
| Bild hoch / Bild runter, Strg+Tab | vorige / nächste Registerkarte |
| Pos1 / Ende | erstes / letztes Element |
| Escape | zurück (wenn das Spiel selbst nicht reagiert, drückt die Mod die Schaltfläche „Zurück“) |
| F6 | aktuelles Element wiederholen |
| Umschalt+F6 | ganzen Bildschirm vorlesen |
| Strg+F6 | letzte Meldung des Spiels wiederholen |
| Strg | Sprache anhalten |
| Strg+Umschalt+F6 | Diagnose-Dump schreiben (für Fehlerberichte) |

W/A/S/D gelten nur außerhalb der Spielwelt (dort laufen sie) und nicht beim Tippen in einem Namensfeld. F12 geht
ebenfalls statt F6, wenn Steam die Taste nicht für Screenshots abfängt.

Was angesagt wird: Name, Rolle (Schaltfläche, Registerkarte, Auswahl, Eingabefeld, Kontrollkästchen,
Tastenbelegung), Zustand (ausgewählt, aktiviert, nicht verfügbar), Wert und Position („3 von 7“). Dazu Überschriften
beim Betreten eines Abschnitts, der Name eines neuen Bildschirms, Rückfragen mit ihrem Text, Beschreibungen, die sich
ändern (Klassen, Götter, Schwierigkeit), Ladebildschirm, Zwischensequenzen, eingeblendete Meldungen und Ortsnamen.

Charaktererstellung: Bei den Göttern wählt der Cursor den Gott gleich aus, danach folgt seine Beschreibung. In der
Anpassung sagt die Mod zu den Zahlen des Spiels einen Farbnamen (Haar, Haut, Kistenträger = der Kobold, der die Kiste
trägt) und beschreibt die Frisuren (Seraphim, Dryadin, Hochelfe; die anderen Klassen haben keine).

## In der Spielwelt: Umgebung

Das Spiel: W/S laufen vor/zurück in Blickrichtung, U/O seitwärts, A/D drehen die Kamera. Die Mod nennt Richtungen
deshalb **relativ zur Kamera**: „vorn“ heißt „mit W erreichbar“.

| Taste | Wirkung |
|---|---|
| Pfeil runter / hoch | nächste / vorige Figur in der Nähe (die nächste zuerst) |
| Pfeil rechts / links | Gruppe wechseln: Alles, Gegner, Figuren |
| Ende | aktuelle Figur noch einmal, mit neuer Richtung und Entfernung |

Angesagt wird: Name (so wie das Spiel ihn nennt), „Gegner“ bei Feinden, Richtung (vorn, rechts vorn, rechts, rechts
hinten, hinten, links hinten, links, links vorn), Entfernung in Metern, „oben“/„unten“ bei deutlichem Höhenunterschied,
Position in der Liste. Die Liste reicht etwa 30 Meter weit. Noch nicht dabei: Gegenstände am Boden, Türen, Truhen,
Teleporter, Töne.

## Namensfeld

Wer auf dem Namensfeld steht, tippt direkt. Der vorgegebene Name ist markiert und wird beim ersten Buchstaben ersetzt.
Jeder Buchstabe wird angesagt, Rücktaste und Entf sagen, was gelöscht wurde, Pfeil links/rechts, Pos1 und Ende sagen
das Zeichen an der Schreibmarke.

## Tastenbelegung in den Optionen

Enter auf einer Tastenbelegung: Die Mod sagt „Neue Taste drücken“, die nächste Taste gehört dem Spiel. Danach wird die
neue Belegung angesagt. Escape bricht ab.

## Gamepad

Das Spiel führt die Menüs selbst mit dem Gamepad. Die Mod liest vor, was den Fokus bekommt, und nimmt die Richtungen
des Steuerkreuzes wie die Pfeiltasten (alle Elemente der Reihe nach). **Noch nicht mit einem echten Gamepad getestet.**

## Einstellungen (`Sacred2A11y.ini`)

- `[Speech] Backend` = auto | nvda | sapi | log
- `[Speech] Language` = auto | de | en
- `[Menu] SpeakHover` = 1: auch sagen, worauf die Maus zeigt
- `[Debug] Log` = 0 | 1 | 2 (2 = ausführlich)

## Bei Problemen

`Sacred2A11y.log` im Spielordner (und die beiden vorigen Logs `.prev`, `.prev2`) sowie einen Dump
(Strg+Umschalt+F6) schicken.
