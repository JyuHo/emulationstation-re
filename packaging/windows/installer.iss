; The installer of ES for Windows, for Inno Setup 6.3 or newer. First written by DeepSeek, then checked and corrected.
; iscc /DAppVersion=4.0.0 /DProgram=<folder of gather.sh> /O<new folder> packaging\windows\installer.iss
; Without a window: setup.exe /VERYSILENT /DIR=C:\ES-RE /ROMS=D:\ROMs /BIOS=D:\bios /SAVES=D:\saves
#ifndef AppVersion
  #define AppVersion "0.0.0-dev"
#endif
#ifndef Program
  #define Program "..\..\dist"
#endif
#define Name "EmulationStation-RE"
#define Program_ "emulationstation.exe"

[Setup]
AppId={{5233F354-DFF0-430C-9AFC-E0812B188542}
AppName={#Name}
AppVersion={#AppVersion}
AppPublisher={#Name}
AppPublisherURL=https://github.com/JyuHo/emulationstation-re
; ES keeps everything in its folder, that must be writable without the rights of the administrator
DefaultDirName={sd}\ES-RE
PrivilegesRequired=lowest
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; the first one where a program can ask for UTF-8
MinVersion=10.0.18362
OutputBaseFilename={#Name}-{#AppVersion}-setup
SetupIconFile=emulationstation.ico
UninstallDisplayIcon={app}\{#Program_}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupLogging=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
en.Folders=Your games
en.FoldersText=Where are your games, or where do you want to put them?
en.FoldersMore=EmulationStation does not move nor delete your files. You can change these folders later, in the menu FOLDERS.
en.Roms=Games (ROMs):
en.Bios=BIOS:
en.Saves=Saves:
en.RomsFile=Put your games here, in the folder of their console.
en.Dependencies=Install the dependencies (DirectX and Microsoft Visual C++)
en.DependenciesDownloading=Microsoft DirectX and Visual C++ will be downloaded from Microsoft.
en.DependenciesFailed=Some dependencies could not be downloaded: %1. The installation goes on without them: EmulationStation will offer Microsoft Visual C++ again with the emulators that need it.
en.DependenciesRefused=The dependencies could not be installed (authorization refused). Some emulators may not start until they are installed.
en.DependenciesInstallFailed=Some dependencies could not be installed: %1. Some emulators may not start until they are installed.
en.RemoveSettings=Do you also want to delete your settings, the emulators and the themes?
en.RemoveGames=Do you also want to delete YOUR GAMES, BIOS, SAVES and screenshots in the EmulationStation folders, including those that you chose? They cannot be recovered.

fr.Folders=Vos jeux
fr.FoldersText=Où sont vos jeux, ou bien où voulez-vous les mettre ?
fr.FoldersMore=EmulationStation ne déplace pas et ne supprime pas vos fichiers. Vous pourrez changer ces dossiers plus tard, dans le menu EMPLACEMENTS.
fr.Roms=Jeux (ROMs) :
fr.Bios=BIOS :
fr.Saves=Sauvegardes :
fr.RomsFile=Mettez vos jeux ici, dans le dossier de leur console.
fr.Dependencies=Installer les dépendances (DirectX et Microsoft Visual C++)
fr.DependenciesDownloading=Microsoft DirectX et Visual C++ vont être téléchargés depuis Microsoft.
fr.DependenciesFailed=Certaines dépendances n'ont pas pu être téléchargées : %1. L'installation continue sans elles : EmulationStation proposera de nouveau Microsoft Visual C++ avec les émulateurs qui en ont besoin.
fr.DependenciesRefused=Les dépendances n'ont pas pu être installées (autorisation refusée). Certains émulateurs peuvent ne pas démarrer tant qu'elles ne sont pas installées.
fr.DependenciesInstallFailed=Certaines dépendances n'ont pas pu être installées : %1. Certains émulateurs peuvent ne pas démarrer tant qu'elles ne sont pas installées.
fr.RemoveSettings=Voulez-vous aussi supprimer vos réglages, les émulateurs et les thèmes ?
fr.RemoveGames=Voulez-vous aussi supprimer VOS JEUX, BIOS, SAUVEGARDES et captures d'écran dans les dossiers d'EmulationStation, y compris ceux que vous avez choisis ? Ils ne pourront pas être récupérés.

de.Folders=Ihre Spiele
de.FoldersText=Wo sind Ihre Spiele, oder wo möchten Sie sie ablegen?
de.FoldersMore=EmulationStation verschiebt und löscht Ihre Dateien nicht. Sie können diese Ordner später im Menü SPEICHERORTE ändern.
de.Roms=Spiele (ROMs):
de.Bios=BIOS:
de.Saves=Spielstände:
de.RomsFile=Legen Sie Ihre Spiele hier ab, im Ordner ihrer Konsole.
de.Dependencies=Abhängigkeiten installieren (DirectX und Microsoft Visual C++)
de.DependenciesDownloading=Microsoft DirectX und Visual C++ werden von Microsoft heruntergeladen.
de.DependenciesFailed=Einige Abhängigkeiten konnten nicht heruntergeladen werden: %1. Die Installation wird ohne sie fortgesetzt: EmulationStation bietet Microsoft Visual C++ bei den Emulatoren, die es benötigen, erneut an.
de.DependenciesRefused=Die Abhängigkeiten konnten nicht installiert werden (Berechtigung verweigert). Einige Emulatoren starten möglicherweise erst, wenn sie installiert sind.
de.DependenciesInstallFailed=Einige Abhängigkeiten konnten nicht installiert werden: %1. Einige Emulatoren starten möglicherweise erst, wenn sie installiert sind.
de.RemoveSettings=Möchten Sie auch Ihre Einstellungen, die Emulatoren und die Themes löschen?
de.RemoveGames=Möchten Sie auch IHRE SPIELE, BIOS, SPIELSTÄNDE und Bildschirmfotos in den EmulationStation-Ordnern löschen, einschließlich der von Ihnen gewählten? Sie können nicht wiederhergestellt werden.

es.Folders=Sus juegos
es.FoldersText=¿Dónde están sus juegos, o dónde quiere ponerlos?
es.FoldersMore=EmulationStation no mueve ni elimina sus archivos. Podrá cambiar estas carpetas más tarde, en el menú UBICACIONES.
es.Roms=Juegos (ROMs):
es.Bios=BIOS:
es.Saves=Partidas guardadas:
es.RomsFile=Ponga sus juegos aquí, en la carpeta de su consola.
es.Dependencies=Instalar las dependencias (DirectX y Microsoft Visual C++)
es.DependenciesDownloading=Microsoft DirectX y Visual C++ se descargarán de Microsoft.
es.DependenciesFailed=No se pudieron descargar algunas dependencias: %1. La instalación continúa sin ellas: EmulationStation ofrecerá de nuevo Microsoft Visual C++ con los emuladores que lo necesitan.
es.DependenciesRefused=No se pudieron instalar las dependencias (permiso denegado). Algunos emuladores podrían no iniciarse hasta que se instalen.
es.DependenciesInstallFailed=No se pudieron instalar algunas dependencias: %1. Algunos emuladores podrían no iniciarse hasta que se instalen.
es.RemoveSettings=¿Quiere eliminar también sus ajustes, los emuladores y los temas?
es.RemoveGames=¿Quiere eliminar también SUS JUEGOS, BIOS, PARTIDAS GUARDADAS y capturas de pantalla en las carpetas de EmulationStation, incluidas las que eligió? No se podrán recuperar.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"
Name: "dependencies"; Description: "{cm:Dependencies}"; Check: NeedsDependencies

[InstallDelete]
; the files of the last version, that the new one may not have; the old flat folders are replaced by runtime\
Type: filesandordirs; Name: "{app}\runtime"
Type: filesandordirs; Name: "{app}\libs"
Type: filesandordirs; Name: "{app}\data"

[Files]
Source: "install-dependencies.ps1"; Flags: dontcopy noencryption
Source: "{#Program}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Program_}"; WorkingDir: "{app}"
Name: "{autodesktop}\{#Name}"; Filename: "{app}\{#Program_}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#Program_}"; Description: "{cm:LaunchProgram,{#Name}}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Code]
const
  DependencyCount = 9;
  DependencyScript = 'install-dependencies.ps1';

var
  FoldersPage: TInputDirWizardPage;
  DownloadPage: TDownloadWizardPage;
  LastFolder: String;
  DependenciesDownloaded: Boolean;
  RestartAfterDependencies: Boolean;

{ The dependencies that many emulators need. Visual C++ 2015-2022 uses the same vcruntime140.dll and
  msvcp140.dll as lacks_visual_cpp in rust/es-utils/src/emulator_folder.rs; here both x86 and x64 are covered,
  with the older Visual C++ runtimes and DirectX (June 2010), whose D3DX and XAudio2_7 libraries Windows 10/11 lack. }
function DependencyId(Index: Integer): String;
begin
  case Index of
    0: Result := 'directx';
    1: Result := 'vc2010-x64';
    2: Result := 'vc2010-x86';
    3: Result := 'vc2012-x64';
    4: Result := 'vc2012-x86';
    5: Result := 'vc2013-x64';
    6: Result := 'vc2013-x86';
    7: Result := 'vc2022-x64';
    8: Result := 'vc2022-x86';
  else
    Result := '';
  end;
end;

function DependencyLabel(Index: Integer): String;
begin
  case Index of
    0: Result := 'DirectX';
    1: Result := 'Microsoft Visual C++ 2010 x64';
    2: Result := 'Microsoft Visual C++ 2010 x86';
    3: Result := 'Microsoft Visual C++ 2012 x64';
    4: Result := 'Microsoft Visual C++ 2012 x86';
    5: Result := 'Microsoft Visual C++ 2013 x64';
    6: Result := 'Microsoft Visual C++ 2013 x86';
    7: Result := 'Microsoft Visual C++ 2015-2022 x64';
    8: Result := 'Microsoft Visual C++ 2015-2022 x86';
  else
    Result := '';
  end;
end;

function DependencyUrl(Index: Integer): String;
begin
  case Index of
    0: Result := 'https://download.microsoft.com/download/8/4/A/84A35BF1-DAFE-4AE8-82AF-AD2AE20B6B14/directx_Jun2010_redist.exe';
    1: Result := 'https://download.microsoft.com/download/1/6/5/165255E7-1014-4D0A-B094-B6A430A6BFFC/vcredist_x64.exe';
    2: Result := 'https://download.microsoft.com/download/1/6/5/165255E7-1014-4D0A-B094-B6A430A6BFFC/vcredist_x86.exe';
    3: Result := 'https://download.microsoft.com/download/1/6/B/16B06F60-3B20-4FF2-B699-5E9B7962F9AE/VSU_4/vcredist_x64.exe';
    4: Result := 'https://download.microsoft.com/download/1/6/B/16B06F60-3B20-4FF2-B699-5E9B7962F9AE/VSU_4/vcredist_x86.exe';
    5: Result := 'https://download.microsoft.com/download/2/E/6/2E61CFA4-993B-4DD4-91DA-3737CD5CD6E3/vcredist_x64.exe';
    6: Result := 'https://download.microsoft.com/download/2/E/6/2E61CFA4-993B-4DD4-91DA-3737CD5CD6E3/vcredist_x86.exe';
    7: Result := 'https://aka.ms/vs/17/release/vc_redist.x64.exe';
    8: Result := 'https://aka.ms/vs/17/release/vc_redist.x86.exe';
  else
    Result := '';
  end;
end;

function DependencyFile(Index: Integer): String;
begin
  case Index of
    0: Result := 'directx_Jun2010_redist.exe';
    1: Result := 'vcredist_2010_x64.exe';
    2: Result := 'vcredist_2010_x86.exe';
    3: Result := 'vcredist_2012_x64.exe';
    4: Result := 'vcredist_2012_x86.exe';
    5: Result := 'vcredist_2013_x64.exe';
    6: Result := 'vcredist_2013_x86.exe';
    7: Result := 'vc_redist.x64.exe';
    8: Result := 'vc_redist.x86.exe';
  else
    Result := '';
  end;
end;

function DependencyArguments(Index: Integer): String;
begin
  case Index of
    1, 2: Result := '/q /norestart';
    3, 4, 5, 6, 7, 8: Result := '/install /quiet /norestart';
  else
    Result := '';
  end;
end;

function DependencyPath(Index: Integer): String;
begin
  Result := AddBackslash(ExpandConstant('{tmp}')) + DependencyFile(Index);
end;

function DependencyLabelById(const Id: String): String;
var
  Index: Integer;
begin
  for Index := 0 to DependencyCount - 1 do
    if DependencyId(Index) = Id then
    begin
      Result := DependencyLabel(Index);
      exit;
    end;
  Result := Id;
end;

procedure AddFailure(var Failures: String; const Name: String);
begin
  if Failures <> '' then
    Failures := Failures + ', ';
  Failures := Failures + Name;
end;

function HasLibraries(const Folder, First, Second: String): Boolean;
begin
  Result := FileExists(AddBackslash(Folder) + First) and FileExists(AddBackslash(Folder) + Second);
end;

function DependencyInstalled(Index: Integer): Boolean;
var
  SysDir, Wow64: String;
begin
  SysDir := ExpandConstant('{sys}');
  Wow64 := ExpandConstant('{syswow64}');
  case Index of
    0: Result := FileExists(AddBackslash(SysDir) + 'd3dx9_43.dll') and FileExists(AddBackslash(SysDir) + 'XAudio2_7.dll') and
      FileExists(AddBackslash(Wow64) + 'd3dx9_43.dll') and FileExists(AddBackslash(Wow64) + 'XAudio2_7.dll');
    1: Result := HasLibraries(SysDir, 'msvcr100.dll', 'msvcp100.dll');
    2: Result := HasLibraries(Wow64, 'msvcr100.dll', 'msvcp100.dll');
    3: Result := HasLibraries(SysDir, 'msvcr110.dll', 'msvcp110.dll');
    4: Result := HasLibraries(Wow64, 'msvcr110.dll', 'msvcp110.dll');
    5: Result := HasLibraries(SysDir, 'msvcr120.dll', 'msvcp120.dll');
    6: Result := HasLibraries(Wow64, 'msvcr120.dll', 'msvcp120.dll');
    7: Result := HasLibraries(SysDir, 'vcruntime140.dll', 'msvcp140.dll');
    8: Result := HasLibraries(Wow64, 'vcruntime140.dll', 'msvcp140.dll');
  else
    Result := False;
  end;
end;

function NeedsDependencies: Boolean;
var
  Index: Integer;
begin
  Result := False;
  for Index := 0 to DependencyCount - 1 do
    if not DependencyInstalled(Index) then
      Result := True;
end;

{ The folders and the settings that ES uses for them: es-core/src/ChosenFolders.cpp }
function FolderName(Index: Integer): String;
begin
  case Index of
    0: Result := 'library\roms';
    1: Result := 'library\bios';
  else
    Result := 'library\saves';
  end;
end;

function SettingName(Index: Integer): String;
begin
  case Index of
    0: Result := 'RomsFolder';
    1: Result := 'BiosFolder';
  else
    Result := 'SavesFolder';
  end;
end;

function UsualFolder(const Folder: String; Index: Integer): String;
begin
  Result := AddBackslash(Folder) + FolderName(Index);
end;

function SettingsFile: String;
begin
  Result := AddBackslash(ExpandConstant('{app}')) + 'config\es_settings.cfg';
end;

{ The folders follow the one of ES, but for those that the user chose }
procedure UseFolderOfES;
var
  Index: Integer;
begin
  for Index := 0 to 2 do
    if (FoldersPage.Values[Index] = '') or (CompareText(FoldersPage.Values[Index], UsualFolder(LastFolder, Index)) = 0) then
      FoldersPage.Values[Index] := UsualFolder(WizardDirValue, Index);
  LastFolder := WizardDirValue;
end;

procedure InitializeWizard;
begin
  FoldersPage := CreateInputDirPage(wpSelectDir, CustomMessage('Folders'), CustomMessage('FoldersText'), CustomMessage('FoldersMore'), False, '');
  FoldersPage.Add(CustomMessage('Roms'));
  FoldersPage.Add(CustomMessage('Bios'));
  FoldersPage.Add(CustomMessage('Saves'));
  FoldersPage.Values[0] := ExpandConstant('{param:ROMS}');
  FoldersPage.Values[1] := ExpandConstant('{param:BIOS}');
  FoldersPage.Values[2] := ExpandConstant('{param:SAVES}');
  LastFolder := WizardDirValue;
  UseFolderOfES;
  DownloadPage := CreateDownloadPage(CustomMessage('Dependencies'), CustomMessage('DependenciesDownloading'), nil);
end;

{ An update keeps the settings: the folders are then changed in ES }
function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = FoldersPage.ID) and FileExists(SettingsFile);
end;

function IsFromMicrosoft(const FileName: String): Boolean;
var
  Command, Quoted: String;
  Code: Integer;
begin
  Quoted := FileName;
  StringChangeEx(Quoted, '''', '''''', True);
  Command := '$s = Get-AuthenticodeSignature -LiteralPath ''' + Quoted + '''; ' +
    'if ($s.Status -ne ''Valid'' -or $s.SignerCertificate.Subject -notmatch ''O=Microsoft Corporation'') { exit 1 }';
  Result := Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'), '-NoProfile -NonInteractive -Command "' + Command + '"',
    '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
end;

function DownloadDependency(Index: Integer): Boolean;
begin
  Result := False;
  try
    DownloadTemporaryFile(DependencyUrl(Index), DependencyFile(Index), '', nil);
    Result := True;
  except
    Log('Dependency ' + DependencyId(Index) + ': ' + GetExceptionMessage);
  end;
end;

{ In a window, with the progress page of the wizard }
procedure DownloadDependencies;
var
  Index: Integer;
  Failures: String;
  Any: Boolean;
begin
  if DependenciesDownloaded then
    exit;
  DependenciesDownloaded := True;
  DownloadPage.Clear;
  Any := False;
  for Index := 0 to DependencyCount - 1 do
    if (not DependencyInstalled(Index)) and (not FileExists(DependencyPath(Index))) then
    begin
      DownloadPage.Add(DependencyUrl(Index), DependencyFile(Index), '');
      Any := True;
    end;
  if Any then
  begin
    DownloadPage.Show;
    try
      try
        DownloadPage.Download;
      except
        Log('Dependencies: ' + GetExceptionMessage);
      end;
    finally
      DownloadPage.Hide;
    end;
  end;
  Failures := '';
  for Index := 0 to DependencyCount - 1 do
    if not DependencyInstalled(Index) then
    begin
      if FileExists(DependencyPath(Index)) and not IsFromMicrosoft(DependencyPath(Index)) then
      begin
        Log('Dependency ' + DependencyId(Index) + ': the file is not signed by Microsoft');
        DeleteFile(DependencyPath(Index));
      end;
      if not FileExists(DependencyPath(Index)) then
      begin
        Log('Dependency ' + DependencyId(Index) + ': download failed');
        AddFailure(Failures, DependencyLabel(Index));
      end;
    end;
  if Failures <> '' then
    SuppressibleMsgBox(FmtMessage(CustomMessage('DependenciesFailed'), [Failures]), mbInformation, MB_OK, IDOK);
end;

{ Without a window: the wizard pages are not shown }
procedure DownloadDependenciesSilently;
var
  Index: Integer;
  Failures: String;
begin
  Failures := '';
  for Index := 0 to DependencyCount - 1 do
    if not DependencyInstalled(Index) then
    begin
      if not FileExists(DependencyPath(Index)) then
        DownloadDependency(Index);
      if FileExists(DependencyPath(Index)) and not IsFromMicrosoft(DependencyPath(Index)) then
      begin
        Log('Dependency ' + DependencyId(Index) + ': the file is not signed by Microsoft');
        DeleteFile(DependencyPath(Index));
      end;
      if not FileExists(DependencyPath(Index)) then
      begin
        Log('Dependency ' + DependencyId(Index) + ': download failed');
        AddFailure(Failures, DependencyLabel(Index));
      end;
    end;
  if Failures <> '' then
    SuppressibleMsgBox(FmtMessage(CustomMessage('DependenciesFailed'), [Failures]), mbInformation, MB_OK, IDOK);
end;

function ResultCodeFor(const Lines: TArrayOfString; const Id: String; var Found: Boolean): Integer;
var
  Index, Place: Integer;
  Line: String;
begin
  Result := -1;
  Found := False;
  for Index := 0 to GetArrayLength(Lines) - 1 do
  begin
    Line := Lines[Index];
    Place := Pos('|', Line);
    if (Place > 0) and (Copy(Line, 1, Place - 1) = Id) then
    begin
      Found := True;
      Result := StrToIntDef(Copy(Line, Place + 1, MaxInt), -1);
      exit;
    end;
  end;
end;

procedure CleanupDependencies;
var
  Index: Integer;
begin
  for Index := 0 to DependencyCount - 1 do
    DeleteFile(DependencyPath(Index));
  DelTree(AddBackslash(ExpandConstant('{tmp}')) + 'directx', True, True, True);
end;

{ All the missing packages are installed by one elevated PowerShell helper, so Windows shows a single prompt. }
procedure InstallDependencies;
var
  Index, Count, HelperCode, Code, Place: Integer;
  Lines, ResultLines: TArrayOfString;
  Manifest, ResultFile, ScriptPath, Params, Failures, Arguments, Extract, Id: String;
  Found, ScriptReady: Boolean;
begin
  if (not WizardIsTaskSelected('dependencies')) or (not NeedsDependencies) then
    exit;
  Count := 0;
  SetArrayLength(Lines, 0);
  for Index := 0 to DependencyCount - 1 do
    if (not DependencyInstalled(Index)) and FileExists(DependencyPath(Index)) then
    begin
      SetArrayLength(Lines, Count + 1);
      Arguments := DependencyArguments(Index);
      Extract := '';
      if Index = 0 then
        Extract := AddBackslash(ExpandConstant('{tmp}')) + 'directx';
      Lines[Count] := DependencyId(Index) + #9 + DependencyPath(Index) + #9 + Arguments + #9 + Extract;
      Inc(Count);
    end;
  if Count = 0 then
    exit;

  ScriptPath := AddBackslash(ExpandConstant('{tmp}')) + DependencyScript;
  ScriptReady := True;
  try
    ExtractTemporaryFile(DependencyScript);
  except
    Log('Dependencies: ' + GetExceptionMessage);
    ScriptReady := False;
  end;
  if not ScriptReady then
  begin
    Failures := '';
    for Index := 0 to Count - 1 do
    begin
      Place := Pos(#9, Lines[Index]);
      AddFailure(Failures, DependencyLabelById(Copy(Lines[Index], 1, Place - 1)) + ' (-1)');
    end;
    SuppressibleMsgBox(FmtMessage(CustomMessage('DependenciesInstallFailed'), [Failures]), mbError, MB_OK, IDOK);
    exit;
  end;

  Manifest := AddBackslash(ExpandConstant('{tmp}')) + 'dependencies.txt';
  ResultFile := AddBackslash(ExpandConstant('{tmp}')) + 'dependencies-result.txt';
  DeleteFile(ResultFile);
  if not SaveStringsToUTF8File(Manifest, Lines, False) then
  begin
    Log('Dependencies: cannot write the manifest');
    Failures := '';
    for Index := 0 to Count - 1 do
    begin
      Place := Pos(#9, Lines[Index]);
      AddFailure(Failures, DependencyLabelById(Copy(Lines[Index], 1, Place - 1)) + ' (-1)');
    end;
    SuppressibleMsgBox(FmtMessage(CustomMessage('DependenciesInstallFailed'), [Failures]), mbError, MB_OK, IDOK);
    exit;
  end;

  Params := '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "' + ScriptPath + '" -Manifest "' + Manifest + '" -Result "' + ResultFile + '"';
  Log('Dependencies: installing ' + IntToStr(Count) + ' package(s)');
  for Index := 0 to Count - 1 do
  begin
    Place := Pos(#9, Lines[Index]);
    Log('Dependencies: install ' + Copy(Lines[Index], 1, Place - 1));
  end;
  if not ShellExec('runas', ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'), Params, '', SW_HIDE, ewWaitUntilTerminated, HelperCode) then
  begin
    Log('Dependencies: elevation refused');
    SuppressibleMsgBox(CustomMessage('DependenciesRefused'), mbError, MB_OK, IDOK);
    exit;
  end;
  Log('Dependencies: helper exit=' + IntToStr(HelperCode));

  if not LoadStringsFromFile(ResultFile, ResultLines) then
    SetArrayLength(ResultLines, 0);
  Failures := '';
  for Index := 0 to Count - 1 do
  begin
    Place := Pos(#9, Lines[Index]);
    Id := Copy(Lines[Index], 1, Place - 1);
    Code := ResultCodeFor(ResultLines, Id, Found);
    if not Found then
      Code := -1;
    Log('Dependency ' + Id + ': result=' + IntToStr(Code));
    if Code = 3010 then
      RestartAfterDependencies := True
    else if (Code <> 0) and (Code <> 1638) then
      AddFailure(Failures, DependencyLabelById(Id) + ' (' + IntToStr(Code) + ')');
  end;
  if Failures <> '' then
    SuppressibleMsgBox(FmtMessage(CustomMessage('DependenciesInstallFailed'), [Failures]), mbError, MB_OK, IDOK);
  CleanupDependencies;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Index: Integer;
  State: String;
begin
  Result := '';
  NeedsRestart := False;
  RestartAfterDependencies := False;
  if WizardIsTaskSelected('dependencies') then
    Log('Dependencies: task=selected')
  else
    Log('Dependencies: task=not selected');
  for Index := 0 to DependencyCount - 1 do
  begin
    if DependencyInstalled(Index) then
      State := 'installed'
    else
      State := 'missing';
    Log('Dependency ' + DependencyId(Index) + ': ' + State);
  end;
  if WizardIsTaskSelected('dependencies') and WizardSilent() then
    DownloadDependenciesSilently;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  if CurPageID = wpSelectDir then
    UseFolderOfES
  else if (CurPageID = wpReady) and not WizardSilent() and WizardIsTaskSelected('dependencies') and NeedsDependencies then
    DownloadDependencies;
  Result := True;
end;

function NeedRestart(): Boolean;
begin
  Result := RestartAfterDependencies;
end;

function XmlText(const Text: String): String;
begin
  Result := Text;
  StringChangeEx(Result, '&', '&amp;', True);
  StringChangeEx(Result, '''', '&apos;', True);
  StringChangeEx(Result, '\', '/', True);
end;

{ Writes the folders that are not the usual ones. ES adds its other settings. }
procedure WriteFolders;
var
  Index: Integer;
  Folder, Settings: String;
  Lines: TArrayOfString;
begin
  Settings := '';
  for Index := 0 to 2 do
  begin
    Folder := RemoveBackslashUnlessRoot(FoldersPage.Values[Index]);
    if CompareText(Folder, UsualFolder(WizardDirValue, Index)) = 0 then
      continue;
    if not ForceDirectories(Folder) then
      Log('Cannot create ' + Folder);
    { For ES, an empty folder is the one of a disk that is absent }
    if Index = 0 then
      SaveStringToFile(AddBackslash(Folder) + '{#Name}.txt', Utf8Encode(CustomMessage('RomsFile')) + #13#10, False);
    Settings := Settings + '<string name="' + SettingName(Index) + '" value="' + XmlText(Folder) + '" />';
  end;
  if Settings = '' then
    exit;

  SetArrayLength(Lines, 2);
  Lines[0] := '<?xml version="1.0"?>';
  Lines[1] := '<config>' + Settings + '</config>';
  if not (ForceDirectories(ExtractFileDir(SettingsFile)) and SaveStringsToUTF8File(SettingsFile, Lines, False)) then
    SuppressibleMsgBox(FmtMessage(SetupMessage(msgErrorCreatingDir), [SettingsFile]), mbError, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then
    exit;
  if not FileExists(SettingsFile) then
    WriteFolders;
  InstallDependencies;
end;

function XmlUnescape(const Text: String): String;
begin
  Result := Text;
  StringChangeEx(Result, '&quot;', '"', True);
  StringChangeEx(Result, '&apos;', '''', True);
  StringChangeEx(Result, '&lt;', '<', True);
  StringChangeEx(Result, '&gt;', '>', True);
  StringChangeEx(Result, '&amp;', '&', True);
end;

{ The settings of ES: <string name="RomsFolder" value="D:/Roms" />, see rust/es-utils/src/settings.rs }
function SettingsText: String;
var
  Lines: TArrayOfString;
  Index: Integer;
begin
  Result := '';
  if not LoadStringsFromFile(SettingsFile, Lines) then
    exit;
  for Index := 0 to GetArrayLength(Lines) - 1 do
    Result := Result + Lines[Index] + #10;
end;

function SettingFolder(const Content, Name: String): String;
var
  Key, Value: String;
  Place: Integer;
begin
  Result := '';
  Key := 'name="' + Name + '"';
  Place := Pos(Key, Content);
  if Place = 0 then
    exit;
  Value := Copy(Content, Place + Length(Key), MaxInt);
  Place := Pos('value="', Value);
  if Place = 0 then
    exit;
  Value := Copy(Value, Place + 7, MaxInt);
  Place := Pos('"', Value);
  if Place = 0 then
    exit;
  Result := XmlUnescape(Copy(Value, 1, Place - 1));
  StringChangeEx(Result, '/', '\', True);
  { The menu EMPLACEMENTS writes the folders under the home of ES, as ~/Games }
  if Copy(Result, 1, 1) = '~' then
    Result := ExpandConstant('{app}') + Copy(Result, 2, MaxInt);
  Result := RemoveBackslashUnlessRoot(Result);
end;

function IsSameOrInside(const Folder, Parent: String): Boolean;
var
  Inner, Outer: String;
begin
  Inner := LowerCase(RemoveBackslashUnlessRoot(Folder));
  Outer := LowerCase(RemoveBackslashUnlessRoot(Parent));
  Result := (Inner = Outer) or (Copy(Inner, 1, Length(Outer) + 1) = Outer + '\');
end;

{ Never deletes a drive, Windows, the folders of the user or the folder of ES, even if it was chosen for the games.
  Inno Setup has no userprofile constant: GetEnv reads USERPROFILE. }
function SafeDataFolder(const Folder: String): Boolean;
var
  Trimmed, Profile: String;
begin
  Result := False;
  Trimmed := RemoveBackslashUnlessRoot(Folder);
  { Only an absolute path on a local drive: never a drive root, UNC share or device }
  if Length(Trimmed) < 4 then
    exit;
  if (Trimmed[2] <> ':') or (Trimmed[3] <> '\') then
    exit;
  { A parent segment could point to a protected folder: never follow one }
  if Pos('\..\', '\' + Trimmed + '\') > 0 then
    exit;
  if IsSameOrInside(ExpandConstant('{win}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{sys}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{pf}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{pf32}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{commonpf}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{commonpf32}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{commonappdata}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{userappdata}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{localappdata}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{userdocs}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{userdesktop}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{commondesktop}'), Folder) then
    exit;
  if IsSameOrInside(ExpandConstant('{app}'), Folder) then
    exit;
  { runtime\ is the program's folder, never the data of the user }
  if IsSameOrInside(Folder, ExpandConstant('{app}\runtime')) then
    exit;
  Profile := GetEnv('USERPROFILE');
  if (Profile <> '') and IsSameOrInside(Profile, Folder) then
    exit;
  Result := True;
end;

{ The folders that the player chose in ES, or at the installation: the settings keep the last choice }
function ChosenGameFolders(const Content: String): String;
var
  Folder: String;
begin
  Result := '';
  Folder := SettingFolder(Content, 'RomsFolder');
  if SafeDataFolder(Folder) then
    Result := Result + Folder + '|';
  Folder := SettingFolder(Content, 'BiosFolder');
  if SafeDataFolder(Folder) then
    Result := Result + Folder + '|';
  Folder := SettingFolder(Content, 'SavesFolder');
  if SafeDataFolder(Folder) then
    Result := Result + Folder + '|';
  Folder := SettingFolder(Content, 'ScreenshotsFolder');
  if SafeDataFolder(Folder) then
    Result := Result + Folder + '|';
end;

function AppFolders(const Names: String): String;
var
  Rest, Name: String;
  Place: Integer;
begin
  Result := '';
  Rest := Names + '|';
  Place := Pos('|', Rest);
  while Place > 0 do
  begin
    Name := Copy(Rest, 1, Place - 1);
    Result := Result + ExpandConstant('{app}\') + Name + '|';
    Delete(Rest, 1, Place);
    Place := Pos('|', Rest);
  end;
end;

{ The paths of the folders are separated by "|". Nothing is deleted if the user is not asked. }
procedure AskToDelete(const Message, Folders: String);
var
  Rest, Folder: String;
  Place: Integer;
begin
  if SuppressibleMsgBox(CustomMessage(Message), mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) <> IDYES then
    exit;
  Rest := Folders;
  Place := Pos('|', Rest);
  while Place > 0 do
  begin
    Folder := Copy(Rest, 1, Place - 1);
    Delete(Rest, 1, Place);
    Place := Pos('|', Rest);
    { what is behind a link is not deleted }
    if Folder <> '' then
      DelTree(Folder, True, True, True);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Games: String;
begin
  if CurUninstallStep <> usPostUninstall then
    exit;
  Games := AppFolders('library') + ChosenGameFolders(SettingsText);
  AskToDelete('RemoveSettings', AppFolders('config|emulators|media'));
  AskToDelete('RemoveGames', Games);
  RemoveDir(ExpandConstant('{app}'));
end;
