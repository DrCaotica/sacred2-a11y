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
Anpassung sagt die Mod zu den Zahlen des Spiels einen Farbnamen (Haar, Haut, Trägersklave = der Kobold, der die Spielertruhe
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
| Pfeil rechts / links | Gruppe wechseln: Alles, Gegner, Figuren, Truhen und Gegenstände |
| Ende | aktuelle Figur noch einmal, mit neuer Richtung und Entfernung |
| Pos1 | Blickrichtung der Kamera |
| J | Linksklick auf das Ziel: angreifen, ansprechen, Truhe öffnen (gedrückt halten = weiter angreifen); liegt ein Gegenstand direkt beim Helden, sammelt J ihn auf |
| N | Rechtsklick auf das Ziel: die gewählte Kampfkunst |

**Ziel von J und N:** der in der Liste gewählte Eintrag (Figur, Truhe oder Gegenstand), solange er auf dem Bildschirm
ist; ist nichts gewählt und zeigt das Spiel gerade einen Interaktionshinweis („Aktivieren: Absolvent der
Magierschule“), die Figur, um die es geht; sonst der nächste Gegner auf dem Bildschirm (in Reichweite der Liste); gibt es keinen, die nächste ungeöffnete
Truhe oder der nächste Gegenstand im Umkreis von 10 Metern. So öffnet J die Truhe am Startpunkt gleich nach dem Laden,
ein zweites J sammelt die Beute auf. Gegenstände direkt beim Helden kann man nicht anklicken (der Klick trifft den
Helden); dann drückt J die Aufsammeln-Taste des Spiels (Q), die alles in der Nähe aufhebt. Ein neues Ziel wird mit Namen angesagt. Die Mod setzt dafür den
Mauszeiger auf die Figur und klickt, wie ein Sehender es täte. Liegt eine Truhe oder ein Gegenstand auf der anderen Seite einer Hauswand (man selbst drinnen, das Ziel draußen oder
umgekehrt), klickt J nicht – der Klick träfe die Wand oder die Tür – und sagt „Fass ist draußen, erst aus dem Haus
gehen“. Ohne Ziel sagt J „Kein Ziel“ und tut nichts; N wirkt
dann auf den Helden (für Kampfkünste ohne Ziel, z. B. Buffs). In Fenstern des Spiels (Inventar usw.) klicken J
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
sucht die Mod im Wegenetz des Spiels; kommt man vom Weg ab, sucht sie neu. Hindernisse (Mauern, Felsen, Gebäude aus
dem Navigationsnetz) berücksichtigt sie zweifach: Start und Ziel werden nur an Wegpunkte angeschlossen, die man in
gerader Linie ohne Hindernis erreicht, und liegt zwischen dem Helden und dem Punkt voraus eine Wand, kommt der Ton von
der letzten Ecke des Weges, die man noch frei sieht, er führt also um die Ecke statt durch die Mauer. In Häusern hat
das Wegenetz keine Wegpunkte; steht man in einem Raum (oder liegt das Ziel in einem), sucht die Mod in einem feinen
Raster um die Wände herum den Weg zur Tür hinaus bzw. hinein. Bewegliches
(Figuren, geschlossene Türen) kennt die Mod nicht. Am Ziel: ein Akkord und „Angekommen“.
Laufen muss man selbst (W/S/U/O, A/D drehen die Kamera). Der Ton bezieht sich immer auf die Kamera (links im Ohr =
links auf dem Bildschirm), auch wenn die Ansagen Himmelsrichtungen nennen.

Angesagt wird: Name (so wie das Spiel ihn nennt), „Gegner“ bei Feinden, Himmelsrichtung, Entfernung in Metern, „oben“/„unten“ bei deutlichem Höhenunterschied,
Position in der Liste. Die Liste reicht 30 Meter weit und darüber hinaus so weit, wie der Bildschirm zeigt (also alles, was man hört), und nennt nur, was auf der eigenen Ebene ist (in einer
Höhle nur die Höhle). In der Gruppe „Truhen und Gegenstände“ (und unter „Alles“) stehen Behälter, die sich öffnen lassen und noch zu sind (Truhe, Fass, Kiste, Sarg, Sarkophag, Korb, Krug; reine Deko-Truhen und -Fässer nicht),
und die Gegenstände am Boden. Noch nicht in der Liste: Türen, Teleporter.

**Häuser:** Betritt man ein Gebäude, sagt die Mod „Haus betreten“ (bzw. „Kirche betreten“, „Gebäude betreten“),
beim Hinausgehen „Haus verlassen“, jeweils nach einer Sekunde, damit es in der Tür nicht flattert.

**Gebiete:** Nach dem Laden und beim Betreten einer neuen Region sagt die Mod sie an („Region: Tyr Lysia“, „Region:
Artamark“), sobald man 1,5 Sekunden darin ist. Kleinere Orte („Kloster des Lichts“, „Brigantenlager“) blendet das
Spiel selbst ein; die Mod liest diese Meldung vor (Strg+F6 wiederholt die letzte Meldung).

Geht es in eine Höhle hinab oder wieder hinauf, sagt die Mod „Untergrund, Ebene 1“ bzw. „Oberfläche“. Die Führung zum
Ziel sucht dann den Weg auf dieser Ebene.

## In der Spielwelt: Klänge

Was auf dem Bildschirm ist (die Sicht des Spielers, auf der eigenen Ebene), klingt von seinem Ort: links/rechts wie
auf dem Bildschirm, tiefer, wenn es unterhalb des Helden liegt (hinter ihm), leiser und seltener, je weiter weg.

| Klang | Wofür |
|---|---|
| `NPC.wav` | Figuren, mit denen man sprechen kann (Aufgaben-Figuren, der Trägersklave), und Pferde. Tiere bleiben still. |
| `NPC-Quest.wav` | Figuren, die **jetzt** eine Quest für dich haben (im Spiel „!“) oder bei denen du eine erledigte Quest abgeben kannst („?“); die Mod fragt dafür den Quest-Zustand des Spiels ab |
| `Enemy.wav` | Gegner |
| `Chest.wav` | Truhen und Fässer, die noch nicht geöffnet sind |
| `Door.wav` | Türen (von Häusern, Türmen), die man anklicken kann |
| `Gold.wav`, `Potion_loop.wav` | Gold und Tränke am Boden (Dauerklang) |
| `Item_Loop_Normal/Magic/Rare/Legendary.wav` | andere Gegenstände am Boden, nach Seltenheit (Legendär = Unikate, Sets, Legendäres) |

Beim Aufheben sagt die Mod, was es war („Aufgehoben: Wurfsterne“). **Umschalt+V** schaltet alle diese Klänge ein und
aus (`[Sound] WorldSounds`).

**Trägersklave:** X ruft ihn (Taste des Spiels). Die Mod sagt „Trägersklave da“ mit Richtung und Entfernung und setzt
ihn in der Umgebungsliste als Ziel: J klickt ihn an und öffnet die Spielertruhe. Die Truhe liest die Mod wie den
Rucksack (Raster, Tooltips; Reiter oben: Inventar / Kiste). Ist die Truhe auf- und zugemacht, geht er wieder
(„Trägersklave fort“).

**Interaktionshinweis:** Steht der Held nah genug an etwas, das man benutzen kann, blendet das Spiel einen Hinweis
ein (Gamepad: „Kreuz / R1: Öffnen“). Die Mod sagt ihn an, mit dem, was dem Helden am nächsten ist: „Öffnen: Truhe“,
„Sprechen: Händler“. Bei Dingen, die die Mod nicht kennt (z. B. Brunnen), nur das Wort („Benutzen“).

**Zwischensequenzen:** Während Intro, Zwischensequenzen, Überblendungen und Ladebildschirm schweigen alle Klänge der
Mod (Figuren, Gegenstände, Wände, Leitton, Bereit-Akkord). Die Mod erkennt das an den schwarzen Balken, der
Überblendung oder daran, dass das Spiel seine Leiste und das Heldenporträt ausblendet, ohne dass ein Fenster offen ist.

**Kampfkünste und Göttliche Gabe:** Ist eine Kampfkunst auf einem Schnellplatz oder die Göttliche Gabe wieder bereit,
klingt ein Akkord und die Mod sagt „Schlaghagel bereit“. **B** sagt zuerst die Gesundheit, dann den Stand aller:
„Gesundheit 120 von 186, 65 Prozent. Lädt: Göttliche Gabe 258 Sekunden. Bereit: Schlaghagel“ (die Sekunden schätzt
die Mod aus dem Abklingbalken des Spiels). Hat der Held einen Schild, folgt „Schild 40 Prozent“.

**Buffs** (Kampfkünste auf den Buff-Plätzen, z. B. Kampfhaltung) sind in Sacred 2 dauerhaft: Die Taste des
Buff-Platzes (6–8) schaltet den Buff an oder aus, er läuft nicht ab. Solange er an ist, verbessert er den Helden, macht
aber die Regenerationszeit der anderen Kampfkünste länger (Schlaghagel: 2,3 Sekunden ohne, 3,2 Sekunden mit
Kampfhaltung). Die Mod sagt beim Umschalten „Kampfhaltung an“ bzw. „Kampfhaltung aus“, und B nennt den Stand: „Buff an:
Kampfhaltung“. Mana oder eine
ähnliche Kraft gibt es in Sacred 2 bei keiner Klasse: Kampfkünste brauchen nur ihre Regenerationszeit.

**Kampfkunst wählen:** Die Tasten 1–5 des Spiels wählen die Kampfkunst des Platzes (gewirkt wird sie mit dem
Rechtsklick, N). Die Mod sagt den Wechsel an: „Kampfkunst 2: Schlaghagel“ bzw. „Kampfkunst 2: leer“.

## In der Spielwelt: Wände

Wände und Hindernisse in etwa 2,5 Metern Umkreis (in Häusern nur etwa 1 Meter, sonst rauscht es dort von überall) klingen als leiser Wind (`Wall.wav`) aus ihrer Richtung, bezogen auf
die Kamera wie der Leitton: lauter, je näher, hinter einem eine Oktave tiefer. Wo eine Lücke ist, wird es still. Die
Hindernisse stammen aus dem Navigationsnetz des Spiels. **V** schaltet die Wände ein und aus.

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
| Enter | Markierung wird Ziel der Führung |
| Umschalt+Enter | Symbol anklicken: auf einem aktiven Teleporter dorthin teleportieren |

Angesagt wird, was das Symbol zeigt (z. B. „Hauptquest, Ziel“, „Fragezeichen, Nebenquest“, „Händler“, „Teleporter,
nicht aktiviert“), mit Himmelsrichtung und Entfernung. Bei Quest-Symbolen folgt der Name der Quest, wenn das Symbol im
sichtbaren Kartenausschnitt liegt (die Mod fährt dafür mit der Maus darüber; weiter entfernte nennt sie ohne Namen).

### Inventar (I)

| Taste | Wirkung |
|---|---|
| Tab / Umschalt+Tab | Bereich: Rucksack, Ausrüstung, Filter und Knöpfe |
| Pfeile | im Rucksack Feld für Feld (ein Gegenstand über mehrere Felder ist ein Schritt); in der Ausrüstung Platz für Platz |
| Pos1 / Ende | erstes / letztes Feld |
| Enter oder J | Linksklick: Gegenstand aufnehmen (er hängt dann am Mauszeiger) bzw. ablegen |
| N | Rechtsklick: benutzen, ausrüsten |
| Rücktaste | aufgenommenen Gegenstand an seinen Platz zurücklegen |

In der Ausrüstung stehen am Ende die Waffenplätze 1–5 („Waffenplatz 2, Taste F2, aktiv, Aufspießer …“; gesperrte
Plätze werden genannt). Ein aufgenommener Gegenstand lässt sich dort mit Enter ablegen.

**Waffenwechsel:** Wechselt man die Waffe (F1–F5 oder die Wechseltaste des Spiels), sagt die Mod „Waffe 2:
Aufspießer“. Sie fährt dafür kurz mit der Maus über den Waffenplatz und setzt sie danach zurück.

Zu jedem Gegenstand liest die Mod den Tooltip des Spiels: Name, Anzahl, Stufe, Werte, Boni, Set, Preis und was die
Maustasten tun („N: Benutzen“). Die Mod bewegt dafür den echten Mauszeiger auf das Feld.

### Händler

Beim Händler sind Rucksack und Ware des Händlers gleichzeitig offen. Tab wechselt zwischen Rucksack, Ausrüstung,
„Händler, Ware“ und „Filter und Knöpfe“ (Reiter Inventar / Kaufen, Filter, „Auf Wiedersehen.“). Beim Öffnen sagt die
Mod, wie viele Gegenstände Rucksack und Händler haben. Die Ware liest sie wie den Rucksack (Feld für Feld, Tooltip mit
Preis); jeder Bereich merkt sich sein Feld.

| Taste | Wirkung |
|---|---|
| Strg+Enter oder Strg+J (im Rucksack) | Schnellverkauf: verkauft den Gegenstand sofort (Strg+Linksklick des Spiels) |
| Enter, Tab zum Händler, Enter | Gegenstand aufnehmen und beim Händler ablegen (verkaufen) |
| Enter (in der Ware) | Gegenstand des Händlers auswählen; die Mod sagt „Ausgewählt: …, Kaufen für N Gold“ |
| Leertaste (in der Ware) | den ausgewählten Gegenstand kaufen (Knopf „Kaufen“) |

Nach jedem Verkauf oder Kauf sagt die Mod, was es war und was sich am Gold geändert hat: „Verkauft: Entsetzen,
12 Gold, jetzt 173 Gold“. Achtung: Beim Schließen des Händlers speichert das Spiel von selbst. Die Spielertruhe (des
Trägersklaven) funktioniert genauso: „Spielertruhe“ ist dann der zweite Bereich. Schmied, Pferdehändler und
Runentausch liest zurzeit das allgemeine Menü (Schaltflächen der Reihe nach).

Hinweis: Umschalt+Tab öffnet auch das Steam-Overlay, wenn es in Steam eingeschaltet ist (Steam → Einstellungen →
Im Spiel). Ist es offen, schließt ein weiteres Umschalt+Tab es wieder.

### Kampfkünste (K)

| Taste | Wirkung |
|---|---|
| Pfeil rechts / links | Aspekt (z. B. Kampf, Himmelsmagie, Technik) |
| Pfeil runter / hoch | nächste / vorige Kampfkunst: Name, Stufe oder „nicht erlernt“, Tooltip (Beschreibung, Schaden, Regeneration) |
| Tab / Umschalt+Tab | Modifikationen der Kampfkunst (Stufe, Pfad, Tooltip) |
| Enter oder J / N | Links- / Rechtsklick auf Kampfkunst bzw. Modifikation |

**Kampfkunst auf einen Schnellplatz legen** (wie einen Gegenstand): Enter auf der Kunst nimmt sie auf („Aufgenommen:
Schlaghagel“). Mit Pfeil rechts zur Seite „Schnellplätze“, mit Pfeil runter zum Platz; Plätze, die die Kunst nehmen,
heißen „passt“ (Angriffe auf die Schnellplätze 1–5, Stärkungen auf die Buff-Plätze). Enter legt sie ab. Ein Enter auf
das Symbol der Kunst in der Liste verwirft eine aufgenommene Kunst. Die Ziffern 1 und 3 blättern in den Fenstern des
Spiels zum vorigen / nächsten Reiter, deshalb belegt die Mod hier keine Zifferntasten.

**Modifikationen:** Jeder Aspekt hat zwei Fertigkeiten. Fertigkeitspunkte darin bringen dem Aspekt nach und nach
Modifikationspunkte (neben dem Aspekt angesagt, z. B. „Aspekt Kampf, 0 von 3“). Mit einem Punkt schaltet man bei einer
Kampfkunst eine Modifikation frei, die ihre Wirkung verändert (z. B. mehr Schaden, Gift, Flächenwirkung). Jede
Kampfkunst hat drei Paare (Stufe 1–3, oberer und unterer Pfad); aus jedem Paar wählt man eine, die andere ist danach
gesperrt. Tab geht durch die Modifikationen, Enter wählt die gewählte.

Nach den drei Aspekten kommen mit Pfeil rechts zwei weitere Seiten:

- **Kombos**: Kombo 1 bis 4 mit Tooltip. Enter öffnet eine Kombo zum Bearbeiten; ihre Plätze stehen dann vorn in der
  Liste („Combo I, Platz 1, leer“, „gesperrt“).
- **Schnellplätze**: die fünf Plätze für Kampfkünste (Tasten 1–5) und die drei Buff-Plätze (Tasten 6–8), mit
  dem, was darauf liegt, oder „leer“ / „gesperrt“.

Eine Kampfkunst auf einen Platz legen: auf der Kampfkunst Enter (sie hängt am Zeiger: „Aufgenommen: Schlaghagel“),
mit Pfeil rechts zu „Schnellplätze“ oder „Kombos“, den Platz wählen (passende Plätze sagen „passt“), Enter („Abgelegt“).
Kombos verlangen im Spiel erst die passende Fertigkeit; beim Testhelden nahm die Kombo noch nichts an.

### Charakterwerte (C)

| Taste | Wirkung |
|---|---|
| Pfeil rechts / links | Reiter: Attribute, Fertigkeiten |
| Pfeil runter / hoch | nächste / vorige Zeile |
| Tab / Umschalt+Tab | nächste / vorige Gruppe |
| Pos1 / Ende | erste / letzte Zeile |
| Enter | Linksklick: Attributpunkt verteilen, Fertigkeit lernen |

Attribute: zu verteilende Punkte, die sechs Attribute mit Wert und Tooltip („steigerbar“, solange Punkte übrig sind),
dann Schaden und Rüstung (nach Art: Physisch, Feuer, Eis, Magie, Gift), Regenerationsbelastung, Charakterstatistik
und der letzte Gegner. Fertigkeiten: zu verteilende Punkte, die erlernten Plätze („Gesperrt, ab Stufe 2“) und die
Fertigkeiten je Gruppe, jede mit ihrem Tooltip (Name, Stufe, Wirkung).

### Logbuch (L)

| Taste | Wirkung |
|---|---|
| Pfeil rechts / links | Quests, Bücher, Statistik |
| Pfeil runter / hoch | Kapitel und Quests (die Quest wird geöffnet und ganz vorgelesen: Titel, Belohnung, Geschichte, Ziele mit Stand); Bücher; Charakterwerte und Erfolge |
| Enter | Eintrag öffnen (ein Kapitel zeigt seine Quests); auf einer Quest zusätzlich: die Führung verfolgt sie |

Enter auf einer Quest macht ihr Ziel zum Ziel der Führung („Ziel gesetzt: Ende einer Reise – Beginn einer Reise:
Wache der Inquisition“). Die Mod nimmt dafür, was die Questdaten des Spiels nennen, in dieser Reihenfolge: eine
lebende Figur der Quest (zu besiegen, zu retten, die etwas fallen lässt; die nächste, sie wird verfolgt, wenn sie
läuft), einen Questgegenstand, einen Ort, den man erreichen soll, sonst die Figur, bei der man abgibt, oder den
Questgeber.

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
- `[World] WallSounds` = 1 | 0: Wände hörbar (V schaltet um); `[World] WallVolume` = 0–100 (Standard 60)
- `[Sound] Volume` = 0–100: alle Klänge der Mod (Standard 80)
- `[Sound] WorldSounds` = 1 | 0: Figuren, Gegner, Truhen, Gegenstände hörbar (Umschalt+V schaltet um)
- `[Debug] Log` = 0 | 1 | 2 (2 = ausführlich)

## Bei Problemen

`Sacred2A11y.log` im Spielordner (und die beiden vorigen Logs `.prev`, `.prev2`) sowie einen Dump
(Strg+Umschalt+F6) schicken.
