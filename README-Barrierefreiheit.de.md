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
als **Himmelsrichtungen** (Norden, Nordosten, Osten …; Norden ist oben auf der Weltkarte). Wohin die Kamera blickt,
sagt Pos1; nach dem Drehen sagt die Mod die neue Blickrichtung von selbst („Blick nach Nordosten“), sobald die Kamera
kurz still steht. Wer lieber „vorn, links, hinten“ bezogen auf die Kamera hört, stellt in `Sacred2A11y.ini` unter
`[World]` `Directions=camera` ein.

| Taste | Wirkung |
|---|---|
| Pfeil runter / hoch | nächste / vorige Figur in der Nähe (die nächste zuerst) |
| Pfeil rechts / links | Gruppe wechseln: Alles, Gegner, Figuren |
| Ende | aktuelle Figur noch einmal, mit neuer Richtung und Entfernung |
| Pos1 | Blickrichtung der Kamera |
| J | Linksklick auf das Ziel: angreifen, ansprechen (gedrückt halten = weiter angreifen) |
| N | Rechtsklick auf das Ziel: die gewählte Kampfkunst |

**Ziel von J und N:** die in der Liste gewählte Figur, solange sie auf dem Bildschirm ist; sonst der nächste Gegner
auf dem Bildschirm (in Reichweite der Liste). Ein neues Ziel wird mit Namen angesagt. Die Mod setzt dafür den
Mauszeiger auf die Figur und klickt, wie ein Sehender es täte. Ohne Ziel sagt J „Kein Ziel“ und tut nichts; N wirkt
dann auf den Helden (für Kampfkünste ohne Ziel, z. B. Stärkungen). In Fenstern des Spiels (Inventar usw.) klicken J
und N dort, wo der Mauszeiger steht. Belegt das Spiel J oder N (Optionen → Tastenbelegung), lässt die Mod die Taste
dem Spiel und sagt das beim Betreten der Welt. K öffnet im Spiel die Kampfkünste, deshalb liegt der Rechtsklick auf N.

Gespräche: Das Spiel nimmt „Ok“ erst an, wenn die gesprochene Zeile zu Ende ist.

## In der Spielwelt: Führung zum Ziel

| Taste | Wirkung |
|---|---|
| Enter (in der Umgebungsliste) | die gewählte Figur wird Ziel (läuft sie weiter, folgt das Ziel ihr) |
| Enter (auf der Weltkarte) | die gewählte Markierung wird Ziel |
| Umschalt+Ende | Ziel ansagen: Name, Richtung, Entfernung, bei Umwegen die Weglänge |
| Rücktaste | Ziel löschen |

Ein kurzer Ton führt: Er kommt aus der Richtung, in die der Weg weitergeht (einige Meter voraus auf dem Weg, nicht
in Luftlinie), wird schneller, je kürzer der restliche Weg ist, und klingt tiefer, wenn es nach hinten geht. Den Weg
sucht die Mod im Wegenetz des Spiels; kommt man vom Weg ab, sucht sie neu. Am Ziel: ein Akkord und „Angekommen“.
Laufen muss man selbst (W/S/U/O, A/D drehen die Kamera). Der Ton bezieht sich immer auf die Kamera (links im Ohr =
links auf dem Bildschirm), auch wenn die Ansagen Himmelsrichtungen nennen.

Angesagt wird: Name (so wie das Spiel ihn nennt), „Gegner“ bei Feinden, Himmelsrichtung, Entfernung in Metern, „oben“/„unten“ bei deutlichem Höhenunterschied,
Position in der Liste. Die Liste reicht etwa 30 Meter weit. Noch nicht dabei: Gegenstände am Boden, Türen, Truhen,
Teleporter, Töne.

## Fenster im Spiel

Die Fenster des Spiels (Inventar I, Weltkarte M, Kampfkünste K, Logbuch L, Charakterwerte C) liegen unter einer
gemeinsamen Reiterleiste: Bild hoch / Bild runter wechselt zum vorigen / nächsten Fenster, Escape schließt. F6
wiederholt das aktuelle Element.

### Weltkarte (M)

| Taste | Wirkung |
|---|---|
| Pfeil runter / hoch | nächste / vorige Markierung (die nächste zuerst) |
| Pfeil rechts / links | Gruppe: Alles, Quests, Händler und Lehrer, Reisen, Gegner, Gruppe |
| Pos1 / Ende | nächste Markierung / aktuelle noch einmal |

Angesagt wird, was das Symbol zeigt (z. B. „Hauptquest, Ziel“, „Fragezeichen, Nebenquest“, „Händler“, „Teleporter,
nicht aktiviert“), mit Himmelsrichtung und Entfernung. Namen der Quests
zeigt die Karte nur mit dem Gamepad; sie stehen im Logbuch.

### Inventar (I)

| Taste | Wirkung |
|---|---|
| Tab / Umschalt+Tab | Bereich: Rucksack, Ausrüstung, Filter und Knöpfe |
| Pfeile | im Rucksack Feld für Feld (ein Gegenstand über mehrere Felder ist ein Schritt); in der Ausrüstung Platz für Platz |
| Pos1 / Ende | erstes / letztes Feld |
| Enter oder J | Linksklick: Gegenstand aufnehmen (er hängt dann am Mauszeiger) bzw. ablegen |
| N | Rechtsklick: benutzen, ausrüsten |
| Rücktaste | aufgenommenen Gegenstand an seinen Platz zurücklegen |

Zu jedem Gegenstand liest die Mod den Tooltip des Spiels: Name, Anzahl, Stufe, Werte, Boni, Set, Preis und was die
Maustasten tun („N: Benutzen“). Die Mod bewegt dafür den echten Mauszeiger auf das Feld.

### Kampfkünste (K)

| Taste | Wirkung |
|---|---|
| Pfeil rechts / links | Aspekt (z. B. Kampf, Himmelsmagie, Technik) |
| Pfeil runter / hoch | nächste / vorige Kampfkunst: Name, Stufe oder „nicht erlernt“, Tooltip (Beschreibung, Schaden, Regeneration) |
| Tab / Umschalt+Tab | Modifikationen der Kampfkunst (Stufe, Pfad, Tooltip) |
| Enter oder J / N | Links- / Rechtsklick auf Kampfkunst bzw. Modifikation |

### Logbuch (L)

| Taste | Wirkung |
|---|---|
| Pfeil rechts / links | Quests, Bücher, Statistik |
| Pfeil runter / hoch | Kapitel und Quests (die Quest wird geöffnet und ganz vorgelesen: Titel, Belohnung, Geschichte, Ziele mit Stand); Bücher; Charakterwerte und Erfolge |
| Enter | Eintrag öffnen (ein Kapitel zeigt seine Quests) |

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
- `[World] Directions` = compass (Himmelsrichtungen, Standard) | camera (vorn, links, hinten …)
- `[Debug] Log` = 0 | 1 | 2 (2 = ausführlich)

## Bei Problemen

`Sacred2A11y.log` im Spielordner (und die beiden vorigen Logs `.prev`, `.prev2`) sowie einen Dump
(Strg+Umschalt+F6) schicken.
