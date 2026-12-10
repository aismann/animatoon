# Änderungen – Lost Labyrinth: Portals (Axmol 3.0)

Alle Änderungen auf dem Branch `claude/LostLabyrinthPortals` (aismann/animatoon), neueste zuerst. In Klammern steht der Commit. Bedienung und Tasten stehen in der [README](README.md).

---

## 10.12.2026

### Map-Editor: Ringmenü und bessere Werkzeuge
- **Ringmenü pro Feld**: Feld gedrückt halten (~0,45 s, Maus oder Finger) oder **R**. Alles…, Kachel, Monster, Item, Dungeon, Portal, Nachricht, Ereignis, Verwandlung, Pipette, Leeren, Test hier.
- **Wiederherstellen** (Knopf „Wiederh.“, **Y**) zu Rückgängig (Z), 60 Schritte.
- **Kachel-Modi** (Knopfzeile über der Palette, **B**): Stift, Fläche, Linie, Füllen; Fläche/Linie mit grüner Vorschau.
- **Auswahl** (**A**): Bereich aufziehen, **C** kopieren, **X** ausschneiden, **V** einfügen (Feld unter der Maus), **Entf** leeren. Kacheln, Portale, Nachrichten, Ereignisse, Monster, Items, Dungeons und Verwandlungen kommen mit.
- **Pipette** (**P**) und **Überblick** (**O**, ganze Karte verkleinert, Klick springt hin).
- Rechte Leiste: Zeile 1 Rückg./Wiederh./Raster/Karte, Zeile 2 Ereign./Auswahl/Überbl./Dungeon.

## 07.12.2026

### Karte zoomen, Mesh-Editor drehen und zoomen
- **Zoom im Spiel** (cfc73ad): Mausrad oder zwei Finger (Pinch) zoomen auf dem Spielbildschirm die ganze Karte um die Spielfigur, von 50 % bis 250 %.
  - Gezoomt werden Kacheln, Gegenstände, Netze, Monster, Spielfigur, Licht und Effekte (Treffer, Geschosse, Sterne, Zielcursor). Rahmen, rechtes Feld und Texte darunter bleiben gleich.
  - Herausgezoomt werden mehr Felder gezeichnet, außerhalb des Lichts bleibt es dunkel.
  - Klicks auf die Karte (Laufen, Ziel wählen, Spielfigur fürs Kreismenü) werden umgerechnet.
  - Gespeichert als `map_zoom` (Prozent) in `preferences.xml`.
  - Fix (6b42bae): Die Hauptschleife zeichnet mit `draw_main_screen_complete`, dort fehlte die Freigabe für Mausrad/Pinch. Außerdem wird nach einer Zoom-Änderung neu gezeichnet.
  - Technik: `Platform::mapZoomGroup()` markiert Karten-Befehle (`Cmd::MapZoom`), MainScene skaliert sie und legt sie unter alles andere; eine Maske deckt Überstand ab. Im Spielcode umschließt `map_zoom_scope` alles, was in Kartenkoordinaten gezeichnet wird.
- **Mesh-Editor**: Ziehen in der Vorschau dreht das Modell frei und neigt die Kamera, Mausrad oder Pinch zoomen, **V** setzt die Ansicht zurück. R / „Dreh“ drehen weiter um 90°, die Pfeiltasten verschieben passend zur nächsten Blickrichtung. Ein Klick ohne Ziehen wählt weiter einen Körper.
  - `Soft3D::Scene3D::pitch` (Kameraneigung pro Szene), `custommonster::MeshView`.
- Test `game_map_zoom`.

## 06.12.2026

### Ameise und Ameisenkönigin
- **3D-Ameise** (`Ant3DShape`, 16348d3): Kopf mit Kiefern und geknickten Fühlern, Brust, Taille, großer Hinterleib mit Bändern und sechs lange Beine. Die Ameise tastet mit den Fühlern, läuft im Dreibein-Gang, richtet sich zum Angriff auf, schnappt mit den Kiefern und biegt den Hinterleib nach vorn (Säure). Beim Tod dreht sie sich auf den Rücken.
  - Riesenameise (Typ 68, bisher nur Sprite) wird mit „3D-Modelle“ zur 3D-Ameise.
  - Neuer Typ 78 **Ameisenkönigin** („ant3d|queen“): größer, dunkel mit goldenen Augen, riesiger Hinterleib und vier durchsichtige Flügel. Sie ist immer 3D.
  - Hidden Valley: Ameisennest mit der Königin bei 17,20 und drei Riesenameisen.
  - Beide gibt es auch als Beispiel im Mesh-Editor, das sind jetzt 16 Beispiele.

