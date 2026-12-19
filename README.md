# CurveDuck – Sidechain-/Volume-Shaper (VST3)

Frei formbare Lautstärkekurve statt Sidechain-Compressor, im Stil von ShaperBox (Volume) und Flux Mini.
Format: VST3 (Windows, 64 Bit), C++17 mit JUCE 8.

---------------------------------------------------------------------------

## Teil 1 – Kompilieren unter Windows (Visual Studio)

### Einmalig installieren
1. **Visual Studio 2022 Community** (kostenlos): https://visualstudio.microsoft.com/
   Im Installer die Arbeitslast **"Desktopentwicklung mit C++"** anhaken (enthält CMake und MSVC).
2. **Git für Windows**: https://git-scm.com/download/win (JUCE wird automatisch damit geladen).
3. Internetverbindung beim ersten Konfigurieren (lädt JUCE 8.0.6 von GitHub, ca. 100 MB).

### Bauen
1. Den Ordner `CurveDuck` (mit `CMakeLists.txt` und `Source/`) z. B. nach `C:\Dev\CurveDuck` entpacken.
   Pfad ohne Leerzeichen/Umlaute ist am sichersten.
2. Startmenü: **"x64 Native Tools Command Prompt for VS 2022"** öffnen und eingeben:

   ```
   cd C:\Dev\CurveDuck
   cmake -S . -B build -A x64
   cmake --build build --config Release
   ```
   Das erste Konfigurieren dauert ein paar Minuten (JUCE-Download), das Bauen ebenfalls.

3. Fertig. Das Plugin liegt hier (ein **Ordner**, kein einzelnes File – das ist bei VST3 normal):

   ```
   C:\Dev\CurveDuck\build\CurveDuck_artefacts\Release\VST3\CurveDuck.vst3\
   ```

### Alternative: in der Visual-Studio-Oberfläche
`Datei > Öffnen > Ordner...` den Ordner `CurveDuck` wählen, oben **x64-Release** einstellen,
`Erstellen > Alle erstellen`. Das Ergebnis liegt im selben `...\VST3\CurveDuck.vst3`.

### Häufige Probleme
| Meldung | Lösung |
|---|---|
| `git` / `FetchContent` Fehler | Git installieren, neues Terminal öffnen, Internet prüfen |
| `Could not find compiler` | Terminal "x64 Native Tools Command Prompt" benutzen oder C++-Arbeitslast nachinstallieren |
| Zugriff verweigert beim Kopieren | Nicht direkt nach `C:\Program Files` bauen lassen, manuell kopieren (siehe unten) |

---------------------------------------------------------------------------

## Teil 2 – In FL Studio verwenden

### 1. Plugin installieren
Den kompletten Ordner **`CurveDuck.vst3`** nach

```
C:\Program Files\Common Files\VST3\
```
kopieren (Administratorrechte bestätigen). FL Studio scannt diesen Ordner automatisch.

### 2. Plugin-Scan
1. FL Studio öffnen > **Options > Manage plugins**.
2. Prüfen, dass unter "Plugin search paths" `C:\Program Files\Common Files\VST3` steht.
3. Unten auf **"Find installed plugins"** (Scan) klicken. CurveDuck erscheint in der Liste, Häkchen setzen
   (bei Bedarf **"Verify plugins"** aktivieren, falls es nicht auftaucht).
4. Falls CurveDuck nicht auftaucht: FL Studio komplett neu starten und noch einmal scannen.

### 3. Plugin laden
1. Im Mixer auf den Effekt-Slot des gewünschten Kanals klicken (z. B. Bass-Spur, Synth, Pad).
2. Im Menü **CurveDuck** wählen (steht unter "Installed > Effects", ggf. in der Kategorie "Fx/Dynamics").
3. Kurve auswählen, **Speed** einstellen. Die Kurve läuft synchron zum Projekt-Tempo (SYNC) oder frei in Hz.
   Es ist **kein Sidechain-Routing nötig**: Die Kurve ersetzt den Kick-Trigger.

### 4. Automation Clip für Speed erstellen
1. Mit der **rechten Maustaste auf den SPEED-Regler** im Plugin klicken (öffnet das FL-Menü).
   Falls kein Menü erscheint: Regler im Plugin einmal bewegen, im FL-Plugin-Rahmen die Parameterliste
   öffnen und dort Rechtsklick auf "Speed". Oder Automation aufnehmen: Record-Knopf > "Automation",
   Projekt abspielen und den Regler drehen.
2. **"Create automation clip"** wählen. In der Playlist erscheint ein Automation Clip.
3. Clip in der Playlist an die gewünschte Stelle ziehen und die Linie bzw. Punkte zeichnen:
   - Drop: hohe Werte = schnelle Taktwerte (z. B. 1/16)
   - Break: niedrige Werte = langsame Taktwerte (z. B. 1/2 oder 1 Bar)
4. Das Gleiche geht mit **jedem anderen Regler** und Schalter: SYNC/HZ-Umschalter, Depth, Smooth, Phase,
   Tension, Mix, Output, Bypass, Retrigger und die **Preset-Kurvenauswahl** (Parameter "Curve Preset").
   Tipp: Alternativ in der Plugin-Leiste das **Zahnrad > "Browse parameters"** wählen, dort sind alle
   Parameter aufgelistet und per Rechtsklick automatisierbar.

