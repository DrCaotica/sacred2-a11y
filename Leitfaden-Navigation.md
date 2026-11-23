# Leitfaden: Navigation und lesbare Karte für blinde Spieler

Stand: 2026-11-08. Geschrieben aus der Arbeit am Diablo III Assist (D3 Assist). Der Leitfaden ist eine Vorlage für weitere
Begleit-Apps, vor allem für isometrische Action-Rollenspiele (ARPGs) wie Diablo III, Diablo IV, Diablo II Resurrected,
Path of Exile, Grim Dawn, Torchlight oder Last Epoch. Am Ende steht, was sich auf andere Arten von Spielen übertragen lässt.

Die Zahlen in diesem Text sind die Werte, die sich in Diablo III bewährt haben. Sie sind **Startwerte**: In einem anderen
Spiel muss man sie nachmessen, aber sie sind ein guter erster Versuch.

## Inhalt

1. Ziel und Grundsätze
2. Das Prinzip in drei Schichten
3. Schicht 1: die Daten des Spiels beschaffen
4. Koordinaten, Richtungen und Entfernungen
5. Die Karte lesbar machen
6. Die Navigation umsetzen
7. Die hörbare Ausgabe: Töne und Sprache
8. Bewegung und Klicks
9. Fahrplan für ein neues Spiel
10. Lektionen aus Diablo III
11. Übertragbarkeit auf andere Arten von Spielen
12. Anhang: Begriffe und Referenzdateien

---

## 1. Ziel und Grundsätze

Ziel ist, dass ein blinder Spieler sich in der Spielwelt genauso sicher bewegen kann wie ein sehender: wissen, wo er ist,
was um ihn herum ist, wo das nächste Ziel liegt und wie man dort hinkommt.

Daraus folgen die Grundsätze, die sich bewährt haben:

- **Gleiche Bedingungen, nicht mehr.** Die App sagt nur, was ein sehender Spieler auf dem Bildschirm oder auf der Karte
  sehen könnte. Kartenpunkte unter dem Nebel des Krieges bleiben verborgen, solange das Spiel sie nicht aufdeckt. Ausnahme
  sind Dinge, die das Spiel selbst überall zeigt, zum Beispiel die Markierung des Questziels.
- **Nur lesen.** Die App liest den Zustand des Spiels, sie verändert ihn nie. Kein Schreiben in den Speicher, kein
  Einschleusen von Code.
- **Der Spieler spielt selbst.** Die App führt, sie läuft nicht. Der Spieler entscheidet, wohin er geht und was er tut.
  Die App klickt nur dort, wo ein sehender Spieler mit der Maus klicken würde, und nur auf Tastendruck des Spielers.
- **Echte Spieldaten statt Schätzungen.** Wände, Wege und Namen kommen aus den Daten des Spiels, nicht aus geratener
  Geometrie oder aus Bildauswertung. Nur so ist die Führung genau genug, um mit Sehenden mitzuhalten.
- **Nur Änderungen ansagen.** Ein Ziel, ein Gebiet, eine Figur wird einmal genannt, wenn es neu ist, nicht bei jedem Lesen.
- **Richtungen so, wie der Spieler sie hört.** Richtungen werden auf den Bildschirm bezogen (siehe Abschnitt 4), damit
  Sprache, Töne und die eigene Steuerung dieselbe Sprache sprechen.

---

## 2. Das Prinzip in drei Schichten

Jede Begleit-App dieser Art besteht aus drei Schichten:

1. **Lesen** (spielspezifisch): Position des Helden, Figuren und Objekte, begehbare Flächen, Kartenmarkierungen, Namen,
   Menüs. Diese Schicht muss man für jedes Spiel neu bauen. Sie macht die meiste Arbeit.
2. **Modell** (spielunabhängig): Daraus entsteht eine Momentaufnahme der Welt. Darauf arbeiten die Wegsuche, die Auswahl
   der Ziele, die Liste der Kartenpunkte und das Radar. Diese Schicht lässt sich fast unverändert mitnehmen.
3. **Ausgabe** (spielunabhängig): Sprache über den Screenreader, Töne mit Richtung und Entfernung. Auch diese Schicht lässt
   sich mitnehmen.

### Die Lese-Schleife

Im Herzen steht eine Schleife, die etwa zehnmal pro Sekunde eine Momentaufnahme liest und an alle Module weitergibt. In
D3 Assist liest `ActorListReader` alle 100 ms, und `NpcSounds` verteilt die Aufnahme über das Ereignis `SnapshotRead`.

```
alle 100 ms:
    aufnahme = lese_welt()          // Held, Akteure, Marker, Welt-ID
    wenn aufnahme nicht lesbar:     // Ladebildschirm, Hauptmenü
        alle Führungstöne leise
        weiter
    für jedes modul in [Pin-Guide, Dungeon-Guide, Töne, Interaktion, Radar, ...]:
        modul.bei_aufnahme(aufnahme)
```

Wichtig dabei:

- **Eine Aufnahme, viele Module.** Jedes Modul arbeitet auf derselben Aufnahme. So widersprechen sich Ton und Sprache nie.
- **Langsames außerhalb der Schleife.** Teure Dinge (Namenstabellen durchsuchen, Szenen einlesen) laufen in einem eigenen
  Faden oder werden zwischengespeichert. Wenn ein Lesevorgang zu lange dauert, verstummen Töne, die auf frische Daten warten.
