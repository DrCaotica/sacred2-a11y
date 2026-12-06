# Sacred 2 Remaster: Barrierefreiheits-Mod (Stand: Menüs, erste Schritte in der Spielwelt)

Die Mod macht Sacred 2 Remaster mit einem Screenreader (NVDA) oder mit den Windows-Stimmen spielbar. Dieser Stand
umfasst **alle Menüs**: Hauptmenü, Charakterauswahl, Charaktererstellung, Optionen mit Tastenbelegung, Videos,
Mitwirkende, Rückfragen und das Spielmenü (Escape im Spiel). Die Navigation in der Spielwelt folgt.

## Installation

In den Spielordner (`...\steamapps\common\Sacred 2 Remaster`) kommen:

- `dinput8.dll` (die Mod)
- `nvdaControllerClient.dll` (64 Bit, von NV Access)
- der Ordner `Sacred2A11y` (Klänge, diese Anleitung, die englische Anleitung `Guide.en.md`, NVDA-Lizenz)

Am einfachsten: das Zip `Sacred2A11y-Mod.zip` in den Spielordner entpacken (Steam: Rechtsklick auf das Spiel,
Verwalten, Lokale Dateien durchsuchen).

Beim ersten Start legt die Mod `Sacred2A11y.ini` an. Läuft NVDA, spricht die Mod über NVDA, sonst über die
Windows-Stimmen.

Entfernen: `dinput8.dll` löschen.

## Sprache

Die Mod spricht Deutsch, Englisch, Französisch, Spanisch, Italienisch, Russisch, Polnisch und Ungarisch. Sie folgt
der Sprache, die in Steam für das Spiel eingestellt ist (Eigenschaften des Spiels, Sprache). Für Russisch, Polnisch
und Ungarisch zeigt das Spiel selbst englische Texte (eine Übersetzung des Spiels gibt es dafür nicht): Namen von
Gegenständen, Orten und Figuren aus dem Spiel sind dann englisch, die eigenen Worte der Mod in der gewählten
Sprache. `[Speech] Language` in der ini legt die Sprache fest (auto = wie das Spiel). Mit den Windows-Stimmen (NVDA
läuft nicht) nimmt die Mod eine Windows-Stimme der Sprache, wenn eine installiert ist.

## Updates

Bei jedem Start fragt die Mod bei GitHub (github.com/DrCaotica/sacred2-a11y, Releases) nach, ob es eine neuere
Version gibt; sonst wird nichts gesendet. Gibt es eine, erscheint beim Start über dem Hauptmenü ein Windows-Fenster
(der Screenreader liest es; das Spiel wartet so lange): **Installieren**, **Neuerungen anzeigen**, **Später** und das Kontrollkästchen „Diese Version
nicht mehr anbieten“. „Neuerungen anzeigen“ öffnet ein Textfeld mit den Neuerungen aller neueren Versionen (mit den
Pfeiltasten lesen) und den Knöpfen Installieren und Zurück.

Installieren lädt das Paket, prüft seine SHA-256-Prüfsumme, ersetzt die Dateien der Mod und startet das Spiel über
Steam neu; danach sagt die Mod „Mod aktualisiert auf Version …“. Einstellungen (`Sacred2A11y.ini`), die gelernten
Namen von Waffen und Fertigkeiten und die Logs bleiben; die ersetzten Dateien liegen in
`Sacred2A11y\update\backup-<alte Version>`. Ohne Internet startet das Spiel einfach. Kommt die Antwort spät
(langsames Netz), erscheint das Fenster, sobald sie da ist, aber nie mitten in einem laufenden Spiel, sondern erst
wieder im Hauptmenü. `[Update] Check=0` schaltet die Abfrage ab.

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

## Menü Barrierefreiheit (Klänge der Mod)

In den Optionen des Spiels (Hauptmenü → Optionen und im Spiel Escape → Optionen) steht unter Grafik, Gameplay, Sound
und Steuerung ein fünfter Punkt **„Barrierefreiheit“**. Mit Tab zu den Kategorien wechseln, „Barrierefreiheit“
wählen und Enter drücken; die Mod springt dann gleich auf die erste Zeile. Dort stellt man alle Klänge der Mod ein:

- **Alle Klänge der Mod:** an / aus (alle zusammen; die Einzelschalter bleiben dabei erhalten).
- **Gesamtlautstärke der Mod:** 0 bis 100 % in Zehnerschritten; zur Probe klingt der Ankunfts-Akkord.
- Für **jeden Klang** zwei Zeilen: „Truhen und Behälter: an“ und „Truhen und Behälter, Lautstärke: 100 %“
  (0 bis 200 %). Die Klänge sind in Gruppen geordnet: Gegner, Figuren und Orte, Gegenstände am Boden, Führung, Kampf.

Pfeil links / rechts ändert den Wert, beim Lautstärke-Ändern und Einschalten ist der Klang gleich zu hören. Das
**Glossar** steckt in den Zeilen: Auf der An/Aus-Zeile eines Klangs sagt die Mod, was er bedeutet, und **Enter**
(auf beiden Zeilen) spielt ihn einmal vor, auch wenn er ausgeschaltet ist. Die Einstellungen gelten sofort und
stehen in der ini (`[A11y.Volumes]`); „Änderungen übernehmen“ ist dafür nicht nötig. Der Leitton und der
Ankunfts-Akkord folgen jetzt ebenfalls der Gesamtlautstärke (bei 80 % klingen sie wie bisher). **V** schaltet die
Wände wie bisher und ist derselbe Schalter wie „Wände“ im Menü. **Umschalt+V** schaltet weiterhin alle Klänge der
Umgebung vorübergehend ab (bis zum Neustart).

**Optionen am Gamepad:** Das Spiel selbst lässt sich in den Optionen am Gamepad nicht bedienen; die Mod übernimmt
dort Steuerkreuz, Kreuz, Kreis und L1/R1 (L2/R2 gehen auch). Steuerkreuz hoch / runter geht von Zeile zu Zeile (auch
zu „Einstellungen zurücksetzen“ und „Änderungen übernehmen“ am Ende der Liste), links / rechts ändert den Wert,
**Kreuz** wirkt wie Enter (schaltet weiter, drückt Knöpfe, spielt in „Barrierefreiheit“ den Klang vor), **L1 / R1**
wechseln die Kategorie (Grafik, Gameplay, Sound, Steuerung, Barrierefreiheit), **Kreis** schließt die Optionen.
Änderungen des Spiels gelten erst nach „Änderungen übernehmen“ (Kreuz darauf); Tasten belegt man mit der Tastatur.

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
| J | wie Kreuz am Gamepad: benutzt, was das Spiel vor dem Helden anbietet (ansprechen, Händler, Tür, Truhe), sonst Angriff; gedrückt halten = weiter angreifen |
| Umschalt+J | zum in der Liste gewählten Eintrag laufen und ihn benutzen oder angreifen, auch wenn er 25 Meter entfernt ist |
| N | Rechtsklick auf das Ziel: die gewählte Kampfkunst |
| Q | Aufsammeln (Taste des Spiels): hebt auf, was beim Helden am Boden liegt |

**J wirkt genau wie Kreuz am Gamepad.** Die Mod lässt das Spiel dafür seinen eigenen Code für Kreuz ausführen; das
Spiel wählt selbst, worauf J wirkt, und die Mod bewegt keinen Mauszeiger.

- **Benutzen:** Steht etwas Benutzbares nah vor dem Helden, zeigt das Spiel seinen Hinweis, und die Mod sagt ihn mit
  dem Namen an: „Reden: Wache der Inquisition“, „Händler: Händler“, „Öffnen: Korb“, „Öffnen: Tür“, „Aktivieren:
  Seelenstein“. J tut genau das. Danach sagt die Mod noch einmal, an wen der Befehl ging.
- **Angreifen:** Ist ein Gegner in Reichweite, greift J ihn an – das Spiel wählt den Gegner, die Mod sagt seinen
  Namen. Ein kurzer Druck ist ein Schlag; bei gehaltenem J kämpft der Held weiter und wechselt von selbst zum
  nächsten Gegner, wenn einer besiegt ist. Gegner gehen dem Benutzen vor.
- **Nichts da:** Ohne Hinweis und ohne Gegner schlägt der Held in Blickrichtung ins Leere.
- **Vor dem Helden** heißt: in der Richtung, in die er zuletzt gelaufen ist. Sagt die Liste „hier“, aber es kommt
  kein Hinweis, hilft ein kleiner Schritt auf das Ziel zu. Der Hinweis kann auch wieder verschwinden, wenn sich die
  Figur wegbewegt; dann schlägt J ins Leere.
- **Solange J gehalten ist, wirken die Lauftasten nicht** (wie bei gehaltenem Kreuz). Nach dem Loslassen laufen sie
  sofort wieder.
- **Gegenstände am Boden** hebt Q auf, nicht J: Auch am Gamepad hebt Kreuz nicht auf, was direkt beim Helden liegt
  (dort ist es R1).
- Manche Figuren haben nichts zu sagen (Begleiter, Bürger; „Händler Ryean“ bei Thylysium ist ein Gesprächspartner
  ohne Laden). Dann läuft der Held hin, und es geschieht weiter nichts – am Gamepad ebenso.

In `Sacred2A11y.ini` unter `[World]`: `CrossKey=1` (wie beschrieben; `0` = J allein ist wieder der frühere Weg von
Umschalt+J), `CrossHint=1` (der Hinweis erscheint auf der Tastatur wie am Gamepad; `0` = er gilt dem, worauf der
Mauszeiger steht). Nach einem Spiel-Update kann es sein, dass die Mod den Code des Spiels nicht wiederfindet; dann
steht das im Log („CrossKey: … not found“), und J ist von selbst wieder der frühere Weg.