### Mesh-Editor: alle 3D-Modelle als Beispiele
- Unter „Neu“ gibt es jetzt 14 Beispiele (811cf15): Steingolem, Schwebendes Auge, Spieler, Schwarze Witwe, Tarantel, Riesenspinne, Spinnenkönigin, Jagdspinne, Bleiche Höhlenspinne, Ameisenlöwe, Schwarzer Skorpion, Sandskorpion, Kristallwächter und Eiskristall.
  - Die eingebauten 3D-Modelle sind dafür aus Körpern, Teilen und Animationen (Wellen und Keys) nachgebaut, mit gleichen Proportionen und Farben. So kannst Du sie laden, ändern und als eigenes Monster speichern.
  - Neue Datei `Source/game/MeshExamples.h/.cpp` (namespace `ll::meshex`), dorthin sind auch Golem, Auge und die Bau-Helfer umgezogen.
  - Im Spiel zeichnen weiter die festen 3D-Shapes. Die Beispiele sind Kopien zum Bearbeiten.
  - Test `mesh_editor_examples` (alle Beispiele gültig, XML hin und zurück).

### 3D-Modelle für Spieler und Monster
- **Neue Einstellung „3D-Modelle“** (an/aus, Standard an, `models_3d` in `preferences.xml`). Die alte 2D-Grafik bleibt drin und kommt mit „aus“ zurück. Gilt für (6c69e54):
  - **Spieler** (`Player3DShape`): Abenteurer mit Stiefeln, Tunika, Gürtel, rotem Umhang, Zopf, Schwert und Rundschild. Er steht und atmet, schaut sich um, läuft bei jedem Schritt, holt beim Angriff mit dem Schwert aus und fällt beim Tod nach hinten.
  - **Spinnen** (`Spider3DShape`, neue Looks):
    - Schwarze Witwe: glänzend schwarz mit rotem Stundenglas und langen dünnen Beinen.
    - Tarantel: dick und behaart, mit orangen Kniebändern.
    - Riesenspinne: groß, graubraun und behaart.
    - Spinnenkönigin: violett mit goldener Krone.
    - Das gilt für die DrawNode-Spinnen (Tiles 10, 31, 32 und Typ 71). Typ 4 bleibt das Sprite.
  - **Ameisenlöwe** (`Antlion3DShape`): breiter, borstiger Hinterleib mit Flecken, Sichelkiefer und sechs Beine.
  - **Skorpion** (`Scorpion3DShape`): Segmentkörper, Schwanz mit Stachel über dem Rücken, Scheren, acht Beine. Es gibt die Looks schwarz und Sand.
  - Alle haben die Posen Ruhe, Laufen, Kampf und Tod in vier Richtungen.
- `Soft3D::Scene3D` hat jetzt `zoom`. MainScene erkennt die 3D-Arten über `looks3D()`.
- **Steingolem (Typ 210) und Schwebendes Auge (Typ 211)** aus dem Mesh-Editor stehen jetzt im Hidden Valley (16,7 und 11,16). Alte Spielstände behalten ihre Monster.
- Test `game_models_3d_switch`. Neue .cpp-Dateien, deshalb CMake neu konfigurieren.