- **Debug-Log.** Jede Ansage, jedes gewählte Ziel und jeder Klick kommt mit Uhrzeit in eine Logdatei. Der Spieler kann sie
  schicken, wenn etwas nicht stimmt. Das ist der wichtigste Weg, Fehler zu finden, die nur im echten Spiel auftreten.

---

## 3. Schicht 1: die Daten des Spiels beschaffen

### Woher die Daten kommen können

Es gibt drei Wege, vom bequemsten zum mühsamsten:

1. **Eine offizielle Schnittstelle**, wenn das Spiel eine anbietet.
2. **Mods**: Spiele auf Unity (BepInEx, MelonLoader), Unreal oder mit eigener Mod-Unterstützung erlauben es, sich in den
   Spielcode einzuklinken. Dann bekommt man Objekte mit Namen und Positionen direkt und stabil über Updates hinweg.
3. **Speicher lesen**: Die App liest den Arbeitsspeicher des Spiels, wie es D3 Assist tut. Das geht fast immer, ist aber
   am aufwendigsten, und ein Update des Spiels kann Adressen verschieben.

**Achtung bei Online-Spielen mit Anti-Cheat:** Viele Anti-Cheat-Systeme verhindern das Speicherlesen oder werten es als
Betrug. Vor Beginn klären, ob das Spiel ein solches System hat und was der Hersteller erlaubt.

### Was man braucht (Checkliste)

Für die Navigation und die Karte braucht man diese Daten. Die Reihenfolge ist auch die sinnvolle Reihenfolge der Arbeit.

- **Position des Helden** (x, y, z) und die **Welt**, in der er steht (in D3 eine Welt-ID; ein Dungeon, eine Stadt und ein
  Gebäude sind jeweils eigene Welten).
- **Akteure**: alle Figuren, Monster, Objekte und Gegenstände in der Nähe, je mit:
  - eindeutiger ID, die stabil bleibt, solange es den Akteur gibt
  - Typ (Spieler, Monster/Figur, Objekt, Gegenstand), Team (feindlich oder freundlich)
  - Position und Welt
  - Art des Objekts (Tür, Portal, Wegpunkt, Truhe, Schrein ...)
  - Zustand (Tür offen oder zu, Truhe geöffnet, gesperrt)
  - Hinweis auf eine Quest (zum Beispiel das Ausrufezeichen über dem Kopf)
  - ein Schlüssel für den Namen (in D3 die SNO-Nummer)
- **Begehbarkeit**: Wo kann der Held laufen? In ARPGs ist die Welt meist aus Kacheln oder Szenen zusammengesetzt, und jede
  hat ein Raster begehbarer Felder (in D3 eine NavMesh aus Feldern von 2,5 Einheiten). Das ist die Grundlage der Wegsuche.
- **Nebel des Krieges**: Welche Teile der Karte hat der Spieler schon aufgedeckt? Damit filtert man Kartenpunkte und weiß,
  wohin man noch erkunden muss.
- **Kartenmarkierungen**: Questziele, Wegpunkte, Ausgänge, beschriftete Orte. Oft kennt der Server diese Ziele lange
  bevor das Gebiet geladen ist.
- **Namen**: die Texte, die das Spiel anzeigt, in der Sprache des Spielers. Meist liegen sie in Texttabellen und werden
  über einen Schlüssel oder einen Hash gefunden.
- **Kamera**: Blickrichtung und Zoom, damit man Weltkoordinaten in Bildschirmpunkte umrechnen kann.
- **Benutzeroberfläche**: welche Fenster offen sind (Karte, Inventar, Dialog), damit die App weiß, ob gerade gespielt wird
  oder ein Menü die Tasten hat.

### Wie man die Daten findet (Speicherlesen)

- **Differenzsuche**: Den Helden bewegen und nach Werten suchen, die sich passend ändern. So findet man die Position.
- **Zeiger zurückverfolgen**: Von einem gefundenen Wert zur Struktur, die ihn hält, und von dort zum festen Einstieg im
  Programm (eine Adresse relativ zum Modul). Nur so überlebt der Fund einen Neustart.
- **Bekannte Strukturen nutzen**: Für viele Spiele hat die Modding- oder Bot-Szene schon dokumentiert, wie Akteure,
  Attribute oder Szenen aufgebaut sind. Das ist eine gute Starthilfe, muss aber am aktuellen Spiel geprüft werden.
- **Ein eigenes Werkzeug**: D3 Assist hat dafür `tools/D3MemScan`, ein Kommandozeilenprogramm, das nur liest und einzelne
  Teile ausgibt (Akteure, Marker, Attribute, Menüs, Namen). Damit prüft man eine Vermutung live, bevor man sie in die App
  einbaut.
- **Alles aufschreiben**: Jede gefundene Adresse, jedes Feld, jeder Fehlversuch kommt in eine Notiz (in D3 Assist der
  Ordner `research/`). Ohne das findet man nach drei Wochen nichts mehr wieder.

### Fallstricke beim Lesen

- **Reste anderer Welten**: Listen enthalten oft noch Akteure aus der Welt, die man gerade verlassen hat. Immer nach der
  Welt des Helden filtern.