**Umschalt+J: zum Listeneintrag.** Bei Gegnern, bei Figuren, mit denen man spricht, und bei Truhen, Fässern und
Krügen sagt Umschalt+J dem Helden direkt, was er tun soll: Er läuft selbst hin (auch um Hindernisse und durch Türen)
und greift an, spricht die Figur an bzw. öffnet den Behälter. Das Ziel muss dafür nicht auf dem Bildschirm sein, und
der Mauszeiger spielt keine Rolle. Ein kurzer Druck ist ein Schlag, gehalten kämpft der Held weiter, bis der Gegner
besiegt ist. **Danach nicht selbst loslaufen:** Eigene Bewegung (W, S, U, O) bricht den Befehl ab; steht man dann beim
Ziel, genügt J. Im Spiel geprüft bis 30 Meter; bei 47 Metern reagierte der Held nicht mehr. Bleibt er bei einer Figur
oder einem Behälter stehen, sagt die Mod nach etwa einer Sekunde „… zu weit entfernt oder kein Weg dorthin“.
Gegenstände am Boden klickt Umschalt+J mit der Maus an, solange sie auf dem Bildschirm sind; liegt etwas direkt beim
Helden, drückt es die Aufsammeln-Taste des Spiels. `DirectOrders=1` (wie beschrieben), `2` (auch Gegenstände immer
direkt, zum Ausprobieren), `0` (immer ein Mausklick, wie ganz früher).

**Ziel von Umschalt+J und N:** der in der Liste gewählte Eintrag (Figur, Truhe oder Gegenstand); ist nichts gewählt
und zeigt das Spiel gerade einen Interaktionshinweis, die Figur, der er gilt; sonst der nächste Gegner (in Reichweite
der Liste); gibt es keinen, die nächste ungeöffnete Truhe oder der nächste Gegenstand im Umkreis von 10 Metern. Ein
neues Ziel wird mit Namen angesagt. N setzt dafür den Mauszeiger auf die Figur und klickt, wie ein Sehender es täte
(das Ziel muss dazu auf dem Bildschirm sein). Liegt ein Gegenstand auf der anderen Seite einer Hauswand (man selbst
drinnen, das Ziel draußen oder umgekehrt; für Truhen gilt das nicht, zu ihnen läuft der Held selbst durch die Tür),
klickt die Mod nicht – der Klick träfe die Wand oder die Tür – und sagt „Fass ist draußen, erst aus dem Haus gehen“.
Ohne Ziel sagt Umschalt+J „Kein Ziel“ und tut nichts; N wirkt dann auf den Helden (für Kampfkünste ohne Ziel, z. B.
Buffs). In Fenstern des Spiels (Inventar usw.) klicken J und N dort, wo der Mauszeiger steht. Belegt das Spiel J oder
N (Optionen → Tastenbelegung), lässt die Mod die Taste dem Spiel und sagt das beim Betreten der Welt. K öffnet im
Spiel die Kampfkünste, deshalb liegt der Rechtsklick auf N.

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
sucht die Mod so:

- **Ziele bis 30 Meter:** direkt vom Helden aus in einem feinen Raster (0,6 m) um die Hindernisse des
  Navigationsnetzes herum (Mauern, Zäune, Felsen, Möbel), mit etwas Abstand zu Wänden und Ecken. Eine Truhe, ein Krug
  oder ein Sarkophag ist selbst ein Hindernis; das zählt nicht als Wand davor. So geht es zu einer Truhe vier Meter
  weiter geradewegs hin und nicht erst zu einem Wegpunkt des Spiels zurück.
- **Weitere Ziele:** durch das Wegenetz des Spiels (Wegpunkte im Abstand von etwa fünf Metern). Die Mod steigt dort
  ein und aus, wo der Weg insgesamt am kürzesten wird (nicht einfach am nächsten Wegpunkt, der oft hinter einem
  liegt), und begradigt Anfang und Ende. In Häusern hat das Wegenetz keine Wegpunkte; steht man in einem Raum (oder
  liegt das Ziel in einem), führt das feine Raster zur Tür hinaus bzw. hinein.
- Kommt man mehr als acht Meter vom Weg ab oder gerät man auf die falsche Seite einer Mauer (die nächste Ecke des
  Weges ist nicht mehr in gerader Linie frei), sucht die Mod von dort neu. Liegt zwischen dem Helden und dem Punkt
  voraus eine Wand, kommt der Ton von der letzten Ecke des Weges, die man noch frei sieht, er führt also um die Ecke
  statt durch die Mauer.
- **Nicht erreichbar:** Steht das Ziel so, dass kein Weg ganz hinführt (auf einem Podest, hinter einem Zaun ohne
  Durchgang in der Nähe), endet der Weg an der nächsten erreichbaren Stelle. Dort heißt es „Näher geht es nicht:
  Truhe, Norden, 4 Meter“, statt dass der Ton im Kreis führt.
- Umschalt+Ende nennt bei einem Umweg auch, wohin es zuerst geht („Weg 60 Meter, zuerst Nordwesten“).

**Stockwerke:** Steht das Ziel ein Stockwerk höher oder tiefer (eine Figur im Obergeschoss eines Hauses, auf einem
Wehrgang, auf einer Brücke), führt die Mod über die Treppe: Der Weg geht dann durch das Wegenetz des Spiels, das die
Treppen kennt, und die Mod sagt es an („Das Ziel liegt weiter oben, der Weg führt hinauf: 30 Meter, zuerst
Südosten“). „Angekommen“ gibt es erst oben beim Ziel, nicht mehr darunter. Umschalt+Ende nennt den Höhenunterschied
(„Ziel: Ortsvorsteher Throdeth, hier, 5 Meter höher, Weg 30 Meter, zuerst Südosten“). Ein Quest-Symbol der Weltkarte
als Ziel führt zu der Figur, für die es steht, mit ihrer Höhe. Beispiel: Ortsvorsteher Throdeth in Schlehenfurt steht
im Obergeschoss seines Hauses; die Treppe beginnt im Erdgeschoss an der Nordwand.

**Höhlen:** Liegt ein Ziel unter der Erde (oder man selbst steht in einer Höhle und das Ziel draußen), führt die Mod
zuerst zum Eingang bzw. Ausgang und sagt das an („Das Ziel liegt unter der Erde. Zuerst zum Eingang: Süden, 65 Meter,
dort hineingehen“). Am Eingang gibt es kein „Angekommen“; man geht hinein, und drinnen führt der Ton weiter zum Ziel.
Umschalt+Ende nennt das Ziel und den Eingang. Die Eingänge stammen aus den Spieldaten.

Bewegliches (Figuren, geschlossene Türen) kennt die Mod nicht. Am Ziel: ein Akkord und „Angekommen“.
Laufen muss man selbst (W/S/U/O, A/D drehen die Kamera). Der Ton bezieht sich immer auf die Kamera (links im Ohr =
links auf dem Bildschirm), auch wenn die Ansagen Himmelsrichtungen nennen.

Angesagt wird: Name (so wie das Spiel ihn nennt), „Gegner“ bei Feinden, „in Reichweite“, wenn die angelegte Fernwaffe ihn erreicht, Himmelsrichtung, Entfernung in Metern, bei deutlichem Höhenunterschied (ab 3 Metern) „5 Meter höher“ bzw. „4 Meter tiefer“ (jemand im Stockwerk über einem heißt also „hier, 5 Meter höher“),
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

## In der Spielwelt: Erkundung von Höhlen

Viele Höhlen und Gewölbe gehören zu keiner Quest. Der Erkundungsguide führt einmal durch die ganze Höhle, solange
kein eigenes Ziel gesetzt ist.

| Taste | Wirkung |
|---|---|
| Umschalt+G | Erkundung ein und aus; eine pausierte Erkundung geht weiter |
| Rücktaste (ohne eigenes Ziel) | Erkundung pausieren |
| Umschalt+Ende (ohne eigenes Ziel) | Stand ansagen: Prozent, nächster Ausgang, Boss |

Am Gamepad: R3 + Steuerkreuz links schaltet ein und aus, R3 + Dreieck pausiert, R3 + Kreis sagt den Stand.
G allein bleibt die Göttliche Gabe; bei Umschalt+G bekommt das Spiel die Taste G nicht.

- **Beim Betreten** sagt die Mod, was sie über die Höhle weiß: „Erkundung: Höhle, 2 Ausgänge, 2 Ebenen“. Beim
  Wiederbetreten: „Erkundung: 60 Prozent erkundet“ oder „Höhle schon erkundet“ (dann führt sie nicht mehr).
- **Der Rundgang:** Der Leitton führt von Punkt zu Punkt des Wegenetzes der Höhle, immer zum nächsten, den man noch
  nicht gesehen hat. Was weit vom Ende des Rundgangs liegt, kommt zuerst. Gesehen ist ein Punkt, wenn man auf sechs
  Meter herankommt und keine Wand dazwischen liegt. Zwischen den Punkten wird nichts angesagt; der Ton kommt hier
  gleichmäßig etwa alle 0,6 Sekunden statt schneller und langsamer. Ein kurzer Ton (`Nav2.wav`) heißt: dieser Abzweig
  ist fertig, es geht ein Stück zurück.
- **Mehrere Ebenen:** Ist eine Ebene fertig, heißt es „Diese Ebene ist erkundet. Weiter zur nächsten Ebene“, und der
  Ton führt zum Durchgang; dort hineingehen.
- **Boss:** Zeigt das Spiel in der Höhle einen Boss, bleibt seine Umgebung bis zuletzt übrig. Dann heißt es „Alles
  erkundet. Jetzt zum Boss: Name“, und der Ton führt zu ihm. Kommt man ihm vorher nahe: „Boss in der Nähe: Name,
  Richtung“. Champions und Elite-Gegner zählen nicht als Boss.
