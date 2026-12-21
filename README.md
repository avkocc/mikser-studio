# Mikser Studio

Schlanke Aufnahme-, Mix- und Master-App für den Mac – die „Logic Pro light“ für Vocals auf einen fertigen Beat.
Beats baust du weiter in FL Studio; hier landen Beat + Vocals, werden gemischt, gemastert und exportiert.

## Was drin ist (v0.1)

**Aufnehmen**
- Beat per Drag & Drop oder „Beat laden“ – Datei wird in den Projektordner kopiert, BPM wird aus dem Dateinamen gelesen (z. B. `Beat 140bpm.wav`)
- Vocal-Spuren mit Eingangswahl, Aufnahmebereitschaft (R) und Abhören (I) – live durch die Plugins der Spur (z. B. Waves Tune Real-Time)
- Metronom, 1 Takt Einzähler, Cycle-Bereich (oben im Lineal ziehen)
- **Takes wie in Logic:** neue Aufnahmen liegen oben, der überdeckte Teil alter Takes wird stumm geschaltet (nicht gelöscht). Rechtsklick → „Take wählen“
- **Low-Latency-Modus:** umgeht beim Einsingen alle Plugins mit Verzögerung auf scharfen Spuren und im Master

**Bearbeiten**
- Regionen verschieben (Raster an/aus, ⌥ = frei), Anfang/Ende trimmen, Fade-Griffe oben an den Ecken
- Teilen am Playhead (S), Löschen (⌫), Region-Lautstärke, Stumm, Rückgängig/Wiederholen
- Zoom mit ⌘ + Scrollen, horizontal scrollen mit dem Trackpad

**Mixen & Mastern**
- Kanalzüge mit 6+ Insert-Slots, Pan, Fader, Stereo-Pegelanzeige mit Clip-LED
- Plugin-Menü sortiert nach **Waves**, **Mikser**, weitere Hersteller, eingebaute Effekte (AU + VST3, AU bevorzugt)
- Master-Kette für Mastering-Plugins
- Plugin-Scan im eigenen Prozess – ein abstürzendes Plugin reißt die App nicht mit

**Export**
- Mixdown als WAV 24 / 16 Bit (mit Dither), ganzer Song oder Cycle-Bereich
- Lautheit: unverändert, −14 LUFS (Streaming) oder −9 LUFS (laut), True Peak max. −1 dB
- Stems: jede Spur einzeln (z. B. fürs Studio deines Kollegen)

**Design**
- Grafit-Look wie Logic, mit Mikser-Akzentfarbe, Inter- und JetBrains-Mono-Schrift (beide OFL)
- Inspector links (I): Kanalzug der gewählten Spur + Master
- Mixer unten (X), Höhe per Trennleiste ziehbar
- Startbildschirm mit „Neues Projekt“, „Öffnen“ und zuletzt benutzten Songs

**Sonstiges**
- Projekte unter `~/Musik/Mikser Studio/<Songname>/` – alles relativ, Ordner lässt sich verschieben
- Automatisches Speichern alle 60 s und nach jeder Aufnahme

## Tastenkürzel

| Taste | Funktion |
|---|---|
| Leertaste | Play / Stop |
| R | Aufnahme |
| Enter | Zum Anfang |
| C | Cycle an/aus |
| K | Metronom |
| X | Mixer ein/aus |
| I | Inspector ein/aus |
| S | Region am Playhead teilen |
| ⌫ | Region löschen |
| ⌘Z / ⇧⌘Z | Rückgängig / Wiederholen |
| ⌘T | Neue Spur |
| ⌘S / ⌘E | Speichern / Exportieren |

## Bauen

Der Mac-Build läuft automatisch über GitHub Actions (`.github/workflows/build-mac.yml`) und liegt danach unter *Actions → Artifacts* als `Mikser-Studio-mac.zip`.
Bei einem Tag `v*` wird zusätzlich ein Release angelegt.

Lokal (Xcode-Command-Line-Tools + CMake):

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
open "build/MikserStudio_artefacts/Release/Mikser Studio.app"
```

Die App ist nur ad-hoc signiert. Nach dem Download einmal:

```bash
xattr -cr "/Applications/Mikser Studio.app"
```

Funktionstest ohne Audio-Hardware:

```bash
"Mikser Studio.app/Contents/MacOS/Mikser Studio" --selftest beat.wav vocal.wav ./testausgabe
```

## Lizenz

Mikser Studio nutzt die [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) (GPLv3) und [JUCE](https://juce.com) (AGPLv3).
Deshalb steht auch Mikser Studio unter der **GNU AGPLv3** – siehe `LICENSE.md`.