### Mesh-Editor
- **Neuer Editor im Hauptmenü** (ac7b722): Hier baust Du 3D-Monster aus Box, Kugel, Zylinder/Kegel und Pyramide, hängst sie an bewegliche Teile, animierst sie und gibst ihnen Werte und Verhalten. Bedienung steht in der README.
  - Das Format ist dasselbe wie beim Monster-Editor: `view="mesh"`, `<solid prim part pos size rot taper detail color/>`, `pivot_z` an den Teilen und `shine` am Modell.
  - Neue Animationskanäle `rot_x`, `rot_y` und `z`.
  - Gezeichnet wird in 3D über `CustomMonsterShape` und `Soft3D.h`. Für die Blickrichtung dreht sich das Modell selbst.
  - Beispiele `beispiel_golem` (Steingolem) und `beispiel_auge` (Schwebendes Auge) liegen in `Content/monsters/` und `manifest.txt`.
  - Neuer Build-Schalter `BUILD_MESHEDITOR` in `BuildConfig.h`. Alle 15 Kombinationen bauen.
  - Neue Datei `Source/game/MeshEditor.cpp`, deshalb CMake neu konfigurieren.
  - Test `monster_mesh_model`.

### 3D-Monster
- **Kristallwächter** (b4872d0): Das erste echte 3D-Monster. Es besteht aus Dreiecks-Meshes mit Drehung, Perspektive, schräger Kamera, Licht von links oben, Back-Face-Culling und Tiefensortierung. Gerendert wird in Software und gezeichnet nur mit DrawNode (`CrystalShape.cpp`), deshalb funktioniert er mit dem Sprite-Backen, allen Zeichenmodi und allen Plattformen.
  - Ein schwebender Kern mit vier kreisenden Splittern. Beim Kampf schießen die Splitter nach vorn, beim Tod zerspringt der Kern in seine Flächen.
  - Typ 74 Kristallwächter (Amethyst) und Typ 75 Eiskristall („ice“ in der Klasse), beide im Hidden Valley.
  - Für die Blickrichtung wird das Modell selbst gedreht, deshalb bleibt das Licht an seinem Platz.
- **3D-Spinne**: ein facettierter Körper (Hinterleib mit Zeichnung, Vorderkörper), acht Beine mit je zwei Gliedern und hohem Knie in einem abwechselnden Vierbein-Gang, dazu Kiefer, Taster und Augen. Beim Kampf richtet sie sich auf, hebt die Vorderbeine und beißt. Beim Tod dreht sie sich auf den Rücken und zieht die Beine an.
  - Typ 76 Jagdspinne (braun) und Typ 77 Bleiche Höhlenspinne („pale“), beide giftig und im Hidden Valley.
  - Der 3D-Renderer liegt jetzt gemeinsam in `Source/Soft3D.h` (Meshes, Röhren, Ellipsoide, Kamera, Licht).

### Charakter-Bildschirm
- **Körperzustand** unter der Figur (be092e5, 3eaaacd, 8354f20):
  - Balken für Hunger und darunter Durst (grün, gelb, rot), mit Zustandstext wie „Satt“, „Hungrig“, „Am Verhungern“, „Kein Durst“, „Durstig“, „Am Verdursten“.
  - Zeile „Zustand:“ mit allen aktiven Effekten samt Symbol und Stärke: Keuchhusten, Schimmelkrankheit, Grabesfäule, Blind, Festgesetzt, Vergiftet, Magisches Schutzschild, Kampfeswut. Ist nichts aktiv, steht dort „gesund“.
  - Position: `draw_body_condition(340, 348)` in `Character.cpp`. Die Eigenschaften links sind unverändert (32 px pro Zeile).
- **Fehler behoben:** Die deutschen Anzeigen „Durstig“ und „Am Verdursten“ hatten in `abilities.xml` keinen Typ und erschienen deshalb nie im Statusfeld des Hauptbildschirms (be092e5).
- **Figur** (b6fbcd5, 9164a4c):
  - Neue, schlichte **Unisex-Figur** als lockere Bleistiftskizze, ohne Anatomie-Details.
  - Auswahl über `kBodyStyle` in `BodyShape.h`: `Unisex` (Standard), `Sketch` (detaillierte Skizze), `Clean` (alter Umriss).
- **Ausrüstung am Körper** (c984c35, 15420c2, b193e85):
  - 12 Plätze, jeder mit Linie zur Körperstelle. Links: Kopf, Hals, Umhang, rechte Hand, Ring, Füße. Rechts: Brust, Gürtel, Fernwaffe, linke Hand, Ring, Lichtquelle.
  - Eine Zweihandwaffe erscheint in der linken Hand ausgegraut.
  - Für Umhang, Fernwaffe, Kopf, Hals und Füße gibt es in `items.xml` noch keine Gegenstände.

