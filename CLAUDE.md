Shuttered v1.4.10 · Build 46 · 2026-12-30 · CLAUDE.md

# Shuttered

Rhythmisches Gate (Shutter) als VST3 + Standalone für Reaper unter Windows. Früher „Housi Shutter“ bzw. „Housi-Shuttered“.
Kostenlos, darf weitergegeben werden. Verteilung über GitHub Releases. Ein Laie testet bereits.
Gemeinsame Regeln: ..\CLAUDE.md

## Stand
- Beta-Phase (seit 29.11.2026 wieder, vorher Release), aktuell v1.4.10 · Build 46. Offene Punkte stehen in RoadMap.txt (F1, F2, F3, F9, F10, F12, F13, F16 bis F19): zuerst lesen.
- Build 46 ist lokal zu testen (Installer mit Auswahl am Schluss, Rechtstexte, Phasen-Abzeichen, Update: Version aus Dateiname, SHA-256-Prüfung, Update-Suche standardmässig aus, App-Name, neuer Schriftzug und Icon in Hypik, Mauszeiger, glasige Tasten, Zoom wie RoutedMidi, Preset-Leiste bei schmalem Fenster).

## Dateien
- RoadMap.txt, Changelog.txt, ANLEITUNG.txt
- Rechtstexte.txt, Rechtstexte_EN.txt: Texte im Fenster TIPPS > Rechtstexte, beim Build eingebettet (beide Sprachen zusammen ändern)
- CMakeLists.txt: Version (project(HousiShutter VERSION ...)), HOUSI_PHASE, HOUSI_BUILD, HOUSI_GITHUB_REPO
- build.bat: baut, sammelt in „fertig“, erstellt den Installer (installer\HousiShutter.iss)
- Source\ConsoleLookAndFeel.h: Quelle der Carbon-Werte

## Versionsregel
- Dreistellig X.Y.Z: kleine Änderung = letzte Zahl +1, grössere = zweite Zahl +1, die erste bestimmt Housi.
- Build-Nummer fortlaufend (seit v1.3.0, früher Zeitstempel).
- Seit 28.11.2026 (v1.4.1) zählt jede Änderung die Version hoch, auch solange die Version noch nicht veröffentlicht ist.
- Dateinamen mit „v“: Shuttered-Setup-vX.Y.Z-BuildN.exe, Release-Notes-vX.Y.Z.md (ältere bis 1.3.0 ohne „v“, bleiben so).

## Wichtig zu wissen
- Produktname überall „Shuttered“. Interne Kennungen (Plugin-Kennung, Installer-AppId, CMake-Ziel HousiShutter) bleiben unverändert.
- Datenordner %APPDATA%\Shuttered, Übernahme aus „Housi-Shuttered“ / „Housi Shutter“.
- GitHub-Repo: housi666/Shuttered (umbenannt am 29.11.2026, vorher Housi-Shuttered, alte Adresse leitet weiter).
- Akzentfarben: Cyan #4dd4ff mit Gelb #ffd23a.
- Zoom und Startgrösse wie RoutedMidi (Mausrad zoomt, Fenstergrösse global in Shuttered.settings: windowW/windowH).
  Abweichung (28.11.2026): über Reglern und Tempo-Drehrad dreht das Mausrad den Wert, dort zoomt Ctrl + Mausrad.
  Entwurf: Höhe 690, Mindestbreite 1180, Breite sonst frei (RoutedMidi: 680/780). Unter 1320 Breite wird die Preset-Leiste
  stufenweise enger (Schrift 13 bis 10.5, Abstände, Preset-Auswahl), damit das Pult bei 1180 × 680 die ganze Höhe füllt (28.11.2026).
- Achtung: build.bat löscht den Ordner „fertig“ jedes Mal komplett. Dort nichts Eigenes ablegen.
- Git: lokales Repository (GitHub Desktop, Zweig main). .gitignore hält build, fertig, installer\Output und alle .exe draussen.
  Hochladen (Push) macht Housi selbst mit GitHub Desktop. GitHub-Releases nie als "Pre-release" markieren (Update-Funktion liest nur releases/latest).