Hinweise zur Automation:
- Der Speed-Regler ist ein einziger Regler (0-100 %). Im SYNC-Modus rastet er auf Taktwerte ein
  (1/32T bis 1/1 und 2 bzw. 4 Bars), im HZ-Modus läuft er stufenlos von 0,05 bis 50 Hz.
  Wird der Modus per Automation umgeschaltet, ändert sich die Anzeige am Regler automatisch.
- Sollen mehrere Taktwerte nacheinander laufen: Im Clip stufige Punkte (Hold/Stairs) verwenden.
- Alle Parameter werden intern geglättet, Sprünge in der Automation knacken nicht.

---------------------------------------------------------------------------

## Bedienung

| Aktion | So geht's |
|---|---|
| Punkt setzen | Klick in leere Fläche (sofort weiterziehbar) |
| Punkt verschieben | Ziehen |
| Punkt löschen | Doppelklick (oder Rechtsklick) auf den Punkt |
| Krümmung ändern | Segment zwischen zwei Punkten nach oben/unten ziehen |
| Krümmung zurücksetzen | Rechtsklick auf das Segment |
| Freihand | **DRAW** einschalten, mit gedrückter Maus malen, beim Loslassen wird zu Punkten geglättet |
| Raster | **SNAP** (1/16 horizontal, 1/8 vertikal) |
| Spiegeln / Invertieren | **FLIP** (links/rechts) und **INVERT** (oben/unten) |
| Undo / Redo | **UNDO / REDO** oder Strg+Z / Strg+Y |
| Preset-Kurven | Pfeile `<` `>` oder Klick auf die Preset-Box (mit Mini-Vorschau) |
| Eigene Kurve speichern/laden | Preset-Box > "Aktuelle Kurve speichern ..." bzw. "Eigene Kurven" |

Eigene Kurven liegen unter `Dokumente\CurveDuck\Curves\*.cdcurve` und lassen sich weitergeben.

### Regler
- **SPEED** + **SYNC/HZ**: Länge eines Kurvenzyklus (Taktwert zum Host-Tempo oder freie Frequenz).
- **DEPTH**: Stärke der Absenkung (0 % = keine Wirkung, 100 % = volle Kurve).
- **SMOOTH**: Glättung der Kurve (verhindert Knackser bei steilen Kanten, 0,4 bis 60 ms).
- **PHASE**: Startversatz der Kurve im Zyklus (0 bis 360 Grad).
- **TENSION**: Verbiegt alle Segmente gleichzeitig (negativ = schneller Anstieg, positiv = langsamer).
- **MIX**: Dry/Wet. **OUTPUT**: Ausgangspegel (-24 bis +12 dB). **BYPASS**: weiches Umgehen.
- **RETRIGGER**: `Free` = folgt dem Projekt-Takt, `Bar Start` = Neustart am Taktanfang / Transport-Start,
  `MIDI Note` = Neustart bei jeder eingehenden MIDI-Note.

### Wichtig zum MIDI-Retrigger in FL Studio
FL Studio gibt MIDI an Effekte nur weiter, wenn sie dafür geroutet sind. Im Plugin-Wrapper (Zahnrad-Menü)
bei **"MIDI > Input port"** eine Portnummer einstellen und im Kanal-Rack (Channel Settings > "MIDI > Output port")
des Synths dieselbe Portnummer als Output setzen. Dann löst jede Note den Neustart der Kurve aus.
Ohne MIDI-Routing funktionieren `Free` und `Bar Start` ganz normal.

---------------------------------------------------------------------------

## Technik / Projektstruktur

```
CurveDuck/
  CMakeLists.txt
  Source/
    PluginProcessor.h/.cpp   DSP, 11 automatisierbare Parameter (APVTS), State, Host-Sync
    CurveModel.h/.cpp        Kurve (Punkte + Tension), 2048er-Lookup-Tabelle, Freihand-Glättung
    Presets.h/.cpp           14 Factory-Kurven, eigene Kurven speichern/laden
    CurveEditor.h/.cpp       Kurvenfeld (Zeichnen, Drag, Playhead, Live-Wellenform)
    PluginEditor.h/.cpp      Oberfläche, Preset-Leiste, Regler
    NeonUI.h                 Neon-Look, Regler und Buttons mit Hover-Animation
```

Parameter-IDs (fest, nicht ändern, sonst brechen Automation Clips in alten Projekten):
`speed`, `speedMode`, `depth`, `smooth`, `phase`, `tension`, `mix`, `gain`, `bypass`, `preset`, `retrig`.

DSP: Kurve > 2048-Punkte-LUT (lineare Interpolation) > Gain pro Sample; Phase aus Host-Position (PPQ) im
SYNC-Modus bzw. freilaufend aus Hz; Slew-Glättung (SMOOTH) und 20 ms-Rampen für Depth/Mix/Output/Bypass.
Stereo/Mono, 44,1 bis 96 kHz (und darüber), **keine Latenz**. Die Kurve steckt im Plugin-State und wird
mit dem FL-Projekt gespeichert.
