; Shuttered v1.4.10 · Build 46 · 2026-12-30
; Installer fuer Shuttered (Inno Setup 6 oder 7)
; AppId bleibt gleich wie bei "Housi Shutter" / "Housi-Shuttered" -> alte Installation wird ersetzt
#define AppName "Shuttered"
#define OldName "Housi Shutter"
#define OldName2 "Housi-Shuttered"
; AppVersion und AppBuild werden von build.bat automatisch uebergeben
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef AppBuild
  #define AppBuild "dev"
#endif
#define Build "..\build\HousiShutter_artefacts\Release"

[Setup]
AppId={{F611271F-A6BF-4BB4-93D0-D59676402F02}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion} (Build {#AppBuild})
VersionInfoVersion={#AppVersion}
AppPublisher=Housi Guntern (Instagram / TikTok @housi_666)
AppContact=Instagram / TikTok @housi_666
AppSupportURL=https://www.instagram.com/housi_666/
AppCopyright=(c) Housi Guntern - Instagram / TikTok @housi_666
VersionInfoCompany=Housi Guntern (@housi_666)
VersionInfoCopyright=(c) Housi Guntern - Instagram / TikTok @housi_666
VersionInfoDescription=Shuttered Setup - Housi Guntern (@housi_666)
VersionInfoProductName=Shuttered
AppPublisherURL=https://github.com/housi666/Shuttered
AppUpdatesURL=https://github.com/housi666/Shuttered/releases
DefaultDirName={autopf}\{#AppName}
UsePreviousAppDir=no
UsePreviousGroup=no
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=Shuttered-Setup-v{#AppVersion}-Build{#AppBuild}
SetupIconFile=..\Resources\icon.ico
UninstallDisplayIcon={app}\{#AppName}.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
; Laufende App / Reaper erkennen und zum Schliessen auffordern
CloseApplications=yes
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Komplett (App + Plugin)"
Name: "custom"; Description: "Benutzerdefiniert"; Flags: iscustom

[Components]
Name: "app"; Description: "Standalone-App"; Types: full custom
Name: "vst3"; Description: "VST3-Plugin (Reaper, Ableton, Cubase, ...)"; Types: full custom

[CustomMessages]
german.ReaperRunning=Reaper ist noch geöffnet.%n%nBitte Reaper zuerst schliessen und dann auf "Wiederholen" klicken.
english.ReaperRunning=Reaper is still running.%n%nPlease close Reaper first, then click "Retry".
german.FinishAsk=Wie weiter?
english.FinishAsk=What next?
german.FinishClose=Schliessen
english.FinishClose=Close
german.FinishDaw=DAW öffnen (Reaper)
english.FinishDaw=Open DAW (Reaper)
german.FinishApp=Standalone öffnen (Shuttered)
english.FinishApp=Open standalone (Shuttered)

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: app

[InstallDelete]
; Altes Plugin immer komplett entfernen, bevor das neue kopiert wird (keine alten Reste)
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
; Alte Namen "Housi Shutter" und "Housi-Shuttered": Plugin, Programmordner und Verknuepfungen immer entfernen
; (gleiche Plugin-Kennung -> sonst zwei gleiche Plugins in Reaper)
Type: filesandordirs; Name: "{commoncf64}\VST3\{#OldName}.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\{#OldName2}.vst3"
Type: filesandordirs; Name: "{autopf}\{#OldName}"
Type: filesandordirs; Name: "{autopf}\{#OldName2}"
Type: filesandordirs; Name: "{autoprograms}\{#OldName}"
Type: filesandordirs; Name: "{autoprograms}\{#OldName2}"
Type: files; Name: "{autoprograms}\{#OldName}.lnk"
Type: files; Name: "{autoprograms}\{#OldName2}.lnk"
Type: files; Name: "{autodesktop}\{#OldName}.lnk"
Type: files; Name: "{autodesktop}\{#OldName2}.lnk"
Type: files; Name: "{commondesktop}\{#OldName}.lnk"
Type: files; Name: "{commondesktop}\{#OldName2}.lnk"
Type: files; Name: "{userdesktop}\{#OldName}.lnk"
Type: files; Name: "{userdesktop}\{#OldName2}.lnk"
; Doppelte / alte Plugin-Kopien an anderen ueblichen Orten
Type: filesandordirs; Name: "{commoncf64}\VST3\HousiShutter.vst3"
Type: filesandordirs; Name: "{commoncf32}\VST3\{#AppName}.vst3"
Type: filesandordirs; Name: "{commoncf32}\VST3\{#OldName}.vst3"
Type: filesandordirs; Name: "{commoncf32}\VST3\{#OldName2}.vst3"
Type: filesandordirs; Name: "{commoncf32}\VST3\HousiShutter.vst3"
Type: filesandordirs; Name: "{localappdata}\Programs\Common\VST3\{#AppName}.vst3"
Type: filesandordirs; Name: "{localappdata}\Programs\Common\VST3\{#OldName}.vst3"
Type: filesandordirs; Name: "{localappdata}\Programs\Common\VST3\{#OldName2}.vst3"
Type: filesandordirs; Name: "{localappdata}\Programs\Common\VST3\HousiShutter.vst3"
Type: filesandordirs; Name: "{commonpf64}\VST3\{#AppName}.vst3"
Type: filesandordirs; Name: "{commonpf64}\VST3\{#OldName}.vst3"
Type: filesandordirs; Name: "{commonpf64}\VST3\{#OldName2}.vst3"
Type: filesandordirs; Name: "{commonpf64}\VSTPlugins\{#AppName}.vst3"
Type: filesandordirs; Name: "{commonpf64}\VSTPlugins\{#OldName}.vst3"
Type: filesandordirs; Name: "{commonpf64}\VSTPlugins\{#OldName2}.vst3"
Type: filesandordirs; Name: "{commonpf64}\Steinberg\VSTPlugins\{#AppName}.vst3"
Type: filesandordirs; Name: "{commonpf64}\Steinberg\VSTPlugins\{#OldName}.vst3"
Type: filesandordirs; Name: "{commonpf64}\Steinberg\VSTPlugins\{#OldName2}.vst3"
Type: filesandordirs; Name: "{userappdata}\REAPER\UserPlugins\{#AppName}.vst3"
Type: filesandordirs; Name: "{userappdata}\REAPER\UserPlugins\{#OldName}.vst3"
Type: filesandordirs; Name: "{userappdata}\REAPER\UserPlugins\{#OldName2}.vst3"
Type: filesandordirs; Name: "{userappdata}\REAPER\UserPlugins\HousiShutter.vst3"
; Reaper-Plugin-Liste nur zurücksetzen, wenn eine alte Version unter altem Namen gefunden wurde (Reaper erstellt sie neu)
Type: files; Name: "{userappdata}\REAPER\reaper-vstplugins64.ini"; Check: OldVersionFound
Type: files; Name: "{userappdata}\REAPER\reaper-vstplugins.ini"; Check: OldVersionFound

[Files]
Source: "{#Build}\Standalone\{#AppName}.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Build}\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

Source: "..\Resources\Fonts\Inter-OFL-Lizenz.txt"; DestDir: "{app}"; Flags: ignoreversion

[UninstallDelete]
; Beim Deinstallieren Plugin-Ordner immer komplett entfernen (auch Reste) und
; Reapers Plugin-Liste zuruecksetzen (Reaper liest beim naechsten Start neu ein)
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\{#OldName}.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\{#OldName2}.vst3"
Type: filesandordirs; Name: "{app}"
Type: files; Name: "{userappdata}\REAPER\reaper-vstplugins64.ini"

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: app
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Tasks: desktopicon

[Code]
var
  HadOldVersion: Boolean;
  FinishAskLabel: TNewStaticText;
  CloseRadio, DawRadio, AppRadio: TNewRadioButton;

// ---------------------------------------------------------------------------
// Alte JSFX-Version ("Housi Shutter.jsfx") im Reaper-Effects-Ordner suchen
// (auch in Unterordnern) und loeschen.
function IsOldHousiFile(const Name: String): Boolean;
var
  L: String;
begin
  L := Lowercase(Name);
  Result := (Pos('housi shutter', L) = 1) or (Pos('housishutter', L) = 1) or (Pos('housi_shutter', L) = 1);
end;

procedure DeleteOldJsfx(const Dir: String);
var
  FindRec: TFindRec;
  Path: String;
begin
  if not DirExists(Dir) then
    Exit;

  if FindFirst(AddBackslash(Dir) + '*', FindRec) then
  try
    repeat
      if (FindRec.Name <> '.') and (FindRec.Name <> '..') then
      begin
        Path := AddBackslash(Dir) + FindRec.Name;
        if (FindRec.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0 then
        begin
          if IsOldHousiFile(FindRec.Name) then
            DelTree(Path, True, True, True)
          else
            DeleteOldJsfx(Path);
        end
        else if IsOldHousiFile(FindRec.Name) then
        begin
          Log('Alte JSFX entfernt: ' + Path);
          DeleteFile(Path);
        end;
      end;
    until not FindNext(FindRec);
  finally
    FindClose(FindRec);
  end;
end;

// Liegt noch etwas unter dem alten Namen? (vor dem Entfernen geprüft, steuert das Zurücksetzen der Reaper-Plugin-Liste)
function DetectOldVersion(): Boolean;
begin
  Result := DirExists(ExpandConstant('{commoncf64}\VST3\{#OldName}.vst3')) or FileExists(ExpandConstant('{commoncf64}\VST3\{#OldName}.vst3'))
         or DirExists(ExpandConstant('{commoncf64}\VST3\{#OldName2}.vst3')) or FileExists(ExpandConstant('{commoncf64}\VST3\{#OldName2}.vst3'))
         or DirExists(ExpandConstant('{commoncf64}\VST3\HousiShutter.vst3'))
         or DirExists(ExpandConstant('{autopf}\{#OldName}')) or DirExists(ExpandConstant('{autopf}\{#OldName2}'));
end;

function OldVersionFound(): Boolean;
begin
  Result := HadOldVersion;
end;

procedure RemoveOldVersions();
begin
  DeleteOldJsfx(ExpandConstant('{userappdata}\REAPER\Effects'));
  DeleteOldJsfx(ExpandConstant('{userappdata}\REAPER\Data\Effects'));
end;

// Reaper muss geschlossen sein, sonst sind Dateien gesperrt
function InitializeSetup(): Boolean;
begin
  Result := True;
  while FindWindowByClassName('REAPERwnd') <> 0 do
  begin
    if MsgBox(ExpandConstant('{cm:ReaperRunning}'), mbError, MB_RETRYCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  // Alte Versionen (vor 1.3.0, JSFX) immer still entfernen, ohne Nachfrage
  if CurStep = ssInstall then
  begin
    HadOldVersion := DetectOldVersion();
    RemoveOldVersions();
  end;
end;

// ---------------------------------------------------------------------------
// Abschlussfenster: Schliessen, DAW öffnen oder Standalone öffnen
function FindReaper(): String;
var
  Dir: String;
begin
  Result := '';
  if (RegQueryStringValue(HKLM64, 'SOFTWARE\REAPER', '', Dir) or RegQueryStringValue(HKCU, 'SOFTWARE\REAPER', '', Dir))
     and FileExists(AddBackslash(Dir) + 'reaper.exe') then
    Result := AddBackslash(Dir) + 'reaper.exe'
  else if FileExists(ExpandConstant('{commonpf64}\REAPER (x64)\reaper.exe')) then
    Result := ExpandConstant('{commonpf64}\REAPER (x64)\reaper.exe')
  else if FileExists(ExpandConstant('{commonpf64}\REAPER\reaper.exe')) then
    Result := ExpandConstant('{commonpf64}\REAPER\reaper.exe');
end;

function AddFinishRadio(const Text: String): TNewRadioButton;
begin
  Result := TNewRadioButton.Create(WizardForm);
  Result.Parent := WizardForm.FinishedPage;
  Result.Caption := Text;
  Result.Visible := False;
end;

procedure InitializeWizard();
begin
  FinishAskLabel := TNewStaticText.Create(WizardForm);
  FinishAskLabel.Parent := WizardForm.FinishedPage;
  FinishAskLabel.Caption := ExpandConstant('{cm:FinishAsk}');
  FinishAskLabel.Visible := False;
  CloseRadio := AddFinishRadio(ExpandConstant('{cm:FinishClose}'));
  DawRadio   := AddFinishRadio(ExpandConstant('{cm:FinishDaw}'));
  AppRadio   := AddFinishRadio(ExpandConstant('{cm:FinishApp}'));
  CloseRadio.Checked := True;
end;

procedure PlaceFinishRadio(Radio: TNewRadioButton; var Y: Integer);
begin
  Radio.SetBounds(WizardForm.FinishedLabel.Left, Y, WizardForm.FinishedLabel.Width, ScaleY(20));
  Radio.Visible := True;
  Y := Y + ScaleY(24);
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Y: Integer;
begin
  // Verlangt Windows einen Neustart, zeigt Inno dort die eigene Auswahl
  if (CurPageID <> wpFinished) or WizardForm.YesRadio.Visible then
    Exit;

  Y := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(12);
  FinishAskLabel.Left := WizardForm.FinishedLabel.Left;
  FinishAskLabel.Top := Y;
  FinishAskLabel.Visible := True;
  Y := Y + ScaleY(22);

  PlaceFinishRadio(CloseRadio, Y);
  if WizardIsComponentSelected('vst3') and (FindReaper() <> '') then
    PlaceFinishRadio(DawRadio, Y);
  if WizardIsComponentSelected('app') then
    PlaceFinishRadio(AppRadio, Y);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Target: String;
  ErrorCode: Integer;
begin
  Result := True;
  if CurPageID <> wpFinished then
    Exit;

  Target := '';
  if DawRadio.Visible and DawRadio.Checked then
    Target := FindReaper()
  else if AppRadio.Visible and AppRadio.Checked then
    Target := ExpandConstant('{app}\{#AppName}.exe');

  // Als normaler Benutzer starten, nicht mit den Administratorrechten des Installers
  if Target <> '' then
    if not ExecAsOriginalUser(Target, '', ExtractFileDir(Target), SW_SHOWNORMAL, ewNoWait, ErrorCode) then
      MsgBox(SysErrorMessage(ErrorCode), mbError, MB_OK);
end;

// Deinstallieren: Reaper muss ebenfalls geschlossen sein
function InitializeUninstall(): Boolean;
begin
  Result := True;
  while FindWindowByClassName('REAPERwnd') <> 0 do
  begin
    if MsgBox(ExpandConstant('{cm:ReaperRunning}'), mbError, MB_RETRYCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

// Beim Deinstallieren ebenfalls alte JSFX-Reste entfernen
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    RemoveOldVersions();
end;