- **Ende ohne Boss:** „Alles erkundet. Zurück zum Ausgang, 80 Meter“. Hat die Höhle mehrere Ausgänge, führt die Mod
  zu einem anderen als dem, durch den man hereinkam („Zum zweiten Ausgang“), und zwar zum nächstgelegenen; liegt er
  auf einer anderen Ebene, sagt sie das dazu. Ausgänge, die oben keine 30 Meter auseinander herauskommen, zählen als
  einer. Kennt die Mod keinen Ausgang aus den Spieldaten, führt sie zu der Stelle zurück, an der man hereinkam.
- **Eigenes Ziel:** Setzt man ein Ziel (Quest, Umgebungsliste, Karte), schweigt die Erkundung und zählt nur mit, was
  man sieht. Nach dem Löschen des Ziels (Rücktaste): „Erkundung geht weiter“.
- **Nicht erreichbar:** Führt zu einem Punkt kein Weg, lässt die Mod ihn aus und sagt einmal je Höhle „Ein Teil ist
  nicht erreichbar, übersprungen“. Beim nächsten Betreten der Höhle versucht sie es dort noch einmal.
- Der Stand jeder Höhle gilt, bis das Spiel beendet wird. Mitgezählt wird auch, wenn die Erkundung aus ist.

Grenzen: Türen in Gewölben muss man selbst öffnen (das Spiel sagt „Öffnen: Tür“; Kreuz bzw. J). Fässer, Kisten und
anderes, das im Weg steht, kennt die Wegsuche nicht; bleibt man daran hängen, einen Schritt zur Seite gehen. An den
Durchgängen selbst (Ausgänge, Treppen zu anderen Ebenen) führt der Rundgang vorbei, damit man die Höhle nicht
ungewollt verlässt. Startwert: `[World] ExploreGuide` in der ini.

## In der Spielwelt: Klänge

Was auf dem Bildschirm ist (die Sicht des Spielers, auf der eigenen Ebene), klingt von seinem Ort: links/rechts wie
auf dem Bildschirm, tiefer, wenn es unterhalb des Helden liegt (hinter ihm), leiser und seltener, je weiter weg.

Figuren, mit denen man reden kann (auch die mit Quest), klingen nur, wenn sie etwa auf der Höhe des Helden stehen:
Wer im Stockwerk über oder unter einem steht, schweigt, bis man auf seinem Stockwerk ist (in der Umgebungsliste steht
er weiterhin, mit dem Höhenunterschied). Gegner klingen wie bisher auch von oben und unten.

Truhen, andere Behälter, Türen, Gegenstände am Boden und Seelensteine klingen und stehen in der Umgebungsliste nur
bis 40 Meter Entfernung und nur, wenn sie etwa auf der Höhe des Helden liegen (bis 3 Meter höher oder tiefer, bei
Hängen ein Viertel der Entfernung dazu). Der Blick der Kamera hat nach hinten kein Ende; eine Truhe 100 Meter weiter
oder auf einem Felsen über einem liegt rechnerisch „im Bild“, ein sehender Spieler erkennt sie dort aber nicht.

**Stereo und Raumklang:** Die Mod richtet sich nach der Einstellung des Spiels (Optionen → Audio → „Anzahl der
Lautsprecher“) und nach dem Windows-Ausgabegerät. Mit Kopfhörern oder zwei Lautsprechern, oder wenn das Spiel auf
„Stereo“ steht, bleibt alles wie beschrieben. Hat das Ausgabegerät hintere Lautsprecher (4.0, 5.1, 7.1) und steht das
Spiel auf „Systemeinstellung“ oder auf mehr als zwei Lautsprecher, kommen die Klänge der Mod (Figuren, Gegner, Truhen,
Gegenstände, Wände, Leitton) zusätzlich aus der Richtung, in der ihre Quelle liegt: was hinter dem Helden ist, aus den
hinteren Lautsprechern. Die tiefere Tonhöhe für „hinten“ bleibt als zweiter Hinweis. Ändert man die Einstellung im
Spiel („Änderungen übernehmen“), folgt die Mod nach wenigen Sekunden; ein anderes Ausgabegerät gilt erst nach einem
Neustart des Spiels. Mit einer echten Raumklang-Anlage konnte das noch nicht angehört werden.

| Klang | Wofür |
|---|---|
| `NPC.wav` | Figuren, mit denen man sprechen kann (Aufgaben-Figuren, der Trägersklave), und Pferde. Tiere bleiben still. |
| `NPC-Quest.wav` | Figuren, die **jetzt** eine Quest für dich haben (im Spiel „!“) oder bei denen du eine erledigte Quest abgeben kannst („?“); die Mod fragt dafür den Quest-Zustand des Spiels ab. Dieselben Figuren heißen in der Umgebungsliste und beim Hinweis „Reden“ mit dem Zusatz „Quest“ („Markus, Quest, Norden, 14 Meter“). Mit dem Gamepad sagt die Mod nach Kreuz außerdem, wen das Spiel angesprochen hat |
| `Enemy.wav` | Gegner |
| zwei kurze, aufsteigende Töne (eigene Datei möglich: `Enemy_InRange.wav`) | Gegner **in Reichweite der Fernwaffe**: Mit Bogen, Blasrohr oder Energiewaffe (13 Meter), Wurfwaffe (7,5 Meter) oder Magierstab (8 Meter) in der Hand klingt ein Gegner so, sobald die Heldin ihn von ihrem Platz aus treffen kann, ohne einen Schritt zu tun. Mit Nahkampfwaffe gibt es diesen Ton nicht. |
| `Chest.wav` | Truhen und Fässer, die noch nicht geöffnet sind |
| `Door.wav` | Türen (von Häusern, Türmen), die man anklicken kann |
| `Gold.wav`, `Potion_loop.wav` | Gold und Tränke am Boden (Dauerklang) |
| `Item_Loop_Normal/Magic/Rare/Legendary.wav` | andere Gegenstände am Boden, nach Seltenheit (Legendär = Unikate, Sets, Legendäres) |
| `Soulstone.wav` | Seelensteine (Dauerklang), aktiviert oder nicht. Sie stehen auch in der Umgebungsliste unter „Truhen und Gegenstände“ („Seelenstein“) und lassen sich als Ziel setzen. |

Die Klang-Dateien der Objekte (Figuren, Türen, Gegenstände, Gold, Tränke, Seelensteine) sind unterschiedlich
laut aufgenommen; die Mod hebt sie beim Laden auf einen gemeinsamen Pegel an (Einzelklänge so laut wie `Enemy.wav`,
Dauerklänge etwas darunter). Ausgenommen sind auf Wunsch `Chest.wav` und `NPC-Quest.wav`: Sie klingen in ihrer
ursprünglichen Lautstärke. Lauter oder leiser stellt man jeden Klang einzeln im Menü „Barrierefreiheit“ (siehe
oben).

Beim Aufheben sagt die Mod, was es war („Aufgehoben: Wurfsterne“). **Umschalt+V** schaltet alle diese Klänge ein und
aus (`[Sound] WorldSounds`).

**Trägersklave:** X ruft ihn (Taste des Spiels). Die Mod sagt „Trägersklave da“ mit Richtung und Entfernung und setzt
ihn in der Umgebungsliste als Ziel: Umschalt+J schickt den Helden zu ihm und öffnet die Spielertruhe (steht er vor
dem Helden und zeigt das Spiel den Hinweis, genügt J). Die Truhe liest die Mod wie den
Rucksack (Raster, Tooltips; Reiter oben: Inventar / Kiste). Ist die Truhe auf- und zugemacht, geht er wieder
(„Trägersklave fort“).

**Was der Hinweis nennt:** Neben Figuren, Truhen, Gegenständen und Türen auch Seelensteine („Aktivieren:
Seelenstein“), Portale, die Spielertruhe, Runensteine, Altäre, Bücher, Konsolen und Schalter. Am Gamepad sagt das
Spiel nicht, was es meint; die Mod nennt dann das Nächste davon in gut 6 Metern Umkreis.

**Interaktionshinweis:** Steht der Held nah genug an etwas, das man benutzen kann, blendet das Spiel einen Hinweis
ein (Gamepad: „Kreuz / R1: Öffnen“). Die Mod sagt ihn an, mit dem, was das Spiel damit meint (das Objekt unter dem Mauszeiger; kennt die Mod es nicht, das,
was dem Helden am nächsten ist): „Öffnen: Truhe“,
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
Hindernisse stammen aus dem Navigationsnetz des Spiels. **V** schaltet die Wände ein und aus (nur auf der Tastatur;
am Gamepad liegt auf R3 + Steuerkreuz links seit dem 2.12.2026 die Erkundung von Höhlen).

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

Angesagt wird, was das Symbol zeigt (z. B. „Händler“, „Teleporter, Thylysium“, „Seelenstein, nicht aktiviert“), immer
mit Himmelsrichtung und Entfernung. Quests in drei Formen, mit Tastatur und Gamepad gleich:

- **Fragezeichen** – eine Quest, die du noch nicht angenommen hast: nur „Fragezeichen, Nebenquest“ (bzw. Hauptquest,
  Klassenquest), ohne Namen. Dort steht die Figur, die sie anbietet.
- **Ausrufezeichen** – eine angenommene Quest, die Figur, bei der du dich melden musst: „Ausrufezeichen, Straßenüberfall“.
- **Questziel** – eine angenommene Quest, der Ort, Gegner oder Gegenstand, um den es geht: „Questziel, Die streunende
  Katze“ (auch „Questziel: besiegen“, „Questgebiet“, „Questgegenstand“, „Questort“, „Questziel außerhalb der Karte“).

