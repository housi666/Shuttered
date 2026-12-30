@rem Shuttered v1.4.12 · Build 48 · 2026-12-30
@echo off
cd /d "%~dp0"
set DEST=%CommonProgramFiles%\VST3
if not exist "fertig\Shuttered.vst3" (
  echo Zuerst build.bat ausfuehren.
  pause & exit /b 1
)

rem --- Reaper muss geschlossen sein ---
tasklist /fi "imagename eq reaper.exe" 2>nul | find /i "reaper.exe" >nul
if not errorlevel 1 (
  echo [ACHTUNG] Reaper ist noch geoeffnet. Bitte Reaper schliessen und nochmals starten.
  pause & exit /b 1
)

echo ============================================
echo   Alte Versionen (Housi Shutter, Housi-Shuttered) entfernen
echo ============================================

rem --- Alte JSFX-Version (auch in Unterordnern von REAPER\Effects) ---
for %%D in ("%APPDATA%\REAPER\Effects" "%APPDATA%\REAPER\Data\Effects") do (
  if exist "%%~D" (
    for /r "%%~D" %%F in ("Housi Shutter*" "HousiShutter*" "Housi_Shutter*") do (
      if exist "%%~F" (
        echo   entfernt: %%~F
        del /f /q "%%~F"
      )
    )
  )
)

rem --- Alte / doppelte Plugin-Kopien ---
for %%P in (
  "%CommonProgramFiles%\VST3\Housi Shutter.vst3"
  "%CommonProgramFiles%\VST3\HousiShutter.vst3"
  "%CommonProgramFiles(x86)%\VST3\Housi Shutter.vst3"
  "%CommonProgramFiles(x86)%\VST3\HousiShutter.vst3"
  "%LOCALAPPDATA%\Programs\Common\VST3\Housi Shutter.vst3"
  "%LOCALAPPDATA%\Programs\Common\VST3\HousiShutter.vst3"
  "%ProgramFiles%\VST3\Housi Shutter.vst3"
  "%ProgramFiles%\VSTPlugins\Housi Shutter.vst3"
  "%ProgramFiles%\Steinberg\VSTPlugins\Housi Shutter.vst3"
  "%APPDATA%\REAPER\UserPlugins\Housi Shutter.vst3"
  "%APPDATA%\REAPER\UserPlugins\HousiShutter.vst3"
  "%CommonProgramFiles%\VST3\Housi-Shuttered.vst3"
  "%CommonProgramFiles(x86)%\VST3\Housi-Shuttered.vst3"
  "%LOCALAPPDATA%\Programs\Common\VST3\Housi-Shuttered.vst3"
  "%APPDATA%\REAPER\UserPlugins\Housi-Shuttered.vst3"
  "%CommonProgramFiles%\VST3\Shuttered.vst3"
) do (
  if exist "%%~P" (
    echo   entfernt: %%~P
    rmdir /s /q "%%~P" 2>nul
    del /f /q "%%~P" 2>nul
  )
)

rem --- Reaper-Plugin-Liste zuruecksetzen (Reaper sucht beim Start neu) ---
if exist "%APPDATA%\REAPER\reaper-vstplugins64.ini" (
  del /f /q "%APPDATA%\REAPER\reaper-vstplugins64.ini"
  echo   Reaper-Plugin-Liste zurueckgesetzt
)

echo.
echo ============================================
echo   Neues Plugin installieren
echo ============================================
if not exist "%DEST%" mkdir "%DEST%"
xcopy /e /i /y /q "fertig\Shuttered.vst3" "%DEST%\Shuttered.vst3"
if errorlevel 1 (
  echo [FEHLER] Kopieren nicht moeglich. Rechtsklick - "Als Administrator ausfuehren".
  pause & exit /b 1
)
echo Installiert nach: %DEST%\Shuttered.vst3
echo.
echo Reaper starten - die Plugins werden automatisch neu eingelesen.
echo Im FX-Browser gibt es danach nur noch "VST3: Shuttered".
pause