- **Phantome auf der Karte**: Die Markerliste kann Figuren enthalten, die gar nicht in der Welt stehen (ein Begleiter, der
  noch nicht da ist). In D3 gilt ein Marker in der Nähe nur, wenn auch ein Akteur mit derselben SNO dort steht.
- **Wiederverwendete Puffer**: Am Ende eines Puffers stehen oft alte Bytes. Nur so viel lesen, wie die Längenangabe sagt.
- **Namen laden spät**: Die Texttabellen sind nach dem Start eventuell erst nach Sekunden gelesen. Bis dahin keinen
  internen Namen vorlesen ("A1 UniqueVendor Fence InTown 01"), lieber schweigen oder später nachholen.
- **Platzhalter**: Spiele enthalten Texte wie "[TBD]" oder "!!Missing!!". Diese nie vorlesen; besser ein allgemeines Wort
  ("Tor", "Tür").
- **Die Welt-ID hinkt hinterher**: Beim Wechsel durch eine Tür springt die Position oft einen Lesevorgang früher als die
  Welt-ID (in D3 bis zu 1,6 Sekunden).

---

## 4. Koordinaten, Richtungen und Entfernungen

### Bildschirmkompass bei fester Kamera

In den meisten isometrischen ARPGs dreht sich die Kamera nicht. Dann ist "oben auf dem Bildschirm" immer dieselbe Richtung,
und man kann sie als **Norden** benutzen. Der Spieler steuert mit den Pfeiltasten auch nach Bildschirmrichtungen; deshalb
passen Ansage und Steuerung zusammen: "Nordost" heißt "Pfeil hoch und Pfeil rechts".

Die Weltachsen liegen dabei meist um 45 Grad gedreht zum Bildschirm. In Diablo III gilt:

```
dx = ziel.x - held.x
dy = ziel.y - held.y
rechts = (dy - dx) / √2         // Anteil nach rechts auf dem Bildschirm
oben   = -(dx + dy) / √2        // Anteil nach oben auf dem Bildschirm
sektor = runde(atan2(rechts, oben) / 45°) mod 8
richtung = ["Nord", "Nordost", "Ost", "Südost", "Süd", "Südwest", "West", "Nordwest"][sektor]
```

Die Vorzeichen muss man in jedem Spiel einmal ausprobieren: den Helden nach oben laufen lassen und schauen, wie sich x und
y ändern.

Wichtig: **Dasselbe Paar (rechts, oben)** steuert die Sprache, das Panorama der Töne und die Tonhöhe. So sagen Ton und
Sprache immer dasselbe.

### Entfernungen

- In D3 entspricht eine Einheit ungefähr einem Meter. Die App sagt deshalb "Meter". Der Held rennt etwa 30 Einheiten pro
  Sekunde.
- Rundung: unter 20 Metern genau, darüber auf 5 Meter. Unter 2 Metern "hier".
- Ansage-Muster: **Name, Richtung, Entfernung**, zum Beispiel "Truhe, West, 55 Meter".

### Von der Welt zum Bildschirm

Für Klicks (eine Figur ansprechen, eine Tür öffnen) muss man einen Weltpunkt in einen Bildschirmpunkt umrechnen. Bei einer
festen Kamera ist das eine lineare Rechnung, die man einmal misst:

```
x = Breite/2 + rechts * px_pro_einheit_x
y = Höhe/2  - (oben * px_pro_einheit_y + höhe_z * px_pro_einheit_z + fußversatz + anhebung)
```

In D3 bei 1080 Bildpunkten: 17,2 Bildpunkte pro Einheit waagerecht, 11,5 senkrecht (der Boden ist schräg gesehen und
daher gestaucht), 12,8 pro Einheit Höhe, Fußversatz 34 Bildpunkte; alles mit der Fensterhöhe skaliert. Gemessen wurde das,
indem die App den Helden zu 24 bekannten Punkten laufen ließ und die Abweichung ausrechnete.

- **Anhebung**: Man klickt nicht auf die Füße, sondern auf den Körper: bei Figuren 40 Bildpunkte höher, bei Objekten 15.
- **Zoom**: Wenn das Spiel einen Zoom hat, stimmt die Rechnung nur in der normalen Stellung. Zoom aus dem Speicher lesen
  und den Spieler warnen oder die Werte umschalten.

---

## 5. Die Karte lesbar machen

Ein sehender Spieler schaut auf die Karte und sieht auf einen Blick, wo Händler, Wegpunkte, Ausgänge und Questziele sind.
Für einen blinden Spieler wird daraus eine **Liste von Punkten**, die er mit den Pfeiltasten durchgeht.

### Schritt 1: Punkte sammeln

Quellen in Diablo III (`src/D3Assist/MapPoints.cs`):

- **Markerliste**: die Figuren, die die Karte mit oder ohne Symbol zeichnet (Händler, Schmied, Begleiter ...).
- **Servermarker**: Questziele und beschriftete Orte (Gebäudetüren, Eingänge zu Dungeons).
- **Objekte aus der Akteurliste**: Wegpunkte, Portale, Schreine, Brunnen, Türen. Diese haben in D3 keinen eigenen Marker.
- **Gebietsgrenzen**: Wo zwei Gebiete ohne Tür aneinanderstoßen, entsteht ein Punkt "Durchgang" (`AreaBorders.cs`).
- **Besuchte Gebiete**: Gebiete, die über eine bekannte Tür erreichbar sind.

