@rem Shuttered v1.4.11 · Build 47 · 2026-12-30
@echo off
setlocal
cd /d "%~dp0"

rem --- Version und Phase aus CMakeLists.txt lesen (dort von Hand aendern) ---
set "VER=?"
set "PHASE=?"
set "BLD=?"
for /f "tokens=4 delims=() " %%a in ('findstr /b /c:"project(HousiShutter VERSION" CMakeLists.txt') do set "VER=%%a"
for /f "tokens=3 delims=() " %%a in ('findstr /b /c:"set(HOUSI_PHASE" CMakeLists.txt') do set "PHASE=%%a"
for /f "tokens=3 delims=() " %%a in ('findstr /b /c:"set(HOUSI_BUILD" CMakeLists.txt') do set "BLD=%%a"

title Shuttered %VER% %PHASE% Build %BLD%
echo ============================================
echo   Shuttered - Build
echo   Version: %VER%
echo   Phase:   %PHASE%
echo   Build:   %BLD%
echo ============================================

where cmake >nul 2>nul
if errorlevel 1 (
    echo CMake nicht gefunden!
    pause
    exit /b 1
)

where git >nul 2>nul
if errorlevel 1 (
    echo Git nicht gefunden!
    pause
    exit /b 1
)

echo.
rem --- Wurde der Projektordner verschoben? Dann alten Build-Ordner entfernen ---
if exist "build\CMakeCache.txt" (
  findstr /i /c:"CMAKE_HOME_DIRECTORY:INTERNAL=%CD:\=/%" "build\CMakeCache.txt" >nul 2>nul
  if errorlevel 1 (
    echo Projektordner wurde verschoben - Build-Ordner wird neu aufgebaut...
    rmdir /s /q build
  )
)

echo Baue Shuttered %VER% %PHASE% (Build %BLD%)
echo.
echo Schritt 1/3: CMake konfigurieren...

cmake -S . -B build > build_log.txt 2>&1
if errorlevel 1 goto fehler

echo.
echo Schritt 2/3: Kompilieren... (kann einige Minuten dauern, Details in build_log.txt)

cmake --build build --config Release >> build_log.txt 2>&1
if errorlevel 1 goto fehler

echo.
echo Schritt 3/3: Dateien in "fertig" sammeln...

set "OUT=build\HousiShutter_artefacts\Release"
if exist fertig rmdir /s /q fertig
mkdir fertig
xcopy /e /i /y /q "%OUT%\VST3\Shuttered.vst3" "fertig\Shuttered.vst3" >nul
copy /y "%OUT%\Standalone\Shuttered.exe" "fertig\" >nul

set /p VER=<build\version.txt
set /p PHASE=<build\phase.txt
set /p BLD=<build\build.txt

rem --- Installer (nur wenn Inno Setup installiert ist) ---
rem     sucht Inno Setup 7 und 6 (64- und 32-Bit-Ordner)
set "ISCC="
for %%I in ("%ProgramFiles%\Inno Setup 7\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe") do (
  if not defined ISCC if exist "%%~I" set "ISCC=%%~I"
)
if not defined ISCC goto keininstaller
echo Installer wird erstellt...
if exist installer\Output rmdir /s /q installer\Output
"%ISCC%" /Q "/DAppVersion=%VER%" "/DAppBuild=%BLD%" installer\HousiShutter.iss
if errorlevel 1 goto installerfehler
copy /y "installer\Output\*.exe" "fertig\" >nul
goto ende

:keininstaller
echo Hinweis: Inno Setup nicht gefunden - kein Installer erstellt.
goto ende

:installerfehler
echo Hinweis: Installer konnte nicht erstellt werden. App und Plugin sind trotzdem fertig.
goto ende

:ende
echo.
echo BUILD ERFOLGREICH!  Version %VER% %PHASE% (Build %BLD%)
echo Alles liegt im Ordner "fertig".
echo.
start "" "%cd%\fertig"
pause
exit /b 0

:fehler
echo.
findstr /i /c:"error" build_log.txt
echo.
echo BUILD FEHLGESCHLAGEN!  Vollstaendiges Protokoll: build_log.txt
pause
exit /b 1
