# Lost Labyrinth: Portals – Axmol 3.0 Port

Port des PureBasic-Spiels [Lost-Labyrinth-Portals](https://github.com/aismann/Lost-Labyrinth-Portals) (3.0.2) nach C++ / **Axmol 3.0** (getestet mit dem `dev`-Stand `ec79d15`, Nachfolger von `v3.0.0-alpha34`).

# Spielanleitung

## Ziel

Finde Deinen Weg durch das verlorene Labyrinth: Kämpfe gegen Monster, sammle Gegenstände und Gold, sammle Erfahrung und steigere damit Deine Eigenschaften. Du stirbst, wenn Deine Lebenspunkte auf 0 fallen oder Du verhungerst bzw. verdurstest. Das Spiel wird gespeichert, sobald Du ins Hauptmenü zurückgehst.

## Hauptmenü

| Eintrag | Funktion |
|---|---|
| Neues Spiel | Löscht den Spielstand im gewählten Platz und startet mit einem neuen Charakter (Eigenschaften verteilen, Startausrüstung). |
| Spiel fortsetzen | Lädt den Spielstand des gewählten Platzes. |
| Spielstand | Wählt einen von 5 Speicherplätzen. Zu jedem Platz werden Charakter, Karte und Datum angezeigt. |
| Einstellungen | Siehe unten. |
| Anleitung / Hilfe, Credits | Text-Bildschirme (Hoch/Runter, Mausrad oder Wischen zum Scrollen). |
| Map-Editor, Monster-Editor, Mesh-Editor | Eingebaute Editoren (nur wenn sie mitgebaut sind, siehe *Build-Schalter*). |
| Beenden | Programm beenden. |

## Steuerung im Spiel

### Tastatur

| Taste | Funktion |
|---|---|
| Pfeiltasten | Ein Feld laufen. Läufst Du in ein Monster, greifst Du es an (oder schleichst vorbei, siehe *Kampf*). |
| **E** | Runde beenden. **E gedrückt halten** = eine Runde nach der anderen (nach 400 ms, dann alle 150 ms). Das stoppt automatisch, sobald ein neues Monster in Sicht kommt oder Du Schaden nimmst. |
| **C** | Charakter-Bildschirm |
| **I** | Inventar |
| **P** | Gegenstände auf Deinem Feld aufheben |
| **U** | Zauber / Kraft benutzen |
| **M** | Automap: alle Felder, die Du auf dieser Karte schon gesehen hast |
| **L** | Nachrichten-Log: die letzten 200 Meldungen |
| **Tab** | Kreismenü um die Spielfigur öffnen |
| **ESC** | Zurück ins Hauptmenü (speichert) |
| **Return** | Bestätigen / weiter |
| **ALT+X** | Programm beenden, **ohne** zu speichern |
| **F2** | Zeichenmodus der DrawNode-Grafiken umschalten (DrawNode, Sprite, SpritePolygon), wird gespeichert |
| T | Nur in Debug-Builds: Tränke neu mischen (Test) |

### Maus und Touch

* **Klick/Tippen auf ein Nachbarfeld**: ein Schritt in diese Richtung. **Gedrückt halten** (ab ca. 0,45 s): die Figur läuft weiter in Richtung Zeiger.
* **Klick/Tippen auf ein weiter entferntes Feld**: Die Figur läuft auf dem kürzesten bekannten Weg dorthin (nur über schon gesehene, freie Felder, nicht durch Monster oder Portale). Der Lauf stoppt bei einer Taste, einem Klick, an einem Portal, wenn der Weg blockiert ist, ein neues Monster auftaucht oder Du Schaden nimmst.
* **Mausrad / zwei Finger (Pinch)** auf dem Spielbildschirm zoomen die ganze Karte (50 % bis 250 %, um die Spielfigur). Herausgezoomt sieht man mehr Felder. Der Zoom wird in `preferences.xml` gespeichert (`map_zoom` in Prozent).
* **Klick/Tippen auf die Spielfigur**: Kreismenü mit P (Aufheben), I (Inventar), E (Runde beenden), U (Kraft), C (Charakter), M (Automap), L (Log), Esc (Hauptmenü), OK.
* **Klick/Tippen auf die Meldungsleiste unten links** (Gegenstand-Symbol + „Hier liegt ...“): Gegenstände aufheben wie mit P.
* Das **X** oben in der Mitte schließt Bildschirme, **OK** daneben bestätigt (z. B. beim Aufheben).

### Bildschirm-Tasten (Touch-Controller)

In den Einstellungen unter „Bildschirm-Tasten“ einschaltbar (Standard: aus): Steuerkreuz links unten, Knöpfe C U P I E rechts unten, Esc oben links, OK oben rechts. Die Knöpfe schicken dieselben Tasten wie die Tastatur, gedrückte Tasten leuchten auf.

### Menüs und Listen

* Tastatur: Hoch/Runter (Bild hoch/runter) wählt, **Return** bestätigt, **ESC** geht zurück.
* Maus: Zeigen wählt einen Eintrag, Klick bestätigt.
* Touch: Erstes Tippen wählt, zweites Tippen bestätigt. Lange Listen per Wischen oder Mausrad scrollen.

## Bildschirme

### Inventar (I)

Raster mit 6 × 6 Plätzen, jeder Gegenstand belegt einen eigenen Platz (mit `stack_items="yes"` werden gleiche Gegenstände gestapelt). Pfeiltasten oder Zeigen bewegen den Cursor, Return/Klick öffnet das Gegenstand-Menü: ausrüsten bzw. ablegen, benutzen (je nach Gegenstand z. B. essen, trinken, lesen, zappen), fallen lassen und alle fallen lassen. Scrollen per Wischen, Mausrad oder Scrollleiste.

**Ausrüstungsregeln:**
* Zwei Hände: zwei Einhandwaffen **oder** Einhandwaffe + Schild. Ein drittes Hand-Item ersetzt das zuerst angelegte.
* Eine **Zweihandwaffe** belegt beide Hände. Kein Schild und keine weitere Waffe. Wird sie angelegt, werden Schild und andere Waffen abgelegt, und umgekehrt.
* Ringe: höchstens 2. Andere Klassen ersetzen sich gegenseitig, wie in `items.xml` (`<unequip>`) festgelegt.

### Aufheben (P)

Liste der Gegenstände auf dem Feld. **Leertaste** markiert/entmarkiert den gewählten Gegenstand, **A** markiert alle, **Return** oder **OK** hebt die markierten auf.

### Kräfte (U)

Raster aller bekannten Zauber/Kräfte. Return/Klick (Touch: zweites Tippen) öffnet ein Menü: **Kraft benutzen**, **Abbrechen**, **Markieren / Markierung entfernen**. **Leertaste** schaltet die Markierung um, und benutzte Kräfte bleiben orange markiert. Manche Kräfte brauchen ein Ziel: Das wählst Du mit den Pfeiltasten + Return oder per Klick/Tippen auf das Feld.

### Charakter (C)

* **Links**: alle Eigenschaften (Stärke, Geschicklichkeit, Intelligenz, Lebenspunkte, Mana, Angriff, Verteidigung, Tempo, Schaden, Kritischer Treffer, Schleichen, ... Licht, Rüstung, Kills, Erfahrung, Gold). Gelernte Zauberschulen und Talente erscheinen, sobald sie über 0 sind.
* **Mitte**: Figur (Unisex-Skizze) mit 12 Ausrüstungsplätzen, jeweils mit Linie zur Körperstelle:
  links Kopf, Hals, Umhang, rechte Hand, Ring, Füße. Rechts Brust, Gürtel, Fernwaffe, linke Hand, Ring, Lichtquelle.
  Eine Zweihandwaffe erscheint in der linken Hand ausgegraut.
* **Unter der Figur**: Körperzustand
  * **Hunger** und **Durst** als Balken (grün, gelb, rot) mit Zustand („Satt“, „Hungrig“, „Am Verhungern“, „Kein Durst“, „Durstig“, „Am Verdursten“). Der Balken ist voll kurz vor dem Tod (Hunger 200, Durst 150). Beide steigen jede Runde um 1. Essen und Trinken senken sie.
  * **Zustand**: aktive Effekte mit Symbol und Stärke: Keuchhusten, Schimmelkrankheit, Grabesfäule, Blind, Festgesetzt, Vergiftet, Magisches Schutzschild, Kampfeswut. Ohne Effekte steht dort „gesund“.

### Automap (M)

Übersicht der aktuellen Karte in kleinen Kacheln. Es werden nur Felder gezeigt, die Du schon im Lichtradius hattest. Die Automap wird mit der Karte gespeichert.

### Nachrichten-Log (L)

Die letzten 200 Meldungen (gleiche direkt hintereinander nur einmal), scrollbar mit Hoch/Runter, Bild hoch/runter, Mausrad oder Wischen. Wird nicht gespeichert, „Neues Spiel“ leert ihn.

### Erfahrung

Nach genug Erfahrung verteilst Du Punkte auf Eigenschaften (scrollbare Liste: Zeigen/Hoch/Runter wählt, Klick/Return steigert). Eigenschaften haben Obergrenzen, die von anderen Eigenschaften abhängen.

## Spielregeln (Kurzfassung)

* **Runden**: In jeder Runde hast Du so viele Schritte wie Dein **Tempo**. Danach (oder mit E) endet die Runde: Monster ziehen (alle gleichzeitig), das Licht brennt herunter, Hunger und Durst steigen, Effekte laufen ab.
* **Kampf**: In ein Monster laufen = Angriff. Trefferchance = Angriff minus Verteidigung des Monsters (10 % bis 90 %). Ein **kritischer Treffer** tötet sofort, wenn er Schaden verursacht.
* **Schleichen**: Mit Schleichen > 0 (und ohne Hinterhalt-Talent) versuchst Du, an Monstern vorbeizuschleichen, statt anzugreifen. Misslingt es, wird das Monster aufmerksam und greift an.
* **Licht**: Der Lichtradius bestimmt, was Du siehst. Lichtquellen (Fackel, Laterne) verbrauchen Brennstoff. Nachtsicht erhöht den Radius.
* **Lebenspunkte** gibt es an Schreinen/Tempeln der Alten Götter zurück, **Mana** am Ley-Nexus (kleines Pentagramm).
* **Portale** führen auf andere Karten, und **Dungeon-Eingänge** in zufällig erzeugte Ebenen.
* **Fallen** und verborgene Schätze findest Du mit **Wahrnehmung** bzw. **Fallenkunde**. Verschlossene Türen und Truhen öffnest Du mit Schlüssel oder **Schlösser knacken** (ein Versuch pro Schloss).
* Monster haben Verhalten (aggressiv, fliehen bei wenig Lebenspunkten, wandern, bewachen, Rudel). Einige sind animierte Vektor-Monster (Spinnen, Ameisenlöwe, Skorpion, Tiger, Zombie), andere sind echte 3D-Monster (Kristallwächter, 3D-Spinne, Steingolem, Schwebendes Auge), dazu kommen eigene aus dem Monster- und dem Mesh-Editor. Mit der Einstellung *3D-Modelle* werden auch der Spieler, alle Spinnen (Schwarze Witwe, Tarantel, Riesenspinne, Spinnenkönigin), der Ameisenlöwe, der Skorpion und die Riesenameise als 3D-Modelle gezeichnet. Die Ameisenkönigin (Typ 78) ist immer 3D.

## Einstellungen

| Zeile | Werte | Gespeichert in `preferences.xml` |
|---|---|---|
| Musik | an / aus | `music` |
| Soundeffekte | an / aus | `sfx` |
| Sprache | alle Sprachen aus `messages.xml` (Deutsch, English) | `language` |
| Bildschirm-Tasten | an / aus | `touch_controller` |
| Zeichenmodus (F2) | DrawNode / Sprite / SpritePolygon | `draw_mode` |
| Grafikfilter | Normal / xBRZ 2x / 3x / 4x (Standard xBRZ 2x) | `sprite_filter` |
| 3D-Modelle | an (Standard) / aus: Spieler, Spinnen, Ameisenlöwe, Skorpion und Riesenameise als 3D-Modelle oder in der alten 2D-Grafik | `models_3d` |

Bedienung: Hoch/Runter wählt die Zeile, Links/Rechts, Return oder Klick/Tippen ändert den Wert, ESC geht zurück. Der Speicherplatz (`save_slot`) wird über „Spielstand“ im Hauptmenü gewählt.

Spielstände: Platz 1 = `savegame/`, Platz 2–5 = `savegame_2/` … `savegame_5/` im beschreibbaren Axmol-Verzeichnis.

## Map-Editor

Hauptmenü → **Map-Editor**. Karten laden, bearbeiten, neu anlegen und direkt testen.

| Taste | Funktion |
|---|---|
| 1–8 | Werkzeug: 1 Kacheln, 2 Monster, 3 Gegenstände, 4 Dungeon, 5 Feld (alle Feld-Eigenschaften), 6 Löschen, 7 Verschieben, 8 Spinnennetze |
| Tab | nächstes Werkzeug |
| Entf | Löschen-Werkzeug |
| Bild hoch / runter | Palette scrollen |
| Return | Feld-Eigenschaften des Cursorfelds |
| S / L | Speichern / Laden |
| M | Karten-Eigenschaften („Karte ...“) |
| E | Ereignisse (Übersicht, neu, bearbeiten, löschen, Verwandlungen) |
| D | Dungeon-Ebene automatisch generieren |
| W | Spinnennetze |
| G | Raster an/aus |
| Z | Rückgängig |
| T | Test-Spiel. ESC oder Tod führt zurück in den Editor, der echte Spielstand bleibt unberührt. |
| ESC | Editor verlassen (bei Rückfragen: J/Y/Return = ja, N = nein) |

Alles ist auch per Maus/Touch über die Knöpfe erreichbar. Unter Windows speichert der Editor direkt nach `Content/maps` (neue Karten kommen in `manifest.txt`), auf Android nach `<writable>/editor/maps`. Ungespeicherte Arbeit liegt in `<writable>/editor/work/`.

## Monster-Editor

Hauptmenü → **Monster-Editor**. Macht aus einem Bild (`Content/monster_images/` oder eigener Pfad) ein animiertes Vektor-Monster.

* Reiter **Bild** (Freistellen, Farben, Konturen), **Teile** (AutoRig: Körper, Beine, Flügel ... mit Körpertyp Insekt/Vierbeiner/Zweibeiner/Wurm/Blob/Flieger), **Animation** (Posen Ruhe/Laufen/Kampf/Tod), **KI & Werte** (Verhalten, Aggro, Fliehen, Wandern, Bewachen, Rudel, Kampfwerte).
* Tasten: **1–4** Pose wählen, **Leertaste** Animation abspielen/anhalten, **Z** rückgängig, **ESC** verlassen.
* Gespeichert als `monsters/<name>.xml`. Eigene Monster bekommen Typ-IDs ab 200 und erscheinen im Spiel und im Map-Editor.

## Mesh-Editor

Hauptmenü → **Mesh-Editor**. Baut 3D-Monster aus Grundkörpern (**Box, Kugel, Zylinder/Kegel, Pyramide**). Sie werden wie Kristallwächter und 3D-Spinne in Software mit Licht und schräger Kamera gezeichnet.

* Start: **Leer**, ein **Beispiel** oder ein gespeichertes Mesh-Monster laden. Beispiele: Steingolem, Schwebendes Auge und alle eingebauten 3D-Modelle zum Ändern: Spieler, Schwarze Witwe, Tarantel, Riesenspinne, Spinnenkönigin, Jagdspinne, Bleiche Höhlenspinne, Ameisenlöwe, Riesenameise, Ameisenkönigin, Schwarzer und Sandskorpion, Kristallwächter und Eiskristall (`Source/game/MeshExamples.cpp`).
* Reiter:
  * **Teile**: Teile-Baum (Körper, Kopf, Arme, Beine ...) mit Eltern-Teil, Rolle und Drehpunkt (x, y, z). „Drehpunkt = Mitte“ setzt ihn auf die Mitte der Körper des Teils.
  * **Körper**: Grundkörper des gewählten Teils mit Form, Teil, Position, Größe, Drehung (x/y/z), Verjüngung (0 = Spitze, 1 = gerade), Detail (Kanten), Farbe (RGB oder Hex), Kopieren, gespiegelt Kopieren (links/rechts) und Löschen. Dazu der Glanz des ganzen Modells.
  * **Animation**: Posen Ruhe, Laufen, Kampf und Tod. Spuren pro Teil sind Wellen plus Keys, zusätzlich zu den 2D-Kanälen gibt es **Drehen X** (nicken, vor/zurück schwingen), **Drehen Y** (seitlich kippen) und **Höhe Z**.
  * **KI & Werte**: wie im Monster-Editor.
* Koordinaten: Ein Kartenfeld hat 32 Einheiten, (0,0) ist die Feldmitte am Boden, z zeigt nach oben, und das Monster schaut nach +y.
* Tasten:
  * **Klick** in die Vorschau wählt einen Körper.
  * **Ziehen** in der Vorschau (Maus oder ein Finger) dreht das Modell (links/rechts) und neigt die Kamera (hoch/runter, von oben bis von der Seite).
  * **Mausrad** über der Vorschau oder **zwei Finger** zoomen (50 % bis 300 %). **V** setzt Drehung, Neigung und Zoom zurück.
  * **Pfeile** verschieben ihn passend zur Blickrichtung, **Bild hoch/runter** ändern die Höhe, **Entf** löscht ihn.
  * **R** / „Dreh“ dreht die Vorschau um 90°, **Leertaste** spielt ab, **1–4** wählen die Pose, **Z** macht rückgängig, **ESC** beendet.
* Gespeichert wird im selben Format wie beim Monster-Editor (`monsters/<name>.xml` mit `view="mesh"` und `<solid .../>`), mit Typ-IDs ab 200. Das Monster gibt es sofort im Spiel und im Map-Editor.
* Beispiele im Spiel: `beispiel_golem` (Typ 210) und `beispiel_auge` (Typ 211), beide im Hidden Valley. Eine feste Typ-ID steht in `<game id="...">`, bei 0 wird die erste freie ab 200 vergeben.

## Build-Schalter

In `Source/BuildConfig.h`: `BUILD_GAME`, `BUILD_MAPEDITOR`, `BUILD_MONSTEREDITOR`, `BUILD_MESHEDITOR`. Auskommentieren lässt den Teil weg (mindestens einer muss an sein). Mit `LL_BUILD_CONFIG_EXTERNAL` kommen die Schalter vom Compiler.

## Lizenzhinweis

`Source/xbrz/` (xBRZ, für den Grafikfilter) steht unter **GPL-3.0**.

---

# Technik


## Aufbau

| Pfad | Inhalt |
|---|---|
| `Source/pb/` | Dünne „PureBasic-Schicht“: Zeichenbefehle (Blit/Box/Text), `flip()`, `delayMs()`, Tastatur/Maus, XML-Leser/-Schreiber |
| `Source/game/` | 1:1-Port der `.pb`-Dateien (`Core`=map_handling/preferences/messages/sound, `Graphics`=graphics+menu, `Character`, `Monster`, `Powers`, `Items`, `GameMain`=main.pb) |
| `Source/MainScene.cpp` | Axmol-Renderer: stellt die Frames des Spiel-Threads mit Sprites/Labels dar und gibt Eingaben weiter |
| `Source/GameHost.cpp` | Startet/stoppt den Spiel-Thread |
| `Content/` | Spieldaten (XML, Grafiken, Sounds, Karten, Tilesets) aus dem Original, Schrift DejaVu Sans |

Das Original ist ein klassisches Immediate-Mode-Programm mit blockierenden Schleifen (`FlipBuffers`, `Delay`, verschachtelte Menüs). Statt alles in Zustandsautomaten umzubauen, läuft die Spiellogik unverändert blockierend in einem eigenen Thread. Jeder `flip()` übergibt die fertige Zeichenliste an Axmol und wartet auf die Darstellung (so entsteht auch das Tempo wie bei VSync).

## Bauen (Linux)

Voraussetzungen: CMake ≥ 3.22, Ninja, GCC/Clang, PowerShell (`pwsh`, von Axmol für das Kopieren der Ressourcen benötigt), `axslcc` (Axmol-Shader-Compiler), GTK3/X11/OpenGL/ALSA-Entwicklungspakete.

```bash
git clone --depth 1 https://github.com/axmolengine/axmol axmol-sdk   # dev-Zweig
export AX_ROOT=$PWD/axmol-sdk
cmake -S LostLabyrinthPortals -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build LostLabyrinthPortals -j2
build/bin/LostLabyrinthPortals/LostLabyrinthPortals
```

Nicht benötigte Engine-Teile (Lua, FairyGUI, 3D, Physik, …) sind in `cmake/modules/AXGameEngineOptions.cmake` abgeschaltet, das verkürzt den Build deutlich.

Spielstände und Einstellungen liegen im beschreibbaren Axmol-Verzeichnis (`~/.config/.../LostLabyrinthPortals/{savegame,config}`).

## Einstellungen

`config/preferences.xml`:

* `stack_items="no"` (Standard): jeder Gegenstand belegt einen eigenen Inventarplatz.
* `stack_items="yes"`: gleiche Gegenstände werden gestapelt (Menge im Inventar).

## Portierungsnotizen

* PureBasic-Colorkey: Bei `DisplayTransparentSprite` gilt reines Schwarz als transparent, auch bei PNGs mit Alphakanal. Das wird beim Laden in den Alphakanal gebacken (außer bei den `light*.png`-Overlays).
* Die XML-Dateien sind ISO-8859-1 und werden beim Laden nach UTF-8 gewandelt.
* `Random(n)` liefert wie in PureBasic `0..n` inklusive.
* Quirks des Originals sind bewusst übernommen (z. B. `monster_adjust_damage` wirkt nur für Resistenz, ganzzahlige Division bei `adjustment_percentage / 100`, `character_gets_item` zählt eine Einheit mehr).

## Noch offen / nicht portiert

* Der PureBasic-Karteneditor (`map_editor*.pb`) und `Debug.pb` sind nicht portiert, stattdessen gibt es den eingebauten Map-Editor (siehe oben).
* ALT+Enter (Vollbild) ist nicht verdrahtet; das Fenster ist skalierbar.
* Tastenbelegung ist fest (siehe *Steuerung im Spiel*), `config/keys.xml` war auch im Original leer.
* Nur Linux wurde gebaut und getestet (unter Xvfb mit Software-OpenGL). Windows/macOS sollten mit der Axmol-Standardtoolchain bauen, sind aber ungetestet.