### Schritt 2: einordnen

Jeder Punkt bekommt eine Art (in D3 `MapPointKind`): Hauptquest, Nebenquest, Wegpunkt, Portal, Stadtportal, Tür, besuchtes
Gebiet, Händler, Schmied, Juwelier, Mystikerin, Truhe (Lager), Garderobe, Begleiter, Heiler, Heilbrunnen, Schrein, Figur.

Die Art kommt aus dem Kartensymbol, aus der Objektart oder als Notlösung aus dem internen Namen ("Shrine", "HealthWell").

Arten werden zu **Gruppen** zusammengefasst, die immer in derselben Reihenfolge stehen: Quests, Wegpunkte, Durchgänge,
besuchte Gebiete, Händler, Handwerker, Dienste, Begleiter, Heilung, Schreine, Figuren.

### Schritt 3: benennen

Die Namensfindung ist eine Kette; das erste Ergebnis gewinnt (`src/D3Assist.Memory/World/GameNames.cs`):

1. Der angezeigte Name aus den Texttabellen des Spiels.
2. Bei einem Portal oder Questziel: die Beschriftung des Servermarkers an derselben Stelle ("Friedhof der Verlassenen").
3. Bei einem Questziel ohne Beschriftung: der Name der Figur oder des Objekts, das dort steht (bis 10 bis 12 Einheiten
   entfernt), zum Beispiel "Questziel: Haedrig Eamon".
4. Bei einer Stellvertreter-Figur ("Leah_AdriaCellar"): der Name vor dem Unterstrich.
5. Allgemeine Wörter: "Dorfbewohner", "Tor", "Tür".
6. Nichts gefunden: Figuren ohne Namen fallen weg; bei Zielen nur die Art ("Wegpunkt", "Questziel").

Texte werden von Steuerzeichen befreit (`{d}`, `[fsc]`), Platzhalter werden verworfen.

### Schritt 4: filtern und Dubletten zusammenlegen

- Nur Punkte in der Welt des Helden.
- Nur aufgedeckte Punkte (Nebel des Krieges). Questziele und besuchte Gebiete bleiben immer. Ist der Nebel nicht lesbar,
  bleibt alles.
- Zwei Punkte innerhalb von 5 Einheiten sind einer.
- Jeder Punkt hat einen **stabilen Schlüssel** (aus seiner ID oder seinem Marker), damit Auswahl und Pin bei der nächsten
  Lesung erhalten bleiben.

### Schritt 5: ordnen und vorlesen

- Gruppen in fester Reihenfolge, innerhalb der Gruppe die nächsten zuerst.
- Bedienung in D3 (`src/D3Assist.Ui/MapMenu.cs`): Die Liste ist aktiv, sobald die große Karte offen ist (Tab).
  Links und Rechts wechseln die Gruppe, Hoch und Runter gehen durch die Punkte, beides läuft im Kreis.
- Beim Öffnen und Gruppenwechsel: Gruppe und Anzahl, dann der erste Punkt: "Händler, 3 Punkte. Tashun der Bergmann,
  Nordost, 40 Meter".
- Ein Punkt: Name, die Art nur wenn die Gruppe sie nicht schon sagt, dann Richtung und Entfernung.
- Enter setzt einen **Pin** auf den Punkt (siehe Abschnitt 6).

### Gebiete, Städte und Gebäude

- **Gebiet betreten**: Den Gebietsnamen aus der Oberfläche lesen (in D3 der Name über der Minikarte) und ansagen, aber erst
  wenn er 1,5 Sekunden stabil ist, und nicht, wenn man nur ins vorige Gebiet zurückkehrt ("Neu-Tristram betreten").
- **Stadt erkennen**: in D3 an Szenen ohne Nebel des Krieges, an bekannten Gebiets-IDs oder an einer Lagertruhe.
- **Gebäude erkennen**: eine Welt mit höchstens 2 Szenen, betreten bis 3 Sekunden nach dem Aufenthalt in der Stadt.
- **Türen lernen**: Jeder Weltwechsel verrät eine Tür: das nächste Portal an der Stelle, an der der Held **vor** dem
  Positionssprung stand. Diese Türen bilden ein kleines Netz, über das man später Ziele in anderen Welten erreicht.

---

## 6. Die Navigation umsetzen

### 6.1 Die Begehbarkeitskarte

Aus allen bekannten Szenen entsteht eine Menge begehbarer Felder (`src/D3Assist.Navigation/WalkMap.cs`):

- Feldgröße: die des Spiels (in D3 2,5 Einheiten).
- Neu aufbauen nur, wenn sich die Menge der Szenen ändert, höchstens einmal pro Sekunde.
- **Szenen behalten**: Das Spiel entlädt Szenen hinter dem Helden. Die App merkt sich alle schon gesehenen (`SceneAtlas.cs`),
  damit die Karte nie schrumpft.
- **Randfelder**: begehbare Felder am Rand einer Szene, hinter dem noch keine Szene bekannt ist. Sie sind die Grenze des
  Bekannten und das Ziel beim Erkunden.
- **Geschlossene Türen** blockieren in D3 die Felder nicht; man muss sie aus dem Zustand der Akteure darüberlegen.

### 6.2 Die Wegsuche

