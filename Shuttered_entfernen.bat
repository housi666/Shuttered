@rem Shuttered v1.4.12 · Build 48 · 2026-12-30
@echo off
rem ============================================================
rem  Shuttered (auch Housi-Shuttered / Housi Shutter) komplett vom Rechner entfernen
rem  (Plugin, alte Versionen, alte JSFX, Reaper-Plugin-Liste)
rem  Presets und Einstellungen bleiben erhalten.
rem ============================================================

rem --- Administratorrechte holen (fragt einmal nach) ---
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)

title Shuttered entfernen
echo ============================================
echo   Shuttered komplett entfernen
echo ============================================
echo.

rem --- Reaper muss geschlossen sein ---
:checkreaper
tasklist /fi "imagename eq reaper.exe" 2>nul | find /i "reaper.exe" >nul
if not errorlevel 1 (
  echo [ACHTUNG] Reaper ist noch geoeffnet. Bitte Reaper schliessen,
  echo           dann hier eine Taste druecken.
  pause >nul
  goto checkreaper
)

rem --- Standalone-App schliessen, falls offen ---
taskkill /im "Shuttered.exe" /f >nul 2>&1
taskkill /im "Housi-Shuttered.exe" /f >nul 2>&1
taskkill /im "Housi Shutter.exe" /f >nul 2>&1

rem --- Normales Deinstallieren, falls installiert ---
for %%U in ("%ProgramFiles%\Shuttered\unins000.exe" "%ProgramFiles%\Housi-Shuttered\unins000.exe" "%ProgramFiles%\Housi Shutter\unins000.exe") do (
  if exist "%%~U" (
    echo Deinstalliere ueber: %%~U
    "%%~U" /VERYSILENT /NORESTART
  )
)

rem --- Plugins in allen ueblichen Ordnern ---
for %%P in (
  "%CommonProgramFiles%\VST3\Shuttered.vst3"
  "%CommonProgramFiles%\VST3\Housi-Shuttered.vst3"
  "%CommonProgramFiles%\VST3\Housi Shutter.vst3"
  "%CommonProgramFiles%\VST3\HousiShutter.vst3"
  "%CommonProgramFiles(x86)%\VST3\Shuttered.vst3"
  "%CommonProgramFiles(x86)%\VST3\Housi-Shuttered.vst3"
  "%CommonProgramFiles(x86)%\VST3\Housi Shutter.vst3"
  "%LOCALAPPDATA%\Programs\Common\VST3\Shuttered.vst3"
  "%LOCALAPPDATA%\Programs\Common\VST3\Housi-Shuttered.vst3"
  "%LOCALAPPDATA%\Programs\Common\VST3\Housi Shutter.vst3"
  "%ProgramFiles%\VST3\Shuttered.vst3"
  "%ProgramFiles%\VST3\Housi-Shuttered.vst3"
  "%ProgramFiles%\VST3\Housi Shutter.vst3"
  "%ProgramFiles%\Steinberg\VSTPlugins\Shuttered.vst3"
  "%ProgramFiles%\Steinberg\VSTPlugins\Housi-Shuttered.vst3"
  "%ProgramFiles%\Steinberg\VSTPlugins\Housi Shutter.vst3"
  "%APPDATA%\REAPER\UserPlugins\Shuttered.vst3"
  "%APPDATA%\REAPER\UserPlugins\Housi-Shuttered.vst3"
  "%APPDATA%\REAPER\UserPlugins\Housi Shutter.vst3"
  "%ProgramFiles%\Shuttered"
  "%ProgramFiles%\Housi-Shuttered"
  "%ProgramFiles%\Housi Shutter"
) do (
  if exist "%%~P" (
    echo   entfernt: %%~P
    rmdir /s /q "%%~P" 2>nul
    del /f /q "%%~P" 2>nul
  )
)

rem --- Alte JSFX-Version ---
if exist "%APPDATA%\REAPER\Effects" (
  for /r "%APPDATA%\REAPER\Effects" %%F in ("Housi Shutter*" "HousiShutter*" "Housi_Shutter*" "Housi-Shuttered*") do (
    if exist "%%~F" (
      echo   entfernt: %%~F
      del /f /q "%%~F"
    )
  )
)

rem --- Verknuepfungen ---
for %%L in (
  "%PUBLIC%\Desktop\Shuttered.lnk" "%USERPROFILE%\Desktop\Shuttered.lnk"
  "%PUBLIC%\Desktop\Housi-Shuttered.lnk" "%PUBLIC%\Desktop\Housi Shutter.lnk"
  "%USERPROFILE%\Desktop\Housi-Shuttered.lnk" "%USERPROFILE%\Desktop\Housi Shutter.lnk"
) do if exist "%%~L" del /f /q "%%~L"
for %%G in (
  "%ProgramData%\Microsoft\Windows\Start Menu\Programs\Shuttered"
  "%ProgramData%\Microsoft\Windows\Start Menu\Programs\Housi-Shuttered"
  "%ProgramData%\Microsoft\Windows\Start Menu\Programs\Housi Shutter"
) do if exist "%%~G" rmdir /s /q "%%~G"

rem --- Reaper-Plugin-Liste zuruecksetzen ---
if exist "%APPDATA%\REAPER\reaper-vstplugins64.ini" (
  del /f /q "%APPDATA%\REAPER\reaper-vstplugins64.ini"
  echo   Reaper-Plugin-Liste zurueckgesetzt
)

echo.
echo ============================================
echo   Fertig. Shuttered ist entfernt.
echo   Presets und Einstellungen sind noch in
echo   %APPDATA%\Shuttered (zum Behalten).
echo   Reaper liest beim naechsten Start alle
echo   Plugins neu ein.
echo ============================================
pause
