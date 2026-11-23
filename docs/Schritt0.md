# Schritt 0: Prüfungen am ersten Tag (Ergebnisse)

Stand: 23.11.2026. Geprüft wurde die **Steam-Version** des Remasters in
`A:\SteamLibrary\steamapps\common\Sacred 2 Remaster` (`version.txt`: `CL22247_RelWithDebInfo`). Gold wurde nicht geprüft,
weil das Remaster alle Bedingungen erfüllt.

## Ergebnis

**Entscheidung: Remaster.** RmlUi ist bestätigt und liegt als eigene DLL mit allen Exporten bei. Klassennamen (RTTI)
sind vorhanden.

## Einzelheiten

1. **Dateien:** `sacred2.exe` (64 Bit, 24 MB), daneben u. a. `rmlui.dll`, `rmlui_debugger.dll`, `OrcSystem.dll`,
   `TheForge_OS.dll`, `InputWrap.dll`, `plugin_*.dll`, `steam_api64.dll`. Oberfläche in `Remaster\ui\*.rml/.rcss`,
   Skripte in `scripts\`, Daten in `pak\*.zip` (darunter `navidata.zip`, `minimaps.zip`, `worldmaps.zip`), Texte in
   `locale\<sprache>\global.res`. Einstellungen in `%LOCALAPPDATA%\Sacred2Remaster\options.txt`.
2. **Exporte:** Die exe exportiert nur 6 Funktionen (Namensgenerator, D3D12-SDK). `rmlui.dll` exportiert die
   komplette RmlUi-API (1654 Namen), `OrcSystem.dll` gut 3000.
3. **RTTI:** 2333 Klassennamen in der exe, z. B. `cEntityCreature`, `cWorldObjectMgrClient`, `cObjectMgr`,
   `cCameraIngame1`, `cNaviManager`, `cLokaMgr`, `cRegionMgr`.
4. **Plugin-Lader:** Es gibt keinen `plugins.cfg`-Lader wie in Gold. Einstieg der Mod: **Stellvertreter-`dinput8.dll`**
   (die Plattform-Erweiterung `plugin_win32platform.dll` und `InputWrap.dll` laden sie aus dem Spielordner).
5. **Oberfläche:** **RmlUi 6.1-dev** als `rmlui.dll` (dynamisch, MSVC, gleiche CRT). Die Mod ruft nur exportierte
   Funktionen auf (Importbibliothek aus der Exportliste, `third_party/rmlui.def`) und hängt sich an
   `Rml::Context::Update` und `Rml::Context::ProcessKeyDown`. Texte stehen im Elementbaum bereits übersetzt.
6. **Lua:** Lua 5.4 ist statisch in der exe. Das Spiel registriert Lua-Funktionen mit Namen (`getHeroPosition`,
   `getHeroRef`, `getPos`, `questMessage` ...); die Tabellen (`luaL_Reg`) dienen der Mod als stabiler Einstieg in den
   Spielcode.
7. **Navigationsdaten:** `pak\navidata.zip` (Format noch nicht untersucht). Die exe enthält noch `Kaim::`-Klassen
   (Kynapse) und `cNaviManager`/`cPathfinderWrapper`.
8. **Texte:** `locale\de_DE\global.res` (Format noch nicht untersucht); im RML stehen Hash-Nummern, die das Spiel beim
   Laden ersetzt.
9. **UI-Debug-Zweig:** nicht nötig; der Dump der Mod (Strg+Umschalt+F6) zeigt den ganzen Elementbaum.
10. **Schutz:** kein SteamStub-Abschnitt in der exe.

## Was die Mod schon über die Spielwelt weiß (Grundlage für Phase 3)

- `getHeroPosition` (Lua) ruft der Reihe nach: Objektmanager holen, Held holen (`cObjectMgr` + 0x1E0 = Referenz des
  Helden), Position holen (Objekt + 0x18, folgt dem Objekt, auf dem der Held sitzt).
- Position = `{int sx, int sy, int8 sz, float px, py, pz}`: Sektor und Ort im Sektor.
- Der Objektmanager hält bei + 0x38 einen `std::vector<Objekt*>`, Index = Referenz. Darin stehen Kreaturen und
  Gegenstände (`cEntityCreature`, `cEntityWeapon`, `cEntityArmor`, `cEntityShield`, `cItemBase`), keine Türen/Truhen.
- Die Mod findet all das beim Start über die Lua-Registrierungstabelle (`src/world.cpp`), nicht über feste Adressen.