A-Stern auf dem Raster:

- 8 Nachbarn, schräge Schritte kosten √2, Schätzung mit dem Oktil-Abstand.
- Ein schräger Schritt nur, wenn beide Nachbarfelder daneben begehbar sind, sonst schneidet der Weg Wandecken.
- Abbruch nach einer Höchstzahl von Schritten (in D3 300 000; eine ganze Stadt sind etwa 50 Szenen).
- Start und Ziel auf blockiertem Feld (der Held an der Wand, eine Figur auf ihrem eigenen Feld): auf das nächste begehbare
  Feld innerhalb von 6 Feldern ausweichen.
- **Glätten**: Vom aktuellen Punkt zum am weitesten entfernten späteren Punkt springen, zu dem eine freie Linie führt (alle
  0,5 Einheiten ein begehbares Feld). So entsteht ein Weg aus wenigen geraden Stücken.
- Optional: zerbrechliche Hindernisse (Kisten, Fässer) erst umgehen, notfalls durch sie hindurch.

### 6.3 Dem Weg folgen

Der Weg wird nicht Punkt für Punkt abgearbeitet. Stattdessen (`src/D3Assist.Navigation/PathFollower.cs`):

```
bei jeder aufnahme:
    position = held auf den weg projizieren (nur bis 15 einheiten hinter der letzten stelle suchen)
    zielpunkt = punkt 6 einheiten weiter vorne auf dem weg
    abweichung = abstand des helden vom weg
    restweg = länge des wegs ab position
    wenn abweichung > 12 oder szenen geändert oder ziel bewegt (> 1 einheit):
        weg neu berechnen
    ton auf zielpunkt richten, takt nach restweg
```

- **Vorausschauen statt Knoten anzielen**: Wer an einem Knoten 5 Einheiten seitlich vorbeiläuft, "erreicht" ihn nie und
  würde zurückgezogen.
- **Toleranz passend zur Laufgeschwindigkeit**: 6 Einheiten Abweichung führten in D3 zu drei neuen Wegen pro Sekunde und
  einem springenden Ton; 12 funktionieren.
- **Kein Weg gefunden**: in gerader Linie zum Ziel führen und es nach kurzer Zeit neu versuchen (0,5 bis 2 Sekunden).

### 6.4 Ankommen

- Innerhalb von 8 Einheiten gilt ein Ziel als erreicht: Ankunftsklang und "Angekommen: Name".
- Erst wenn der Held sich weiter als 16 Einheiten entfernt, wird es wieder scharf. Ohne diesen Abstand klingelt es ständig.
- Portale können neben der begehbaren Fläche liegen (in D3 bis 25 Einheiten dahinter und tiefer): Bis 30 Einheiten braucht
  ein Portal keinen Weg.

### 6.5 Zwei Arten der Führung: Pin und Guide

**Pin** (in D3 Taste K zum Abfragen, `src/D3Assist/PinGuide.cs`): Der Spieler wählt auf der Karte ein Ziel und setzt mit
Enter einen Pin. Ein Ton führt ihn dorthin.

- Bewegt sich das Ziel (eine Figur), wandert der Pin mit.
- Ein Pin auf dem Hauptquestziel springt zum nächsten Questziel, wenn das alte erledigt ist ("Neues Questziel").
- Liegt das Ziel in einer anderen Welt, führt der Pin zur Tür dorthin: zuerst über einen gespeicherten Plan der Durchgänge
  nach Gebiet (`PassagePlan.cs`), dann über in dieser Sitzung gelernte Türen, sonst zum nächsten Portal.
- K sagt den Pin an: "Pin: Schmied, Nordost, 35 Meter". Ist der Weg mindestens 1,3-mal so lang wie die Luftlinie, sagt K den
  Weg: "Weg 640 Meter, zuerst Nordwest 25 Meter, dann Süd".

**Guide** (in D3 Taste H, `src/D3Assist/DungeonGuide.cs`): Die App wählt das Ziel selbst, wie ein Mitspieler, der den Weg
kennt. Reihenfolge:

1. Hauptquestziel
2. Nebenquestziel
3. Bossportal
4. ein Ausgang, aber nicht der, durch den der Held hereinkam
5. Erkunden: zum nächsten unerforschten Rand, bevorzugt in Richtung eines bekannten, aber noch unerreichbaren Ziels

Regeln, die sich in D3 als nötig erwiesen haben:

- Ein Ausgang innerhalb von 40 Einheiten vom Eintrittspunkt der Welt ist der Weg zurück und fällt weg.
- Ein Ausgang, der nach einem schon besuchten Gebiet benannt ist, führt zurück und fällt weg.
- In der Stadt zählen Gebäudetüren nicht als Ausgang, nur die Grenzen zu anderen Gebieten.
- **Questziel bekannt, aber noch kein Weg** (das Gebiet ist noch nicht geladen): nicht zu einem Ausgang ausweichen, sondern
  in Richtung des Ziels erkunden.
- Ein Questziel innerhalb von 150 Einheiten ohne Weg: in gerader Linie hinführen.
- **Erkundet** ist, wo der Held war (Zellen von 20 Einheiten um ihn herum) **oder** was der Nebel des Krieges des Spiels als
  aufgedeckt zeigt. Das eigene Gedächtnis der App geht beim Neustart verloren, das des Spiels nicht.