Die Namen kommen aus den Daten des Spiels, auch für Symbole außerhalb des sichtbaren Kartenausschnitts. Hat das Spiel
für eine Quest keinen Titel, heißt es „Questziel, Nebenquest“.

### Inventar (I)

| Taste | Wirkung |
|---|---|
| Tab / Umschalt+Tab | Bereich: Rucksack, Ausrüstung, Filter und Knöpfe |
| Pfeile | im Rucksack Feld für Feld (ein Gegenstand über mehrere Felder ist ein Schritt); in der Ausrüstung Platz für Platz |
| Pos1 / Ende | erstes / letztes Feld |
| Enter oder J | Linksklick: Gegenstand aufnehmen (er hängt dann am Mauszeiger) bzw. ablegen |
| N | Rechtsklick: benutzen, ausrüsten |
| Rücktaste | aufgenommenen Gegenstand an seinen Platz zurücklegen |
| Linke Alt-Taste | Vergleichen an- oder ausschalten (Taste des Spiels) |

**Vergleichen:** Die linke Alt-Taste ist im Spiel ein Schalter, man muss sie nicht halten. Ist das Vergleichen an,
zeigt das Spiel neben dem Tooltip eines Gegenstands den Tooltip des angelegten Gegenstücks, etwa der aktiven Waffe.
Die Mod liest ihn nach dem Gegenstand vor: „Angelegt: Gehärtete Klinge der Hoffnung, Level: 1, … Schaden, 24 - 28“
(ohne Preis). Das Spiel rechnet keine Unterschiede aus, es stellt nur beide nebeneinander. Beim Druck auf Alt sagt
die Mod „Vergleichen an“ mit dem angelegten Gegenstück oder „Vergleichen aus“; gibt es zu dem Gegenstand nichts
Angelegtes, „Vergleichen an, kein Vergleich für diesen Gegenstand“. Das gilt im Rucksack und in der Ware eines
Händlers; angelegte Gegenstände selbst werden nicht verglichen. Die Zeile „Alt: Vergleichen“ im Tooltip zeigt das
Spiel auch bei Gegenständen ohne Gegenstück (z. B. einem Schild, wenn kein Schild angelegt ist). Der Schalter bleibt
an, bis man ihn wieder ausschaltet, auch wenn das Inventar zu ist; die linke Alt-Taste schaltet ihn auch in der
Spielwelt um, dort ohne Ansage. Nach einem Neustart des Spiels ist er aus. Die Mod nimmt beim Umschalten den
Mauszeiger kurz vom Gegenstand und setzt ihn zurück, weil das Spiel die Anzeige sonst nicht immer erneuert.

**Pferdehändler:** Das Spiel zeigt sein Fenster neben dem Inventar („Inventar, Kaufen“). Die Mod springt beim
Öffnen gleich in den Bereich „Pferdehändler“ und sagt das gezeigte Reittier an: Name, Level, Werte und Preis
(„Klepper, Level 12, …, Kaufen 12458 Gold“). Der Bereich hat drei Zeilen: das Reittier, „Kaufen“ mit dem Preis (dazu
„zu teuer, du hast … Gold“, wenn das Gold nicht reicht) und „Auf Wiedersehen“ zum Schließen.

| Taste | Wirkung |
|---|---|
| Pfeil links / rechts | voriges / nächstes Reittier (auf jeder Zeile) |
| Pfeil hoch / runter, Pos1, Ende | Zeile wählen |
| Enter | Knopf der Zeile: kaufen, verkaufen, schließen |
| F6 | Zeile noch einmal |
| Tab | zum Rucksack, zur Ausrüstung und zurück |

Nach einem Kauf sagt die Mod „Gekauft: Klepper, 10997 Gold, jetzt … Gold“. **Man kann nur ein Reittier besitzen:**
Solange man eines hat, wird der Knopf bei jedem gezeigten Reittier zu „Verkaufen: dein eigenes Reittier, … Gold“;
erst nach dem Verkauf („Reittier verkauft, … Gold“) lässt sich ein anderes kaufen. Esc schließt das Fenster.

Am Gamepad geht die Auswahl des Spiels mit dem Steuerkreuz über die beiden Pfeile, „Kaufen“ und „Auf Wiedersehen“;
die Mod sagt, worauf sie steht, Kreuz drückt den Knopf (auf einem Pfeil: nächstes bzw. voriges Reittier), Kreis
schließt. Zusätzlich wechselt R3 + L1 / R1 das Reittier direkt, R3 + L2 / R2 geht durch die drei Zeilen, R3 + Kreuz
drückt den Knopf der Zeile.

Den Pferdehändler mit **J** öffnen (wie Kreuz). Mit Umschalt+J geöffnet lässt das Spiel beim Schließen die
Reiterleiste „Inventar / Kaufen“ oben stehen; die Mod beachtet sie dann nicht, die Tasten der Spielwelt gehen weiter.

In der Ausrüstung stehen am Ende die Waffenplätze 1–5 („Waffenplatz 2, Taste F2, aktiv, Aufspießer …“; gesperrte
Plätze werden genannt). Ein aufgenommener Gegenstand lässt sich dort mit Enter ablegen.

**Waffe und Schild in einem Waffenplatz:** Ein Waffenplatz hat zwei Hände: die Waffenhand und die Schildhand. Eine
Zweihandwaffe (Tooltip „Zweihändig“, auch Bogen) braucht beide. Liegen zwei Gegenstände im Platz, nennt die Mod erst
beide Namen, dann die Werte des ersten und nach „dazu“ die des zweiten: „Waffenplatz 1, Taste F1, Turmschild und
Stahlverstärktes Beil, 29 von 33, … dazu Stahlverstärktes Beil, …“. So legst du beides an (im Spiel geprüft am
4.12.2026 mit dem Schattenkrieger):

1. Den Waffenplatz zum aktiven machen (F1–F5, auch im Inventar).
2. Im Rucksack die Einhandwaffe wählen und **N** drücken, dann den Schild wählen und **N** drücken (Reihenfolge
   egal). N legt immer in den aktiven Platz: ein Schild in die Schildhand, eine Waffe in die Waffenhand. Was dort
   lag, kommt in den Rucksack (ins erste freie Feld). Die Mod sagt „Angelegt: Turmschild, Waffenplatz 2, aktiv,
   jetzt Turmschild und Prügel“.
3. Eine Einhandwaffe auf einem Platz mit Zweihandwaffe ersetzt diese. Ein Schild neben einer Zweihandwaffe geht
   nicht (N tut nichts); ebenso eine Zweihandwaffe auf einem Platz mit Waffe und Schild – dort erst eins von beiden
   herausnehmen.

Ohne den Platz aktiv zu machen geht es mit Aufnehmen und Ablegen: Gegenstand mit Enter aufnehmen, in der Ausrüstung
zum Waffenplatz gehen und Enter. Beim Tragen sagt die Mod an jedem Platz „passt“ oder „passt nicht“ und was darin
liegt („Waffenplatz 3, Taste F3, passt nicht, Erleuchtender Zerstampfer“). Ein Schild kommt in die freie Schildhand
dazu („Abgelegt: Turmschild, Waffenplatz 2, jetzt Turmschild und Prügel“); liegt dort schon ein Schild, tauscht das
Spiel: „Abgelegt: Beschützer. Aufgenommen: Turmschild“ – der alte Schild hängt jetzt am Zeiger und kommt mit Enter
auf ein freies Rucksackfeld. Mit einer Waffe ist es genauso. Enter auf einem Platz mit Waffe und Schild nimmt den
Schild auf. Zwei Einhandwaffen in einem Platz gingen im Test nicht (die zweite ersetzte die erste).

**Reliquien:** Reliquien schützen gegen Feuer, Eis, Gift und Magie. Sie kommen in die Reliquien-Plätze der
Ausrüstung, gleich nach den Amuletten (das Spiel nennt diesen Bereich „Orb“). Es gibt vier Sätze mit je drei
Plätzen; **nur der aktive Satz wirkt**. Die Mod sagt jeden Platz mit Satz, Platz und Zustand an: „Reliquien-Satz 3,
Platz 1, aktiv, Reliquie des Antidots, …“ oder „Reliquien-Satz 2, Platz 1, nicht aktiv, leer“. Vor den drei Plätzen
jedes Satzes steht sein Knopf: „Reliquien-Satz 2, Schaltfläche, nicht aktiv“; Enter macht den Satz zum aktiven
(„Reliquien-Satz 2, Schaltfläche, aktiv“). So lassen sich mehrere Sätze für verschiedene Gegner vorbereiten und mit
einem Druck wechseln. Eine Reliquie im Rucksack legt N (Rechtsklick) an, oder man nimmt sie mit Enter auf und legt
sie mit Enter in einen Platz.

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
Trägersklaven) funktioniert genauso: „Spielertruhe“ ist dann der zweite Bereich. Pferdehändler und Runentausch haben
eigene Bereiche (siehe dort).

### Schmied

**Aus den Spieldateien und dem Programmcode gebaut; an einem echten Schmied noch nicht ausprobiert.** Geprüft ist
nur, dass die Mod das Fenster des Spiels richtig liest und bedient (mit einem Testaufbau des echten Fensters).

Das Fenster ist eine Liste: Pfeil runter / hoch nächste / vorige Zeile, Pos1 / Ende erste / letzte, F6 wiederholt,
Enter oder J klickt auf die Zeile. Ist der Rucksack daneben offen, wechselt Tab zwischen Rucksack, Ausrüstung und
„Schmied“. Die Zeilen:

1. **Gegenstandsplatz:** „Gegenstandsplatz, leer. Wähle einen Gegenstand für das Schmieden aus.“ oder
   „Gegenstand: Name“. Einen Gegenstand legt man hinein, indem man ihn im Rucksack mit Enter aufnimmt, mit Tab zum
   Schmied wechselt und auf dieser Zeile Enter drückt. Enter auf dem gefüllten Platz (ohne etwas zu tragen) nimmt ihn
   zurück.