### Ausrüstung
- **Beidhändig** (b193e85):
  - Zwei Einhandwaffen oder Einhandwaffe + Schild gleichzeitig. Ein drittes Hand-Item ersetzt das zuerst angelegte.
  - Eine **Zweihandwaffe** belegt beide Hände: Wer sie anlegt, legt Schild und andere Waffen ab, und umgekehrt.
  - Die Boni beider Waffen werden addiert.

### Neue Spielfunktionen (c984c35)
- **Automap (M):** zeigt alle schon gesehenen Felder der Karte. Sie wird mit der Karte gespeichert (Attribut `automap`).
- **Nachrichten-Log (L):** die letzten 200 Meldungen, scrollbar.
- **Klick-Laufen:** Ein Klick auf ein entferntes Feld führt die Figur auf dem kürzesten bekannten Weg dorthin. Der Lauf stoppt bei Taste, Klick, Portal, Blockade, neuem Monster oder Schaden.
- **5 Spielstände:** Hauptmenü → „Spielstand“, mit Charakter, Karte und Datum je Platz.
- **T** (Tränke mischen) gibt es nur noch in Debug-Builds.
- Kreismenü um die Figur hat jetzt auch M und L.

### Runden schneller (d8565e4, 163baf6)
- Mit **E** ziehen alle Monster gleichzeitig, mit schneller Animation.
- **E gedrückt halten** spielt eine Runde nach der anderen (400 ms, dann alle 150 ms). Das stoppt, sobald ein neues Monster sichtbar wird oder man Schaden nimmt.

### Grafik
- **SpriteEx** (87beade): `ax::SpriteEx` auf Basis von `ax::Sprite`. Texturen werden vor dem TextureCache mit **xBRZ** hochskaliert (Faktor 2 bis 6). `Source/xbrz/` steht unter GPL-3.0.
- **Grafikfilter in den Einstellungen** (5a13989): Normal (alter Weg), xBRZ 2x/3x/4x (Standard xBRZ 2x). Jede Kachel wird einzeln skaliert.

### Build
- **BuildConfig.h** (ebbe992): `BUILD_GAME`, `BUILD_MAPEDITOR`, `BUILD_MONSTEREDITOR` steuern, was gebaut wird. Alle 7 Kombinationen bauen.
- **MSVC-Fehler** bei der Datumsanzeige der Spielstände behoben (`time_point_cast`, 2895916).

### Dokumentation
- **README** mit vollständiger Spielanleitung: Tasten, Maus/Touch, Bildschirme, Regeln, Einstellungen, Editoren (2e809cd).
- Diese Datei.

---

## 05.12.2026

### Monster
- **Monster-Editor** im Hauptmenü (cc5dc69): macht aus einem Bild ein DrawNode-Monster (Freistellen, Farben, Konturen), mit AutoRig für die Körperteile, automatischen Animationen (Ruhe, Laufen, Kampf, Tod) und Verhaltens-KI (aggressiv, fliehen, wandern, bewachen, Rudel). Eigene Monster bekommen Typ-IDs ab 200.
- **Tiger** (bd0f691, normal und weiß) und **Zombie** (f834e4b, grün und grau) als animierte DrawNode-Monster.
- Riesenspinne Typ 4 ist wieder ein Sprite, die DrawNode-Riesenspinne ist Typ 71 (324a6c5).

### Spinnennetze
- Spinnennetze als DrawNode (`WebShape`) (8733990, ed73c01, 3c6f60a, f535874, 9d80687, 38cece3, d98bbeb):
  - beliebige Größe in Feldern, Mittelpunkt auf einem von 9 Ankerpunkten des Feldes
  - drei Fadenstärken
  - Zufallsnetze, 2 im Hidden Valley
  - jedes Netz wird einmal gebaut und zwischengespeichert

### Map-Editor
- Knopf **„Dungeon automatisch generieren“** (D) (41580ed).