- In Städten und Gebäuden: Liegt das Questziel in einer anderen Welt, über das Netz der gelernten Türen dorthin führen.
- Das Ziel jede Sekunde neu wählen, aber nur ansagen, wenn es wirklich ein anderes ist. Weiter erkunden von Rand zu Rand
  ist ein und dasselbe und wird nicht jedes Mal angesagt.

### 6.6 Das Radar: was direkt vor einem liegt

Der Guide sagt, wohin es geht. Das Radar sagt, was direkt um einen herum ist: Wand, Tür, freier Gang
(`src/D3Assist.Radar/`, angebunden über `src/D3Assist/RadarBridge.cs`).

- Vier Strahlen entlang der Bildschirmrichtungen (oben, unten, links, rechts).
- Ein kleines Raster um den Helden (Zellen von 1 Einheit), gefüllt aus den begehbaren Feldern; nicht geladene Flächen sind
  "unbekannt", geschlossene Türen werden als Tür eingezeichnet.
- Pro Strahl eine Breitensuche nach vorn mit etwas seitlichem Spiel. Ergebnis:
  - **Ausgang**: der Gang führt ins Unbekannte, in eine andere Szene oder durch eine Tür
  - **Wand** oder **Tür**: der Gang endet nach wenigen Feldern
  - **Frei**: der Gang reicht weit
  - dazwischen bleibt die alte Meldung (Hysterese gegen Flackern)
- Eine Meldung muss sich bestätigen, bevor sie klingt; höchstens alle 500 ms ein Ton.
- In Städten aus, auf Wunsch des Spielers.

---

## 7. Die hörbare Ausgabe: Töne und Sprache

### Der Führungston (Ping)

`src/D3Assist.Audio/GuidePingPlayer.cs`:

- Kurzer Ton (620 Hz, 80 ms), der sich wiederholt und auf den Vorausschau-Punkt zielt.
- **Panorama** = der Rechts-Anteil der Richtung (einfaches Stereo genügt).
- **Tonhöhe**: tiefer, wenn das Ziel hinter dem Helden liegt (bis 0,75, eine Quarte tiefer). 6 Prozent waren nicht hörbar;
  bei Stereo ohne Raumklang braucht man einen deutlichen Unterschied zwischen vorn und hinten.
- **Takt**: schneller, je näher; von 160 ms (nah) bis 1200 ms (weit). Gemessen am **Restweg**, nicht an der Luftlinie.
- Verstummt von selbst, wenn er eine Sekunde lang nicht neu ausgerichtet wurde (veraltete Daten, Ladebildschirm).
- Ankunft: ein eigener, mittiger Klang (Quinte und Oktave).

### Töne für Arten von Dingen

- **Figuren** (`NpcCuePlayer.cs`): ein Klopfen bei den zwei nächsten ansprechbaren Figuren, mit Richtung, Takt nach
  Entfernung; Figuren weit über oder unter dem Helden zählen nicht.
- **Objekte** (`ObjectSounds.cs`): eigene Klänge für Truhe, Bücherregal, andere Behälter, geschlossene Tür; höchstens 4
  gleichzeitig, nur erreichbare, verstummen nach dem Öffnen.
- **Quest- und Ereignisobjekte**: ein eigener Klang, auch durch Wände und weiter hörbar, vor den anderen.
- **Portale und Gegenstände**: Dauerschleifen, die mit der Entfernung leiser werden.

### Sprache

- Über die Schnittstelle des Screenreaders (in D3 NVDA, mit Braille).
- **Einmal sagen**: Ziele nur bei Änderung, "nichts zu führen" nur einmal, Begleiter nur einmal pro Art.
- **Entprellen**: Gebietsnamen und Ziele erst, wenn sie stabil sind.
- **Unterbrechen nur, wenn nötig**: Die Ansage auf Tastendruck (K, W) unterbricht; Hintergrundansagen reihen sich ein.
- **Was das Spiel schon sagt, nicht doppeln**: Vertonte Dialoge werden nicht vorgelesen.
- **Abfrage auf Tastendruck** ist oft besser als ständige Ansagen: K sagt das Ziel, wenn der Spieler es wissen will.

---

## 8. Bewegung und Klicks

ARPGs werden meist mit der Maus gesteuert: Man klickt dorthin, wo der Held hinlaufen soll. Für blinde Spieler übersetzt die
App Pfeiltasten oder den linken Stick (`src/D3Assist.Input/HeroMovement.cs`):

- Alle 30 ms setzt die App die Maus auf einen Punkt in der gewünschten Richtung vor den Füßen des Helden und hält dabei die
  Taste des Spiels für **Zwangsbewegung** (in D3 auf F8 gelegt). So läuft der Held, ohne etwas anzuklicken.
- Die Reichweite wächst: zuerst 2,5 Einheiten, nach einer halben Sekunde 12. Vor dem Loslassen kurz auf 1 Einheit, weil der
  Held sonst bis zum zuletzt angezielten Punkt weiterläuft.
- Die Richtung gilt auf dem Boden: Die gestauchte Bildschirmhöhe wird ausgeglichen, sonst läuft "rechts" schräg.
- Ansprechen (W in D3, `src/D3Assist/NpcInteraction.cs`): Die App wählt das nächste ansprechbare Ziel in Reichweite, sagt
  seinen Namen und klickt auf Tastendruck auf seinen Körper. Gegenstände am Boden gehen Truhen vor.