2. **Sockel** des Gegenstands: „Sockel 1 von 3, Bronze, leer“. Arten: Bronze (Runen und Schmiedekünste), Silber
   (zusätzlich Ringe), Gold (zusätzlich Amulette), Schadenskanal (Trophäen: Lavabrocken, Eiskristall, Giftzahn,
   Magische Perle). Trägt man etwas, hört man „passt“ oder „passt nicht“. Enter mit getragenem Gegenstand schmiedet
   ihn ein. Auf einem belegten Sockel liest die Mod den Tooltip des eingeschmiedeten Gegenstands.
   **Ausschmieden:** Enter auf einem belegten Sockel, ohne etwas zu tragen. Dabei kommt nur der Gegenstand dieses
   Sockels zurück, die der anderen Sockel gehen verloren; die Mod fragt deshalb nach („Enter noch einmal bestätigt“).
3. **Drei Schmiedekünste** (Schärfen, Härten, Veredeln) mit ihren Werten; Enter nimmt die Kunst auf, danach auf einem
   leeren Sockel Enter.
4. Die **Werte des Gegenstands**.
5. **„Schmieden, Preis N Gold“** (erscheint erst, wenn es etwas zu schmieden gibt; „zu teuer“, wenn das Gold nicht
   reicht): Enter führt die Arbeit aus.
6. „Auf Wiedersehen“ schließt, darunter die **Hilfe** des Spiels zu den Sockeln.

Was das Spiel nach einem Klick ändert (Gegenstand eingelegt, Sockel belegt, Preis), sagt die Mod von selbst an. Mit
dem Gamepad folgt die Mod der Auswahl des Spiels (Steuerkreuz); R3 + L2 / R2 geht durch alle Zeilen.

In jedem Gegenstands-Tooltip sagt die Mod außerdem die Sockel an, sofern der Gegenstand welche hat („2 Sockel: Bronze
leer, Silber belegt“). Auch das ist noch an keinem Gegenstand mit Sockeln geprüft.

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
| G | Stufe, Erfahrung, fehlende Erfahrung bis zur nächsten Stufe und Gold („Stufe 11, Erfahrung 66976, noch 21124 bis Stufe 12, Gold 29709“); am Gamepad R3 + Viereck |

G gilt nur, solange das Charakterfenster offen ist; die Göttliche Gabe löst es dort nicht aus. In der Welt bleibt G die
Göttliche Gabe.

Attribute: zu verteilende Punkte, die sechs Attribute mit Wert und Tooltip („steigerbar“, solange Punkte übrig sind),
dann Schaden und Rüstung (nach Art: Physisch, Feuer, Eis, Magie, Gift), Regenerationsbelastung, Charakterstatistik
und der letzte Gegner.

**Fertigkeiten:** Zuerst die zu verteilenden Punkte. Dann die Gruppe „Erlernte Fertigkeiten“ mit ihren zehn Plätzen:
„Konstitution, Stufe 3, steigerbar, Platz 2 von 10“ (danach die Wirkung aus dem Tooltip), „Freier Platz, Platz 3 von
10“ oder „Gesperrt, ab Stufe 8, Platz 4 von 10“. Enter auf einer erlernten Fertigkeit steigert sie um einen Punkt.
Danach die Fertigkeiten zur Auswahl je Gruppe (Kampfkunst-, Angriffs-, Verteidigungs-, Allgemeine Fertigkeiten):
„Reiten, lernbar, Fertigkeit 1 von 5, Stufe 1, …“. Der Zustand ist „lernbar“ (Enter lernt sie; sie kommt in den
nächsten freien Platz), „nicht lernbar“ (zurzeit nicht wählbar, etwa die weiterführenden Fertigkeiten einer Gruppe)
oder „bereits erlernt“. Nach dem Lernen oder Steigern sagt die Mod die restlichen Punkte und die Zeile neu an.
Den Namen einer Fertigkeit kennt die Mod aus ihrem Tooltip; beim allerersten Mal kommt er deshalb einen Augenblick
nach der Gruppenüberschrift, danach sofort (die Namen stehen in `Sacred2A11y-skills.txt` im Spielordner).

**„Nicht freigeschaltet“ bei Gegenständen:** Manche Boni eines Gegenstands wirken nur mit einer bestimmten
Fertigkeit; das Spiel zeigt dafür nur ein Symbol. Die Mod nennt die Fertigkeit: „Nicht freigeschaltet, braucht die
Fertigkeit Fernkämpfer“. Kennt sie den Namen zu einem Symbol noch nicht, bleibt es bei „Nicht freigeschaltet“.

### Logbuch (L)

| Taste | Wirkung |
|---|---|
| Pfeil rechts / links | Quests, Bücher, Statistik |
| Pfeil runter / hoch | Kapitel und Quests (die Quest wird geöffnet und ganz vorgelesen: Titel, Belohnung, Geschichte, Ziele mit Stand); Bücher; Charakterwerte und Erfolge |
| Enter | Eintrag öffnen (ein Kapitel zeigt seine Quests); auf einer Quest zusätzlich: die Führung verfolgt sie |

Enter auf einer Quest macht ihr Ziel zum Ziel der Führung („Ziel gesetzt: Ende einer Reise – Beginn einer Reise:
Wache der Inquisition“). Die Mod nimmt dafür, was die Questdaten des Spiels nennen, in dieser Reihenfolge: bei einer
erledigten Quest die Figur, bei der man abgibt; sonst eine lebende Figur der Quest (zu besiegen, zu retten, die etwas
fallen lässt; die nächste, sie wird verfolgt, wenn sie läuft), einen Questgegenstand, einen Ort, den man erreichen
soll, dann den Ort, an den die Questdaten eine Figur der Quest stellen, die noch nicht in der Nähe ist (der vermisste
Sohn am Fluss), zuletzt die Figur, bei der man abgibt, oder den Questgeber. Führt die Mod zu einem solchen Ort aus den
Questdaten, wechselt das Ziel von selbst auf die Figur, sobald sie in der Nähe auftaucht („Ziel gesetzt: Des
Runenmeisters Sohn: …“). Ist eine zu rettende Figur schon bei einem (bis 8 Meter, sie folgt dem Helden), führt Enter
auf der Quest zurück zu dem, der auf sie wartet.

## Begleiter (Vasallen)

Begleiter sind beschworene Diener, der Trägersklave und Figuren, die einen in Quests begleiten. Im Spiel geprüft mit
dem Trägersklaven; beschworene Diener und Quest-Begleiter erkennt die Mod auf dieselbe Weise, das ist aber noch nicht
im Spiel bestätigt.

- **Umgebungsliste:** eigene Gruppe „Begleiter“ (Pfeil rechts / links), mit Leben, Richtung und Entfernung. In
  „Alles“ steht „Begleiter“ hinter dem Namen. Begleiter zählen nie als Gegner.
- **Umschalt+B** (Gamepad: R3 + L3): „1 Begleiter: Trägersklave, Leben 30, Südosten, 7 Meter. Befehl: Geht auf
  Halbdistanz, Einzeln angreifen“.
- Die Mod meldet, wenn ein Begleiter wenig Leben hat und wenn er nicht mehr da ist.

**Befehle** gibt das Spiel selbst, es sind drei Tasten (im Spiel geprüft):

**Tränke:** Nimmt man einen Trank (Heiltrank mit der Leertaste, die anderen mit ihren Trank-Tasten oder am Gamepad),
sagt die Mod, welcher es war und wie viele davon übrig sind („Schwacher Trank des Mentors genommen. Noch 2. Wirkt 90
Sekunden“). Tränke, die eine Zeit lang wirken (Trank des Mentors, Sog der Hölle), meldet sie am Ende („Schwacher Trank
des Mentors: Wirkung beendet“), und die Status-Taste B nennt die Restzeit („…, noch 45 Sekunden“). Das Spiel selbst
zeigt Sehenden, soweit aus seinen Dateien zu sehen, keine Dauer an; die Mod rechnet sie aus den Spieldaten (90
Sekunden auf dem ersten Schwierigkeitsgrad) – auf höheren Graden wirken kleine Tränke kürzer, dann kommt die Meldung
zu spät. Verkaufen, Ablegen oder Verschieben von Tränken in einem Fenster löst keine Ansage aus.

**Ausrüstung und Heiltränke:** Begleitern kann man in Sacred 2 keine Ausrüstung geben; das Spiel hat dafür kein
Fenster. Einen Heiltrank kann man ihnen auch nicht einzeln geben, aber laut Spieltipp heilt ein Heiltrank, den man
selbst nimmt (Leertaste, am Gamepad die Trank-Taste), die Quest-Begleiter gleich mit. Nach einem genommenen Heiltrank
sagt die Mod das Leben der Begleiter und die Zahl der übrigen Heiltränke an („Schwacher Heiltrank genommen. Till
Spiegeleule, Leben 72. Noch 10“). Bei voller Gesundheit verbraucht das Spiel keinen Trank.

| Taste | Gamepad | Befehl |
|---|---|---|
| Punkt | Dreieck | Reichweite wechseln: Bleibt in meiner Nähe → Geht auf Halbdistanz → Ausschwärmen |
| Minus | Dreieck halten (nicht geprüft) | Angriffsmodus wechseln: Einzeln angreifen ↔ Greift als Gruppe an |
| Komma | – | aktuellen Befehl anzeigen |

Das Spiel blendet den neuen Befehl ein, die Mod liest ihn vor („Befehl: Ausschwärmen“). Der Befehl gilt für alle
Begleiter zugleich und bleibt gespeichert. Einen einzelnen Gegner greifen die Begleiter an, wenn man ihn mit
gedrückter Strg-Taste anklickt (von der Mod aus noch nicht bedienbar). „Folgen“, „Warten“ oder Befehle an einzelne
Begleiter gibt es im Spiel nicht.

