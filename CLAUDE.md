Shuttered v1.7.3 · Build 58 · 2026-12-31 · CLAUDE.md

# Shuttered

Rhythmisches Gate (Shutter) als VST3 + Standalone für Reaper unter Windows. Früher „Housi Shutter“ bzw. „Housi-Shuttered“.
Kostenlos, darf weitergegeben werden. Verteilung über GitHub Releases. Ein Laie testet bereits.
Gemeinsame Rules: Repo Claude-Rules, %USERPROFILE%\Documents\GitHub\Claude-Rules\CLAUDE.md (allgemein) und Plugins\CLAUDE.md (Plugins). ..\CLAUDE.md verweist nur noch dorthin.

## Stand
- Beta-Phase (seit 29.11.2026 wieder, vorher Release), aktuell v1.7.3 · Build 58. Offene Punkte stehen in RoadMap.txt (F9, F12, F13, F24): zuerst lesen.
- Build 46 ist von Housi getestet (30.12.2026) und als Release v1.4.10 auf GitHub.
- Build 47 (Schrift-Hinweis nach Rules P59) ist als Release v1.4.11 auf GitHub (30.12.2026).
- Build 48 (eigene Mauszeiger, Auswahl Zeigefinger oder Mittelfinger, Standalone-App behält Einstellungen) ist als Release v1.4.12 auf GitHub (30.12.2026) und von Housi getestet, auch das Update aus dem Plugin.
- Build 49 (Potis drehen zur Maus, Mauszeiger auf allen Klickflächen) und Build 50 (Finger auch über Potis) sind gebaut.
- Build 51 (v1.5.0: Theme Leiterplatte, Glas-Potis, Tempo-Fader) und Build 52 (v1.5.1: Dateiversion berichtigt) sind gebaut und von Housi in Reaper getestet (31.12.2026).
- Build 53 (v1.5.2: Mausrad-Zoom entfernt) ist von Housi gebaut und in Reaper getestet (31.12.2026).
- Build 54 (v1.6.0: Powerbutton statt MUTE, Ein/Aus automatisierbar, Infofenster) ist von Housi gebaut (31.12.2026).
- Build 55 (v1.7.0: Taste KILL, Powerbutton mit dunklen Anzeigen und Einschalt-Animation) ist von Housi gebaut (31.12.2026).
- Build 56 (v1.7.1: Housi-Logo beim Einschalten grösser und mittig) und Build 57 (v1.7.2: Infofenster mit einem Tipp pro Zeile) sind von Housi gebaut (31.12.2026).
- Build 58 (v1.7.3: KILL-Automation berichtigt) ist als Release v1.7.3 auf GitHub (31.12.2026), enthält alles seit Build 49. Bekannt: KILL-Automation reagiert in Reaper nicht immer, vorerst so gelassen (Housi).
- Zur Automation nur KILL (Parameter «kill», Bypass solange gedrückt). Der Powerbutton ist bewusst kein Parameter (powerOn, im Projekt gespeichert) (Housi, 31.12.2026).

## Dateien
- RoadMap.txt, Changelog.txt, ANLEITUNG.txt
- Rechtstexte.txt, Rechtstexte_EN.txt: Texte im Fenster TIPPS > Rechtstexte, beim Build eingebettet (beide Sprachen zusammen ändern)
- CMakeLists.txt: Version (project(HousiShutter VERSION ...)), HOUSI_PHASE, HOUSI_BUILD, HOUSI_GITHUB_REPO
- build.bat: führt Housi selbst aus (seit 31.12.2026), Claude baut nur eine Testkopie ausserhalb des Projekts und meldet, wenn alles bereit ist. Baut, sammelt in „fertig“, erstellt den Installer (installer\HousiShutter.iss)
- veroeffentlichen.ps1: legt das GitHub-Release an und löscht danach ältere (neuestes und vorletztes bleiben, Tags immer, Rules P60). Zuerst mit -Probelauf, echt nur auf Anweisung von Housi.
- Source\ConsoleLookAndFeel.h: Quelle der Carbon-Werte
- Source\Design.h: Wahl des Themes und LED-Einstellungen (Schlüssel design, knobLed, faderLed; "theme" ist Hell/Dunkel). Source\BoardArt.h: Platine, Glasplatten, Schrauben
- Shuttered-Theme-Carbon.svg, Shuttered-Theme-Leiterplatte.svg: Ablage, ein Bild je Theme. Entwurf-Leiterplatten-Theme.svg: Entwurf 7
- Infofenster: Texte nur in fillInfos und den addInfos-Funktionen (PluginEditor.cpp), setTooltip nirgends verwenden. Jede neue Taste bekommt einen Text, ein Tipp pro Zeile (\n), ohne Punkt am Schluss (Housi, 31.12.2026). Source\InfoHover.h
- Mauszeiger: nur MainPanel::cursorFor entscheidet, setMouseCursor nirgends verwenden. Eigene Klickflächen melden sich über CursorTheme::Zones.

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
- Startgrösse wie RoutedMidi (Fenstergrösse global in Shuttered.settings: windowW/windowH).
  Abweichung (Housi, 31.12.2026, ersetzt X31): kein Zoom mit dem Mausrad, auch nicht mit Ctrl. Grund: Auswahl und Fensterziehen genügen und sind angenehmer.
  Zoom nur über das Menü neben TIPPS, die Einstellungen und das Fenster. Über Reglern und Tempo-Fader ändert das Mausrad den Wert.
  Entwurf: Höhe 690, Mindestbreite 1180, Breite sonst frei (RoutedMidi: 680/780). Unter 1320 Breite wird die Preset-Leiste
  stufenweise enger (Schrift 13 bis 10.5, Abstände, Preset-Auswahl), damit das Pult bei 1180 × 680 die ganze Höhe füllt (28.11.2026).
- build.bat ersetzt in „fertig“ nur Shuttered.exe und Shuttered.vst3 und legt alte Shuttered-Setup-*.exe in den Papierkorb (seit 30.12.2026, Rules P60). Anderes bleibt liegen. build und installer\Output werden ersetzt.
- Git: lokales Repository (GitHub Desktop, Zweig main). .gitignore hält build, fertig, installer\Output und alle .exe draussen.
  Commit, Push und GitHub-Release macht Claude, aber nur auf ausdrückliche Anweisung von Housi (seit 30.12.2026, vorher Housi selbst). GitHub-Releases nie als "Pre-release" markieren (Update-Funktion liest nur releases/latest).