### Darstellung
- DrawNode-Grafiken werden über **DrawNodeToSprite** als Sprites gezeichnet (1c54073).
- **Zeichenmodus** umschaltbar: DrawNode, Sprite oder SpritePolygon (F2 und Einstellungen) (3dd08d2).
- DrawNode-Animationen werden in Sheets vorgebacken. Das behebt den D3D12-Absturz (a8619ed).
- Die Befehlspuffer werden pro Frame wiederverwendet statt neu angelegt (11d6ce1).

### Code-Qualität
- **C++23-Modernisierung** in 4 Schritten (3ee90e2, 2c6b770, 09dfff0, d9e9c5c): Plattformschicht, Hilfsfunktionen (`std::format`, `std::clamp` usw.), Spiellogik (`std::array`, range-for), DrawNode-Formen (`constexpr`-Tabellen).
- `enum class` für Zeichenbefehle, Kreaturen-Posen und Editor-Eigenschaften (4aa21b9).
- XML wird mit Axmols **pugixml** unter `pb::XmlDoc` geparst (73748ad).
- **Tests** für `game/` und `pb/` sowie ein GitHub-Actions-Check (86a95a4). Compiler-Warnungen sind beseitigt, und die CI behandelt Warnungen als Fehler (80f3522).

---

## 04.12.2026

### Monster
- **Spinnen** (82f7e2d): 4 Looks (Riese, Königin, Tarantel, Witwe), dazu **Ameisenlöwe** und **Skorpion** (70e2f6f). Alle sind animierte DrawNode-Monster mit den Posen Ruhe, Laufen, Kampf und Tod.

### Map-Editor
- **Map-Editor im Spiel** (c7b5686): Kacheln, Monster, Gegenstände, Dungeons und alle Feld-Eigenschaften setzen, Karten-Eigenschaften bearbeiten, neue Karten anlegen, laden und speichern, mit Undo, Raster und Test-Spiel.
- **Ereignis-Übersicht** (E) zum Anlegen, Bearbeiten und Löschen von Ereignissen, auch mit Verwandlungen (afbfd77).

### Kräfte-Menü
- Kräfte werden wie im Inventar gewählt: Popup mit „Kraft benutzen“ und „Abbrechen“, klar markierte Auswahl (c205413, 632b8ea, 4fe2ab4).
- Benutzte Kräfte bleiben markiert und werden mit dem Charakter gespeichert. Leertaste schaltet die Markierung um (e89787f).
- **Test-Kräfte pro Level** über das Attribut `powers="..."` in der Karten-XML, auch in generierten Dungeon-Ebenen. Gelernte Level-Kräfte bleiben erhalten (526d82f, b148bbe, 49f8f51).

### Charakter-Bildschirm
- Körperumriss als **DrawNode** statt Body.png (70c7126).

### Übernommene lokale Änderungen von Peter (804cccb, 58a9969)
- **Touch-Steuerung** mit MobileController: Steuerkreuz und die Knöpfe C U P I E, Esc und OK. In den Einstellungen als „Bildschirm-Tasten“ abschaltbar, Standard aus.
- **Klick/Tippen auf die Karte** macht einen Schritt, gedrückt halten läuft weiter.
- **Kreismenü** über Klick auf die Figur oder Tab.
- **Eigenschaften-Bildschirm** als scrollbare Liste (`ui::ListView`). Inventar und Kräfte sind mit Maus und Touch bedienbar.
- **Hauptmenü:** Einstellungen (Musik, Soundeffekte, Sprache), Anleitung / Hilfe, Credits.
- Designer-Hintergrund, Splash-Sheet entfernt.

---

## 03.12.2026
- **Inventar:** Standardmäßig belegt jeder Gegenstand einen eigenen Platz. Stapeln lässt sich mit `stack_items="yes"` in `preferences.xml` einschalten (6e24d8c, 1791d9e).

## 02.12.2026
- Plattform-Einstiegsdateien für Windows und macOS aus der Axmol-Vorlage (bb04219).
- Spieldaten werden beim Start über FileUtils und `Content/manifest.txt` geladen. Das behebt den Zugriff unter Android (fb282a9).

## 17.11.2026
- **Port** von Lost Labyrinth: Portals (PureBasic 3.0.2) nach C++ / Axmol 3.0 (b13a0cc).