Das ist kein automatisches Spielen: Der Spieler drückt jede Bewegung und jede Aktion selbst.

---

## 9. Fahrplan für ein neues Spiel

Jeder Schritt hat ein "fertig, wenn", das man im echten Spiel prüft, mit dem Debug-Log als Beleg.

1. **Position und Welt lesen.**
   Fertig, wenn: Ein Werkzeug gibt beim Laufen die richtigen Koordinaten aus und die Welt-ID ändert sich beim Durchschreiten
   einer Tür.
2. **Richtungen und Entfernungen.**
   Fertig, wenn: Die App sagt zu einem festen Punkt Richtung und Entfernung, und "Nordost" stimmt mit Pfeil hoch und
   Pfeil rechts überein.
3. **Bewegung mit Pfeiltasten.**
   Fertig, wenn: Der Held läuft in alle acht Richtungen gerade, ohne Abweichung.
4. **Akteure lesen.**
   Fertig, wenn: Figuren, Türen, Truhen und Portale in der Nähe mit Art und Position erscheinen, ohne Reste anderer Welten.
5. **Namen.**
   Fertig, wenn: Alle angesagten Namen sind die, die das Spiel anzeigt, in der Sprache des Spielers; keine internen Namen,
   keine Platzhalter.
6. **Ansprechen.**
   Fertig, wenn: Eine Taste sagt das nächste Ziel an und klickt es zuverlässig an (Welt-zu-Bildschirm stimmt).
7. **Kartenpunkte als Liste.**
   Fertig, wenn: Die Liste zeigt dieselben Punkte wie die Karte für Sehende, gefiltert durch den Nebel, nach Gruppen und
   Entfernung geordnet.
8. **Pin mit Ton, noch ohne Weg** (Luftlinie).
   Fertig, wenn: Der Ton führt im offenen Gelände sicher zum Ziel und meldet die Ankunft.
9. **Begehbarkeit lesen.**
   Fertig, wenn: Ein Abbild der begehbaren Felder stimmt mit den Wänden im Spiel überein (zum Beispiel an einer bekannten
   Stelle Feld für Feld geprüft).
10. **Wegsuche und Folgen.**
    Fertig, wenn: Der Ton führt um Ecken und durch verwinkelte Gänge, ohne zu springen.
11. **Guide.**
    Fertig, wenn: Der Guide führt durch ein ganzes Dungeon zum Questziel oder zum Ausgang, ohne zurückzuführen.
12. **Radar.**
    Fertig, wenn: An Wänden, Türen und Abzweigungen klingt der richtige Ton in die richtige Richtung.

Danach: Gebiete ansagen, Städte und Gebäude erkennen, Türen lernen, Töne für Arten von Dingen.

---

## 10. Lektionen aus Diablo III

1. **Szenen laden spät, Ziele sind früh bekannt.** Der Server kennt Questziel und Ausgänge vom ersten Moment, das Gelände
   lädt erst 200 bis 500 Einheiten vorher. Den Fall "Ziel bekannt, noch kein Weg" von Anfang an einplanen.
2. **Der Zoom zerstört jede Umrechnung.** Die senkrechte Skala war gezoomt doppelt so groß. Zoom lesen und darauf reagieren.
3. **Kleine Messfehler haben große Folgen.** Ein Fußversatz von 21 statt 34 Bildpunkten ließ "rechts" um 24 Grad schräg
   laufen; nach der Korrektur stimmten alle Richtungen auf 0,3 Grad, und auch Ansprechen und Angriffe wurden besser.
4. **Vorausschauen, nicht Knoten anzielen.**
5. **Toleranzen zur Geschwindigkeit passend wählen.**
6. **Portale liegen manchmal neben der begehbaren Fläche.**
7. **Geschlossene Türen blockieren die Felder nicht.**
8. **Die Welt-ID hinkt der Position hinterher.** Türen aus der Lesung vor dem Sprung lernen.
9. **Das Gedächtnis des Spiels nutzen** (Nebel des Krieges), nicht nur das eigene.
10. **Kurze Tastendrücke laufen zu weit.** Mit nahem Ziel beginnen und mit einem Punkt direkt vor dem Helden bremsen.
11. **Lesegeschwindigkeit beobachten.** Eine langsame Namenssuche bremste die ganze Schleife, und Töne verstummten.
12. **Vorn und hinten deutlich unterscheiden** (Tonhöhe 0,75).
13. **Nicht wiederholen.** Begleiter bekommen in jedem Gebiet eine neue ID; nach Art merken, nicht nach ID.
14. **Unsichtbare Markierungen sind keine Ziele.** Wegweiser und Punktmarkierungen unter einem Questmarker wurden als
    "Questobjekt" angesagt.
15. **Was der Spieler im Log meldet, ist Gold wert.** Fast jeder dieser Punkte wurde aus einem Log gefunden, nicht am
    Schreibtisch.

---

## 11. Übertragbarkeit auf andere Arten von Spielen

Die Schichten 2 und 3 (Modell und Ausgabe) gelten überall. Was sich ändert:

### Andere isometrische ARPGs