Achtung: Die Taste # (neben Ä) öffnet die Konsole des Spiels; solange sie offen ist, schluckt sie alle Tasten.
Noch einmal # schließt sie.

## Namensfeld

Wer auf dem Namensfeld steht, tippt direkt. Der vorgegebene Name ist markiert und wird beim ersten Buchstaben ersetzt.
Jeder Buchstabe wird angesagt, Rücktaste und Entf sagen, was gelöscht wurde, Pfeil links/rechts, Pos1 und Ende sagen
das Zeichen an der Schreibmarke.

## Tastenbelegung in den Optionen

Enter auf einer Tastenbelegung: Die Mod sagt „Neue Taste drücken“, die nächste Taste gehört dem Spiel. Danach wird die
neue Belegung angesagt. Escape bricht ab.

## Gamepad

Das Spiel führt die Menüs selbst mit dem Gamepad. Die Mod liest vor, was den Fokus bekommt, und nimmt die Richtungen
des Steuerkreuzes wie die Pfeiltasten (alle Elemente der Reihe nach). In den Fenstern des Spiels (Inventar,
Kampfkünste, Charakterwerte, Logbuch) bewegt das Steuerkreuz dagegen die Auswahl des Spiels, und die Mod sagt an,
worauf sie steht.

Stand 29.11.2026, geprüft mit einem Test-Gamepad (nicht mit einem echten):

- Solange das Spiel vom Gamepad gesteuert wird, schickt die Mod keine Mausereignisse (sonst schaltet das Spiel auf
  Maus um, baut seine Fenster neu und stürzt beim nächsten Mausereignis ab).
- **Inventar, Händlerware, Truhe:** Das Spiel hat mit dem Gamepad eine eigene Auswahl (Steuerkreuz) und zeigt deren
  Tooltip. Die Mod sagt den Platz und liest den Tooltip vor, mit den Tasten des Gamepads („Kreuz: Benutzen“,
  „Dreieck: Ablegen“; die Namen kommen aus den Tastensymbolen, die das Spiel gerade zeigt). Einzelheiten unten bei
  „Inventar mit dem Gamepad“. Händler und Truhe sind mit dem Gamepad noch nicht im Spiel geprüft.
- **Wechsel zwischen Gamepad und Tastatur bei offenem Fenster:** Hier hat das Spiel einen Fehler, der es beenden
  konnte („pure virtual function call“). Die Mod fängt ihn ab; im Log steht dann eine Zeile „Guard: …“.
- **Noch nicht für das Gamepad gebaut:** der Angriff auf den in der Umgebungsliste gewählten Eintrag (Kreuz nimmt
  das Ziel, das das Spiel wählt).

### Funktionen der Mod: R3 halten und eine Taste drücken

R3 ist der rechte Stick als Taste. **Erst R3 drücken und halten, dann die zweite Taste.** Solange R3 gehalten ist,
bekommt das Spiel die anderen Tasten nicht (R3+Viereck löst keine Kampfkunst aus, R3+L1 öffnet keine Karte). R3 allein
kurz gedrückt bleibt die Funktion des Spiels: Kamera zurücksetzen (Blick nach Norden); das Spiel bekommt den Druck
beim Loslassen.

| Kombination | Funktion | Tastatur |
|---|---|---|
| R3 + Viereck | Gesundheit und Status; im Charakterfenster: Stufe, Erfahrung, Gold | B; im Charakterfenster G |
| R3 + Kreuz | gewählter Eintrag der Umgebungsliste bzw. gewählte Markierung der Karte wird Ziel der Führung | Enter |
| R3 + Kreis | Ziel ansagen: Name, Richtung, Entfernung; ohne Ziel in einer Höhle: Stand der Erkundung | Umschalt+Ende |
| R3 + Dreieck | Ziel löschen; ohne Ziel in einer Höhle: Erkundung pausieren | Rücktaste |
| R3 + L1 / R1 | vorige / nächste Gruppe (Welt: Umgebungsliste; Karte: Markierungsgruppen) | Pfeil links / rechts |
| R3 + L2 / R2 | voriger / nächster Eintrag der Gruppe (gehalten: weiterblättern) | Pfeil hoch / runter |
| R3 + Steuerkreuz hoch | aktuellen Eintrag noch einmal | Ende |
| R3 + Steuerkreuz runter | Blickrichtung der Kamera (nur Welt) | Pos1 |
| R3 + Steuerkreuz links | Erkundung von Höhlen an/aus (nur Welt); eine pausierte Erkundung geht weiter | Umschalt+G |
| R3 + Steuerkreuz rechts | letzte Meldung des Spiels | Strg+F6 |
| R3 + L3 | Begleiter und ihr Befehl | Umschalt+B |

In den Fenstern des Spiels: R3 + Steuerkreuz hoch wiederholt die aktuelle Ansage (Inventar, Kampfkünste,
Charakterwerte, Logbuch); R3 + Viereck, Kreis, Dreieck und Steuerkreuz rechts gehen überall.

Abschalten: `[Gamepad] Modifier=0` in `Sacred2A11y.ini`.

### Schmied: Schmiedekünste einschmieden

Im Spiel geprüft am 29.11.2026 beim Meisterschmied (Tastatur und Test-Gamepad). Sein Fenster hat die Reiter
Inventar, Kaufen und Schmied; der Schmied steht rechts neben dem Rucksack.

So geht es: einen Gegenstand in den Gegenstandsplatz legen, eine der drei Schmiedekünste (Schärfen, Härten,
Veredeln) aufnehmen, auf einen Sockel des Gegenstands legen, dann „Schmieden“ für den angesagten Preis. Danach liegt
der Gegenstand wieder im Rucksack, die Mod sagt „Geschmiedet: 588 Gold, jetzt 5894 Gold“.

**Welcher Sockel was nimmt** (die Mod sagt es bei jedem Sockel dazu):
- Schadenskanal: nur Trophäen, **keine Schmiedekunst**. Ein Gegenstand, der nur Schadenskanäle hat, lässt sich
  einlegen, aber nicht schmieden; die Mod sagt dann „Kein Sockel dieses Gegenstands nimmt eine Schmiedekunst“.
- Bronze: Runen und Schmiedekünste. Silber: dazu Ringe. Gold: dazu Amulette.
- Welche Sockel ein Gegenstand hat, steht in seinem Tooltip („2 Sockel: Silber leer, Schadenskanal leer“).

**Gamepad**
- Die Auswahl steht beim Öffnen auf dem Gegenstandsplatz. Links davon liegen die drei Schmiedekünste
  untereinander, rechts die Sockel untereinander, unten „Schmieden“ und „Auf Wiedersehen“.
- Kreuz auf dem leeren Gegenstandsplatz wechselt in den Rucksack. Dort Kreuz auf dem Gegenstand: Er hängt am
  Zeiger, das Spiel springt zurück; noch einmal Kreuz legt ihn hinein.
- Steuerkreuz links zu den Schmiedekünsten, Kreuz nimmt eine auf („Aufgenommen: Schmiedekunst Härten“; die Sockel
  werden mit „passt“ / „passt nicht“ angesagt). Steuerkreuz rechts zu den Sockeln (hoch / runter zwischen ihnen),
  Kreuz legt die Kunst hinein.
- Steuerkreuz runter bis „Schmieden, Preis … Gold“, Kreuz schmiedet.
- R3 + L2 / R2 geht durch alle Zeilen (auch die neuen Werte des Gegenstands, die die Auswahl des Spiels nicht
  erreicht), R3 + Steuerkreuz hoch wiederholt.

**Tastatur**
- Im Rucksack Enter auf dem Gegenstand, Tab bis „Schmied“, Enter auf dem Gegenstandsplatz.
- Pfeil runter zu einer Schmiedekunst, Enter nimmt sie auf; Pfeil hoch zum Sockel, Enter legt sie hinein.
- Pfeil runter bis „Schmieden, Preis … Gold“, Enter schmiedet.
- Enter auf einem belegten Sockel schmiedet aus (zweimal Enter: die Gegenstände der anderen Sockel gehen verloren).

### Kombomeister: Runentausch

Der Kombomeister (in der Umgebungsliste „Zamanar, Kombomeister“, im Hinweis „Händler: Zamanar, Kombomeister“)
tauscht Runen: Du gibst bis zu vier eigene Runen ab, wählst die Rune, die du haben willst, nach Klasse, Aspekt und
Kampfkunst und kaufst sie. Je mehr Runen du abgibst, desto billiger: mit einer Rune 125.000 Gold, mit zwei 25.000,
mit drei 5.000 (im Spiel gesehen am 29.11.2026; vier Runen nicht ausprobiert). Sein Fenster hat drei Reiter:
Inventar, Kaufen (seine Ware) und Kombomeister (der Runentausch, rechts neben dem Rucksack).

Die Mod liest den Runentausch als Liste mit neun Zeilen: Runenplatz 1 bis 4, Klasse, Aspekt, Kampfkunst, Kaufen
mit Preis, „Auf Wiedersehen“. Was sich ändert, wird angesagt („Runenplatz 1 von 4, Vertrauter. Kaufen:
Befreiungsschlag für 125000 Gold, 1 Rune gegeben, zu teuer“), ein Kauf mit „Gekauft: Rune …, … Gold“.

**Tastatur**
- Im Rucksack Enter auf einer Rune nimmt sie auf. Tab wechselt zum Bereich „Runentausch“ (Rucksack, Ausrüstung,
  Runentausch, Filter und Knöpfe). Enter auf einem leeren Runenplatz legt sie hinein, Enter auf einem belegten
  nimmt sie zurück.
