# Texte der Mod und Übersetzungen (Regeln für den Code)

Die Mod spricht Deutsch, Englisch, Französisch, Spanisch, Italienisch, Russisch, Polnisch und Ungarisch
(`src/lang.h`). Im Code steht jeder Text auf Deutsch und Englisch; die anderen Sprachen stehen in `lang/<code>.po`
(in die DLL eingebaut). Schlüssel ist der englische Text. `tools/i18n.py` sammelt die Texte aus `src/`:

    python -I tools/i18n.py update   # neue Texte in alle Kataloge (leer), weggefallene raus
    python -I tools/i18n.py check    # Fehlendes, falsche Platzhalter -> Exit 1
    python -I tools/i18n.py todo fr  # noch nicht übersetzte Texte als JSON

## Regeln

1. **Jeder gesprochene Text** geht durch `Lang::tr("deutsch", "english")`, `Lang::trc("kontext", "de", "en")` oder
   `Lang::plural(n, "de eins", "en one", "de viele", "en many")`. Beide Texte sind **String-Literale direkt im Aufruf**
   (keine Variablen, keine Ausdrücke), sonst findet `i18n.py` sie nicht. Log-Texte (`LOG(...)`) bleiben Englisch und
   gehen nicht durch `tr`.
2. **Ganze Sätze statt Bruchstücke.** Wo ein Satz aus Wörtern und Werten zusammengesetzt wird, steht er als eine
   Vorlage mit Platzhaltern im Text, damit jede Sprache ihre Wortstellung hat:
   `Lang::format(Lang::tr("{} genommen. Noch {}", "{} taken. {} left"), name, left)`.
   Positionsplatzhalter `{0}`, `{1}` nur, wenn nötig. Formatangaben wie `{:.0f}` gehen auch.
   Reine Aufzählungen ohne Grammatik (`"{}, {}"`, Name + Richtung + Entfernung) dürfen mit `std::format` bleiben.
3. **Zahl + Hauptwort** mit `Lang::plural`: `Lang::format(Lang::plural(n, "{} Gegner", "{} enemy", "{} Gegner",
   "{} enemies"), n)`. Russisch/Polnisch haben drei Formen, das regelt der Katalog.
4. **„N von M“** immer als `Lang::format(Lang::tr("{} von {}", "{} of {}"), i, n)`.
5. **Tabellen** mit Deutsch und Englisch: die beiden Texte mit `L10N("de", "en")` markieren, gelesen mit
   `Lang::tr(row.de, row.en)`.
6. **Kein `Lang::german()`** für Wörter und keine Paare `de[]`/`en[]`: alles über `tr`. Zahlen mit Nachkommastellen
   über `Lang::number(wert, stellen)` (Komma außer im Englischen).
7. **Namen immer wie im Spiel**, in jeder Sprache (Wunsch des Spielers): Gegenstände, Figuren, Fenster, Knöpfe,
   Tränke, Klassen (Trägersklave = Carrier Imp, Logbuch = Logbook, Händler = Merchant …). Der englische Text in `tr`
   und alle Übersetzungen nehmen das Wort aus `locale\*\global.res` (gleicher Schlüssel in allen Sprachen;
   `tools/s2texts.py`), nie eine eigene Übersetzung.
8. **Nie Spieltext mit eigenen Wörtern vergleichen** (z. B. `text == "Zurück"`): in Französisch heißt es anders.
   Stattdessen Element-IDs/Klassen oder den Text des Spiels über seinen global.res-Schlüssel (`GameData::text`).
9. Nach Änderungen: `python -I tools/i18n.py update`, Kataloge übersetzen, `check` muss sauber sein.