Fast alles gilt direkt. Unterschiede liegen in der Datenbeschaffung (andere Engine, andere Strukturen), manchmal in einer
drehbaren Kamera (dann siehe unten) und in der Art, wie die Welt zusammengesetzt ist (Kacheln, Szenen, offene Gebiete).
Diablo IV etwa hat ebenfalls Szenen mit Begehbarkeitsrastern.

### 2D-Spiele (von oben oder von der Seite)

Einfacher: Das Raster ist oft die Spielwelt selbst. Bei Seitenansicht kommen Sprünge und Leitern dazu; die Wegsuche braucht
dann Kanten für "springen" und "fallen" statt nur 8 Nachbarn.

### Dritte Person und Ich-Perspektive (3D)

- **Freie Kamera**: "Oben auf dem Bildschirm" ist keine feste Richtung mehr. Richtungen relativ zur Blickrichtung angeben
  ("rechts vorne") oder in Grad ("30 Grad rechts"). Der Führungston passt hier sogar besser, mit echtem Raumklang (HRTF).
  Statt eines Punkts vor dem Helden führt man durch Drehen: "dreh dich, bis der Ton mittig ist, dann geradeaus".
- **Höhe**: Treppen, Brücken, Ebenen übereinander. Ein flaches Raster reicht nicht; besser das Navmesh des Spiels, mit dem
  seine eigenen Gegner laufen, falls man an die Daten kommt.
- **Steuerung**: Der Spieler läuft mit Tastatur oder Stick selbst; die App klickt nicht.

### Offene Welten

Die Wegsuche braucht Ebenen: grob über große Gebiete, fein in der Nähe. Die Kartenliste wird lang; dann helfen Filter
nach Gruppe und Entfernung und eine Suche nach Namen.

### Grenzen

- Ohne Zugang zu den echten Daten (Anti-Cheat, verschlüsselte Strukturen) bleibt nur die Bildauswertung. Die ist deutlich
  ungenauer und erreicht nicht die gleichen Bedingungen, die das Ziel dieses Leitfadens sind.
- Bei Spielen gegen andere Spieler darf die App nichts verraten, was ein Sehender nicht sieht.

---

## 12. Anhang

### Begriffe

- **Akteur**: alles, was in der Welt steht: Held, Figur, Monster, Objekt, Gegenstand.
- **ACD / RActor**: in Diablo III die beiden Speicherstrukturen eines Akteurs (Spielwerte und Darstellung).
- **SNO**: in Diablo III die Nummer einer Spieldatei (Akteur, Szene, Gebiet). Über sie findet man interne Namen.
- **Gizmo**: in Diablo III ein benutzbares Objekt (Tür, Portal, Truhe, Schrein, Wegpunkt).
- **Szene**: ein Stück der Welt mit eigenem Begehbarkeitsraster; Dungeons sind aus Szenen zusammengesetzt.
- **Marker**: ein Eintrag, den die Karte zeichnet (Figur, Questziel, beschrifteter Ort).
- **Nebel des Krieges**: die noch nicht aufgedeckten Teile der Karte.
- **Pin**: ein vom Spieler gewähltes Ziel.
- **Guide**: die Führung zu einem von der App gewählten Ziel.
- **Vorausschau-Punkt**: der Punkt ein Stück weiter vorn auf dem Weg, auf den der Ton zielt.

### Referenzdateien in D3 Assist

Wer eine Stelle nachlesen will, findet sie hier. Hinweis: `src/D3Assist.Navigation/README.md` und
`src/D3Assist.Radar/README.md` beschreiben noch den Vorgänger für Diablo IV (Räume, Kacheln). In D3 Assist sind davon nur
`WalkMap`, `PathFollower` und das Radar im Einsatz.

- Daten lesen: `src/D3Assist.Memory/World/ActorListReader.cs`, `src/D3Assist/SceneAtlas.cs`, `src/D3Assist/FogOfWar.cs`,
  `src/D3Assist.Memory/World/GameNames.cs`
- Notizen zum Speicher: `research/actors.md`, `research/scenes.md`, `research/map.md`, `research/dungeons.md`
- Karte: `src/D3Assist/MapPoints.cs`, `src/D3Assist/AreaBorders.cs`, `src/D3Assist.Ui/MapView.cs`,
  `src/D3Assist.Ui/MapMenu.cs`, `src/D3Assist/AreaAnnouncer.cs`, `src/D3Assist/TownTracker.cs`
- Navigation: `src/D3Assist.Navigation/WalkMap.cs`, `src/D3Assist.Navigation/PathFollower.cs`,
  `src/D3Assist/PinGuide.cs`, `src/D3Assist/DungeonGuide.cs`, `src/D3Assist/PassagePlan.cs`,
  `src/D3Assist/BreakableProps.cs`
- Radar: `src/D3Assist.Radar/`, `src/D3Assist/RadarBridge.cs`
- Töne: `src/D3Assist.Audio/GuidePingPlayer.cs`, `src/D3Assist.Audio/NpcCuePlayer.cs`, `src/D3Assist/ObjectSounds.cs`
- Bewegung und Klicks: `src/D3Assist.Input/HeroMovement.cs`, `src/D3Assist/NpcInteraction.cs`
- Werkzeug: `tools/D3MemScan`
- Grundsätze: `docs/principles.md`; Verlauf und Entscheidungen: `STATUS.md`