- Pfeil hoch / runter geht durch die Zeilen, Pos1 / Ende zur ersten / letzten.
- Auf Klasse, Aspekt und Kampfkunst wählen Pfeil links / rechts die vorige / nächste; ein Wechsel der Klasse
  setzt Aspekt und Kampfkunst neu, alles wird angesagt.
- Enter auf „Kaufen“ kauft die Rune; die abgegebenen Runen sind danach weg.
- Die Tasten 1 und 3 wechseln die Reiter des Fensters.

**Gamepad**
- L1 / R1 wechseln die Reiter. Auf dem Reiter Kombomeister bewegt das Steuerkreuz die Auswahl durch die
  Runenplätze, die Pfeilknöpfe von Klasse, Aspekt und Kampfkunst und die Knöpfe unten.
- Kreuz auf einem leeren Runenplatz wechselt in den Rucksack. Dort Kreuz auf einer Rune („Kreuz: Transferieren“):
  Sie hängt am Zeiger, und das Spiel springt zurück zum Runenplatz. Noch einmal Kreuz legt sie hinein. Kreuz auf
  einem belegten Platz nimmt sie zurück.
- Kreuz auf einem Pfeilknopf wählt die vorige bzw. nächste Klasse, Aspekt oder Kampfkunst.
- R3 + L2 / R2 geht durch alle neun Zeilen der Mod, R3 + Steuerkreuz hoch wiederholt die Zeile.

### Waffen, Kampfkünste und Tränke mit dem Gamepad

Im Spiel geprüft am 29.11.2026 mit dem Test-Gamepad.

- **L2 kurz:** nächster Waffenplatz. Die Mod sagt den Platz und die Waffe („Waffe 3: Erleuchtender Zerstampfer“). Am
  Gamepad zeigt das Spiel dafür keinen Tooltip, deshalb merkt sich die Mod die Namen: von jedem Gegenstand, den du in
  einen Waffenplatz legst (Kreuz auf dem Gegenstand im Rucksack, oder aufnehmen und im Waffenplatz ablegen), und von
  jedem Waffenplatz, den du im Inventar ansteuerst. Die Namen stehen in `Sacred2A11y-weapons.txt` im Spielordner und
  sind nach einem Neustart sofort wieder da. Nur für eine Waffe, deren Namen die Mod noch nie gesehen hat (angelegt,
  bevor es diese Funktion gab), kommt ein allgemeines Wort für die Art („Großhammer“): dann einmal das Inventar
  öffnen und den Waffenplatz ansteuern.
- **L2 halten und eine zweite Taste kurz drücken** wählt den Waffenplatz direkt: R1 = Waffe 1, Dreieck = Waffe 2,
  Kreis = Waffe 3, Kreuz = Waffe 4, Viereck = Waffe 5 (gesperrte Plätze tun nichts). **Erst die zweite Taste
  loslassen, dann L2.**
- **Kreuz** greift mit der Waffe an.
- **R2 kurz:** nächste Kampfkunst („Kampfkunst 2: Befreiungsschlag“). **Viereck** löst die gewählte Kampfkunst aus.
- **R2 halten und eine zweite Taste kurz drücken** wählt eine Kampfkunst für die Dauer des Haltens: L1 = Kampfkunst
  1, Dreieck = 2, Kreis = 3, Kreuz = 4, Viereck = 5. Beim Loslassen von R2 springt die Wahl auf die vorige zurück
  (beides wird angesagt). Ob die Kunst dabei gleich ausgelöst wird, ist ohne Gegner nicht geprüft.
- **Steuerkreuz rechts:** Buff an oder aus. **Steuerkreuz hoch:** Göttliche Gabe.
- **Steuerkreuz runter:** kurz gedrückt ruft das Reittier, **gedrückt gehalten** den Trägersklaven mit der
  Spielertruhe (beides vom Spieler gemeldet, nicht mit dem Test-Gamepad nachgemessen). Die Mod sagt „Trägersklave da“
  mit Richtung und Entfernung.
- **Steuerkreuz links kurz:** nimmt den gewählten Trank (im Inventar der Trankplatz mit „gewählt“).
- **Steuerkreuz links halten und eine zweite Taste kurz drücken** nimmt den Trank dieses Platzes sofort und macht
  ihn zum gewählten: Kreis = Trankplatz 1, Kreuz = 2, Dreieck = 3, Viereck = 4, R1 = 5, L1 = 6. **Die zweite Taste
  nur antippen:** Bleibt sie gedrückt, nimmt das Spiel etwa vier Tränke pro Sekunde. Ein Heiltrank wird bei voller
  Gesundheit nicht verbraucht.

### Inventar mit dem Gamepad: Ausrüstung anlegen und wechseln

Create öffnet das Inventar, Kreis schließt es. Das Steuerkreuz bewegt die Auswahl des Spiels; die Mod sagt jeden
Schritt an. Links liegt der Rucksack, rechts davon die Ausrüstung (Rüstungsteile, Ringe, Amulette, darunter die
Reliquien-Sätze), weiter rechts unten die Waffenplätze und die Trankplätze, unter dem Rucksack die Knöpfe. Beim Wechsel
nennt die Mod den Bereich („Ausrüstung“, „Waffenplätze“, „Trankplätze“, „Rucksack“).

- **Im Rucksack** springt die Auswahl von Gegenstand zu Gegenstand; leere Felder werden übersprungen. Angesagt wird
  der Tooltip, am Ende Zeile und Spalte. Die Schritte bestimmt die Mod (das Spiel selbst nimmt den „nächstgelegenen“
  Gegenstand, was bei verschieden großen Gegenständen nicht vorhersehbar ist und oft nicht zurückführt): Links und
  rechts gehen in der Zeile, hoch und runter in der Spalte zum nächsten Gegenstand. Bei einem Gegenstand über mehrere
  Felder gilt das Feld, über das du ihn betreten hast; die Gegenrichtung führt deshalb immer zum vorigen Gegenstand
  zurück. Liegt in der Zeile oder Spalte nichts mehr, geht es zum nächsten Gegenstand weiter in dieser Richtung;
  gibt es auch den nicht, verlässt die Auswahl den Rucksack (nach rechts zur Ausrüstung, nach unten zu den Knöpfen)
  oder die Mod sagt „Rand“. Dasselbe gilt für die Ware eines Händlers und die Spielertruhe.
- **Überall im Inventar** (auch zwischen Ausrüstungs-, Waffen- und Trankplätzen, wo das Spiel die Schritte bestimmt)
  führt die Gegenrichtung direkt nach einem Schritt wieder dorthin zurück, wo der Schritt begann.
- **Ausrüstungsplätze** werden mit Namen angesagt: „Helm, leer“ oder „Brust, Tunika, …“. Ebenso „Waffenplatz 1,
  aktiv, Turmschild und Stahlverstärktes Beil, …“ (bei Waffe und Schild erst beide Namen, dann die Werte, getrennt
  durch „dazu“) und „Trankplatz 4, leer“.
- **Waffe und Schild in einen Waffenplatz:** wie mit der Tastatur (siehe „Waffe und Schild in einem Waffenplatz“
  oben), nur mit **Kreuz kurz** statt N: Platz vorher in der Welt mit L2 aktiv machen, dann im Rucksack Kreuz kurz auf die Einhandwaffe und
  Kreuz kurz auf den Schild. Die Mod sagt „Angelegt: Beschleunigender Gladius, Waffenplatz 2, aktiv, jetzt Turmschild
  und Beschleunigender Gladius“.
- **Reliquien** (im Spiel geprüft am 29.11.2026 mit dem Test-Gamepad): Die vier Reliquien-Sätze liegen unter den
  Amuletten, je Zeile links der Knopf des Satzes, rechts davon seine drei Plätze. Angesagt wird „Reliquien-Satz 3,
  Platz 1, aktiv, Reliquie des Antidots, …“ bzw. „…, nicht aktiv, leer“; nur der aktive Satz wirkt. Kreuz auf dem
  Knopf („Reliquien-Satz 1, Schaltfläche, nicht aktiv“) macht den Satz aktiv, die Mod sagt ihn dann mit „aktiv“ neu
  an. Kreuz kurz auf einer Reliquie im Rucksack legt sie in den ersten freien Platz des aktiven Satzes („Angelegt:
  Reliquie des Antidots, Reliquien-Satz 2, Platz 1, aktiv“). Kreuz kurz auf einem belegten Reliquien-Platz nimmt die
  Reliquie auf („Aufgenommen: …“); danach gehst du mit dem Steuerkreuz zu einem anderen Platz („passt“) oder in den
  Rucksack und legst sie mit Kreuz ab. Nach dem Ablegen steht die Auswahl des Spiels oft auf einem anderen Element
  als dem Ziel; die Mod sagt, worauf.
- Bewegt ein Druck aufs Steuerkreuz nichts, sagt die Mod „Rand“.
- **Anlegen: Kreuz kurz** auf einem Gegenstand im Rucksack (der Tooltip nennt dann „Kreuz: Ausrüsten“). Das Spiel
  legt ihn an den passenden Platz; was dort war, liegt danach an seiner Stelle im Rucksack. Die Mod sagt „Angelegt:
  Armschienen, Arme“ und danach den Gegenstand, der jetzt unter der Auswahl liegt (das alte Teil). Fehlt „Kreuz:
  Ausrüsten“ im Tooltip, kann die Heldin den Gegenstand nicht anlegen. Bei Tränken heißt es „Kreuz: Benutzen“.
- **Gezielt ablegen: Kreuz halten** (etwa eine Sekunde) nimmt den Gegenstand auf („Aufgenommen: …“). Dann wandert die
  Auswahl im Rucksack Feld für Feld („Zeile 12, Spalte 9, frei“ oder „belegt“) und springt von dort zu den Plätzen,
  die den Gegenstand nehmen („Waffenplatz 2, passt, …“). Kreuz legt ihn dort ab, Kreis legt ihn zurück.
- **Ein angelegtes Teil ohne Ersatz ausziehen:** noch offen. Der Tooltip auf dem Platz nennt „Kreuz: Halten:
  Bewegen“, im Test mit dem Test-Gamepad nahm gehaltenes Kreuz das Teil dort aber nicht auf. Sicher geht der Tausch:
  das neue Teil im Rucksack mit Kreuz anlegen.
- **Dreieck** wirft den Gegenstand laut Tooltip auf den Boden, **Dreieck halten** zerlegt ihn (Schreddern); beides
  ist nicht im Spiel geprüft. **L3** schaltet das Vergleichen um („Vergleichen an“ / „aus“); solange es an ist, folgt
  nach dem Tooltip „Angelegt: …“ mit dem angelegten Gegenstück.
- **R3 + Steuerkreuz hoch** wiederholt die letzte Ansage.

### Kampfkünste, Charakterwerte und Logbuch mit dem Gamepad

Das Spielmenü öffnet man mit Create (Inventar); L1 / R1 wechseln zwischen Optionen, Attribute, Inventar, Weltkarte,
Kampfkünste und Logbuch; Kreis schließt. In diesen Fenstern hat das Spiel eine eigene Auswahl, die man mit dem
Steuerkreuz bewegt. Die Mod sagt an, was das Spiel gewählt hat, samt Tooltip.

**Kampfkünste.** Beim Öffnen steht die Auswahl auf Kombo 1. Die Kombos liegen links untereinander, rechts davon die
fünf Kampfkünste des Aspekts, darunter die Schnellplätze (von Kombo 4 oder der untersten Kampfkunst aus nach unten
bzw. links).
- L2 / R2: Aspekt wechseln („Aspekt Himmelsmagie, 0 von 3, 5 Kampfkünste“); die Auswahl springt dabei auf Kombo 1.
- Kreuz auf einer erlernten Kampfkunst nimmt sie auf („Aufgenommen: Schlaghagel“). Dann zu einem Schnellplatz oder
  Kombo-Platz gehen (passende Plätze werden mit „passt“ angesagt) und mit Kreuz ablegen („Abgelegt: …“, der Platz wird
  neu angesagt). Kreis legt die aufgenommene Kunst zurück.
- Kreuz auf einer Kombo öffnet ihre Plätze („Combo I: Plätze offen, links von den Kombos“); Steuerkreuz links führt
  hinein.
- Für Schnellplätze zeigt das Spiel keinen Tooltip; angesagt werden Platz, Taste und die Kunst darauf.

**Charakterwerte.** Die Auswahl des Spiels geht über die Plus-Schaltflächen der Attribute („Stärke 27, steigerbar“
mit Tooltip); Kreuz verteilt einen Punkt, die Mod sagt den neuen Wert und die restlichen Punkte. Rechts davon liegen
die Schaltflächen der Gegner-Info. L2 / R2 wechseln zwischen Attributen und Fertigkeiten; dort geht die Auswahl über
die erlernten Plätze und die wählbaren Fertigkeiten, angesagt wie mit der Tastatur („Reiten, lernbar, Fertigkeit 1
von 5“, dann der Tooltip). Kreuz lernt bzw. steigert.
- Schaden, Rüstung, Charakterstatistik und Gegner-Info erreicht die Auswahl des Spiels nicht. Dafür: **R3 + L2 / R2**
  voriger / nächster Wert der Liste der Mod, **R3 + L1 / R1** vorige / nächste Gruppe. Tooltips gibt es in dieser
  Liste mit dem Gamepad nicht.

**Logbuch.** L2 / R2 wechseln zwischen Quests, Büchern und Statistik (wird angesagt). In den Quests bewegt das
Steuerkreuz die Auswahl; die Mod sagt jede Quest mit Stand und Nummer an („Michel, der Schmiedelehrling,
Questreihe: Tutorial Schmied, 6 von 14“). Der Text rechts daneben gehört im Spiel immer zur zuletzt geöffneten
Quest (sie wird mit „geöffnet“ angesagt), nicht zur gerade gewählten. **Kreuz** auf einer Quest öffnet sie: Die Mod
liest dann ihre Seite (Schwierigkeit, Belohnung, Text, Ziele), und die Führung der Mod folgt ihr („Ziel gesetzt:
…“).
- **Kapitel:** Das Logbuch ordnet die Quests in Kapitel; die Klassenquests stehen in einem eigenen (bei einem
  Schattenkrieger Kapitel 11). Beim Öffnen sagt die Mod, welches Kapitel gezeigt wird („Quests, Kapitel 11, 1 Quest,
  2 Kapitel, Steuerkreuz links: Kapitel wechseln“). **Steuerkreuz links** geht von den Quests auf die Kapitel,
  **hoch / runter** wechselt dort das Kapitel (es wird sofort gezeigt, die Mod nennt seine Quests: „Kapitel 1, 19
  Quests: Zurück!; Steuerabgaben; …“), **Steuerkreuz rechts** geht zurück in die Quests des gewählten Kapitels.
  Zeigt das Logbuch plötzlich nur noch wenige Quests, steht es auf einem anderen Kapitel.
- **Bücher:** Steuerkreuz hoch / runter wählt ein Buch; die Mod nennt es („Trolle, Monsterkunde, 3 von 4“) und liest
  es ganz vor. Kreuz liest das gewählte Buch noch einmal von vorn.
- **Statistik:** Beim Öffnen des Reiters sagt die Mod, was es gibt („Statistik, 16 Werte, 49 Erfolge, 3 erreicht,
  Punkte: 30“). **Steuerkreuz hoch / runter** liest die Einträge der Reihe nach (erst die Werte wie Stufe,
  Erfahrungspunkte, Überlebensbonus, Spielzeit, dann die Erfolge mit Beschreibung, Punkten und „nicht erreicht“),
  **Steuerkreuz rechts** springt zum ersten Erfolg, **links** zurück zum ersten Wert. R3 + L2 / R2 geht weiterhin
  ebenfalls durch die Liste, **R3 + L1 / R1** wechselt den Reiter, **R3 + Kreuz** wirkt wie Enter.

### Weltkarte mit dem Gamepad

L1 öffnet die Karte, Kreis schließt sie. Das Spiel hat dort ein Fadenkreuz in der Bildmitte: **R2 setzt die nächste,
L2 die vorige Markierung darunter** (L2 steht nicht in der Tastenleiste des Spiels), der linke Stick verschiebt die
Karte. Die Mod sagt die Markierung unter dem Fadenkreuz an, sobald die Karte steht („Questziel, Straßenüberfall,
Nordwesten, 105 Meter, 9 von 42“; Quests in denselben drei Formen wie mit der Tastatur: Fragezeichen ohne Namen,
Ausrufezeichen und Questziel mit dem Namen der Quest). Das Spiel geht mit R2/L2 nicht durch alle Markierungen, sondern
nur durch die, die es für anwählbar hält.

- **Kreuz allein** gehört dem Spiel: auf einem aktiven Teleporter oder Seelenstein reist man dorthin; auf einem
  Quest-Symbol verfolgt das Spiel die Quest im Kompass, und die Mod setzt zusätzlich das Ziel der Führung („Ziel
  gesetzt: Questziel, Straßenüberfall“). Eine eigene Markierung kann das Spiel nicht setzen.
- **R3 + Kreuz** setzt das Ziel der Führung auf die gewählte Markierung, ohne dass das Spiel etwas tut.
- **R3 + L1 / R1** wechselt die Gruppe (Alles, Quests, Händler und Lehrer, Reisen, Gegner, Gruppe), **R3 + L2 / R2**
  blättert in der Gruppe. Das ist die Liste der Mod mit allen Markierungen; das Fadenkreuz des Spiels bewegt sich
  dabei nicht, und Quest-Namen gibt es in dieser Liste mit dem Gamepad nicht.

## Einstellungen (`Sacred2A11y.ini`)

- `[Speech] Backend` = auto | nvda | sapi | log
- `[Speech] Language` = auto | de | en | fr | es | it | ru | pl | hu
- `[Menu] SpeakHover` = 1: auch sagen, worauf die Maus zeigt
- `[World] Directions` = compass (Himmelsrichtungen, Standard) | camera (vorn, links, hinten …)
- `[World] WallSounds` = 1 | 0, `[World] WallVolume` = 0–100 (Standard 60): Startwerte der Wände, bis das Menü
  „Barrierefreiheit“ eigene hat
- `[World] ExploreGuide` = 1 | 0: Erkundung von Höhlen beim Start an (Umschalt+G bzw. R3 + Steuerkreuz links schaltet um)
- `[A11y.Volumes]`: schreibt das Menü „Barrierefreiheit“ (`Master`, `All`, je Klang z. B. `Container=100` und
  `Container.On=1`)
- `[Sound] Volume` = 0–100 (Standard 80): Startwert der Gesamtlautstärke, bis das Menü eine eigene hat
- `[Sound] WorldSounds` = 1 | 0: Figuren, Gegner, Truhen, Gegenstände hörbar (Umschalt+V schaltet um)
- `[Sound] ObjectVolume` = 0 bis 200 (Standard 100): Startwert für die Lautstärke der Objekt-Klänge
- `[Update] Check` = 1 | 0: beim Start nach einer neuen Version der Mod fragen
- `[Debug] Log` = 0 | 1 | 2 (2 = ausführlich)

## Bei Problemen

`Sacred2A11y.log` im Spielordner (und die beiden vorigen Logs `.prev`, `.prev2`) sowie einen Dump
(Strg+Umschalt+F6) schicken.
