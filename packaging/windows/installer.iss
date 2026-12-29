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
en.VisualCpp=Install Microsoft Visual C++, that many emulators need (Windows will ask for your permission)
en.VisualCppFailed=Microsoft Visual C++ could not be downloaded. The installation goes on without it: EmulationStation will offer it again with the emulators that need it.
en.VisualCppRefused=Microsoft Visual C++ could not be installed (authorization refused). Some emulators may not start until it is installed.
en.VisualCppInstallFailed=Microsoft Visual C++ could not be installed (code %1). Some emulators may not start until it is installed.
en.RemoveSettings=Do you also want to delete your settings, the emulators and the themes?
en.RemoveGames=Do you also want to delete YOUR GAMES, BIOS, SAVES and screenshots in the EmulationStation folders, including those that you chose? They cannot be recovered.

fr.Folders=Vos jeux
fr.FoldersText=Où sont vos jeux, ou bien où voulez-vous les mettre ?
fr.FoldersMore=EmulationStation ne déplace pas et ne supprime pas vos fichiers. Vous pourrez changer ces dossiers plus tard, dans le menu EMPLACEMENTS.
fr.Roms=Jeux (ROMs) :
fr.Bios=BIOS :
fr.Saves=Sauvegardes :
fr.RomsFile=Mettez vos jeux ici, dans le dossier de leur console.
fr.VisualCpp=Installer Microsoft Visual C++, nécessaire à beaucoup d'émulateurs (Windows demandera votre accord)
fr.VisualCppFailed=Microsoft Visual C++ n'a pas pu être téléchargé. L'installation continue sans lui : EmulationStation le proposera de nouveau avec les émulateurs qui en ont besoin.
fr.VisualCppRefused=Microsoft Visual C++ n'a pas pu être installé (autorisation refusée). Certains émulateurs peuvent ne pas démarrer tant qu'il n'est pas installé.
fr.VisualCppInstallFailed=Microsoft Visual C++ n'a pas pu être installé (code %1). Certains émulateurs peuvent ne pas démarrer tant qu'il n'est pas installé.
fr.RemoveSettings=Voulez-vous aussi supprimer vos réglages, les émulateurs et les thèmes ?
fr.RemoveGames=Voulez-vous aussi supprimer VOS JEUX, BIOS, SAUVEGARDES et captures d'écran dans les dossiers d'EmulationStation, y compris ceux que vous avez choisis ? Ils ne pourront pas être récupérés.

de.Folders=Ihre Spiele
de.FoldersText=Wo sind Ihre Spiele, oder wo möchten Sie sie ablegen?
de.FoldersMore=EmulationStation verschiebt und löscht Ihre Dateien nicht. Sie können diese Ordner später im Menü SPEICHERORTE ändern.
de.Roms=Spiele (ROMs):
de.Bios=BIOS:
de.Saves=Spielstände:
de.RomsFile=Legen Sie Ihre Spiele hier ab, im Ordner ihrer Konsole.
de.VisualCpp=Microsoft Visual C++ installieren, das viele Emulatoren benötigen (Windows bittet um Ihre Zustimmung)
de.VisualCppFailed=Microsoft Visual C++ konnte nicht heruntergeladen werden. Die Installation wird ohne es fortgesetzt: EmulationStation bietet es bei den Emulatoren, die es benötigen, erneut an.
de.VisualCppRefused=Microsoft Visual C++ konnte nicht installiert werden (Berechtigung verweigert). Einige Emulatoren starten möglicherweise erst, wenn es installiert ist.
de.VisualCppInstallFailed=Microsoft Visual C++ konnte nicht installiert werden (Code %1). Einige Emulatoren starten möglicherweise erst, wenn es installiert ist.
de.RemoveSettings=Möchten Sie auch Ihre Einstellungen, die Emulatoren und die Themes löschen?
de.RemoveGames=Möchten Sie auch IHRE SPIELE, BIOS, SPIELSTÄNDE und Bildschirmfotos in den EmulationStation-Ordnern löschen, einschließlich der von Ihnen gewählten? Sie können nicht wiederhergestellt werden.

es.Folders=Sus juegos
es.FoldersText=¿Dónde están sus juegos, o dónde quiere ponerlos?
es.FoldersMore=EmulationStation no mueve ni elimina sus archivos. Podrá cambiar estas carpetas más tarde, en el menú UBICACIONES.
es.Roms=Juegos (ROMs):
es.Bios=BIOS:
es.Saves=Partidas guardadas:
es.RomsFile=Ponga sus juegos aquí, en la carpeta de su consola.
es.VisualCpp=Instalar Microsoft Visual C++, que muchos emuladores necesitan (Windows le pedirá permiso)
es.VisualCppFailed=No se pudo descargar Microsoft Visual C++. La instalación continúa sin él: EmulationStation lo ofrecerá de nuevo con los emuladores que lo necesitan.
es.VisualCppRefused=No se pudo instalar Microsoft Visual C++ (permiso denegado). Algunos emuladores podrían no iniciarse hasta que se instale.
es.VisualCppInstallFailed=No se pudo instalar Microsoft Visual C++ (código %1). Algunos emuladores podrían no iniciarse hasta que se instale.
es.RemoveSettings=¿Quiere eliminar también sus ajustes, los emuladores y los temas?
es.RemoveGames=¿Quiere eliminar también SUS JUEGOS, BIOS, PARTIDAS GUARDADAS y capturas de pantalla en las carpetas de EmulationStation, incluidas las que eligió? No se podrán recuperar.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"
Name: "visualcpp"; Description: "{cm:VisualCpp}"; Check: LacksVisualCpp

[InstallDelete]
; the files of the last version, that the new one may not have; the old flat folders are replaced by runtime\
Type: filesandordirs; Name: "{app}\runtime"
Type: filesandordirs; Name: "{app}\libs"
Type: filesandordirs; Name: "{app}\data"

[Files]
Source: "{#Program}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Program_}"; WorkingDir: "{app}"
Name: "{autodesktop}\{#Name}"; Filename: "{app}\{#Program_}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#Program_}"; Description: "{cm:LaunchProgram,{#Name}}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Code]
const
  VisualCppUrl = 'https://aka.ms/vs/17/release/vc_redist.x64.exe';
  VisualCppFile = 'vc_redist.x64.exe';

var
  FoldersPage: TInputDirWizardPage;
  DownloadPage: TDownloadWizardPage;
  LastFolder: String;
  IsVisualCppReady: Boolean;
  InstallVisualCppWanted: Boolean;
  RestartAfterVisualCpp: Boolean;

{ As lacks_visual_cpp in rust/es-utils/src/emulator_folder.rs }
function LacksVisualCpp: Boolean;
begin
  Result := not (FileExists(ExpandConstant('{sys}\vcruntime140.dll')) and FileExists(ExpandConstant('{sys}\msvcp140.dll')));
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
  DownloadPage := CreateDownloadPage('Microsoft Visual C++', VisualCppUrl, nil);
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

{ In a window, with the progress page of the wizard }
procedure DownloadVisualCpp;
begin
  DownloadPage.Clear;
  DownloadPage.Add(VisualCppUrl, VisualCppFile, '');
  DownloadPage.Show;
  try
    try
      DownloadPage.Download;
      IsVisualCppReady := IsFromMicrosoft(ExpandConstant('{tmp}\') + VisualCppFile);
    except
      Log('Visual C++: ' + GetExceptionMessage);
    end;
  finally
    DownloadPage.Hide;
  end;
  if not IsVisualCppReady then
    SuppressibleMsgBox(CustomMessage('VisualCppFailed'), mbInformation, MB_OK, IDOK);
end;

{ Without a window: the wizard pages are not shown }
procedure DownloadVisualCppSilently;
begin
  try
    DownloadTemporaryFile(VisualCppUrl, VisualCppFile, '', nil);
    IsVisualCppReady := IsFromMicrosoft(ExpandConstant('{tmp}\') + VisualCppFile);
  except
    Log('Visual C++: ' + GetExceptionMessage);
  end;
  if not IsVisualCppReady then
    SuppressibleMsgBox(CustomMessage('VisualCppFailed'), mbInformation, MB_OK, IDOK);
end;

{ The installer of Visual C++ asks for the rights of the administrator, and answers with its codes }
procedure InstallVisualCpp;
var
  Installer: String;
  ResultCode: Integer;
begin
  Installer := ExpandConstant('{tmp}\') + VisualCppFile;
  if not FileExists(Installer) then
    exit;
  if not ShellExec('runas', Installer, '/install /passive /norestart', '', SW_SHOWNORMAL, ewWaitUntilTerminated, ResultCode) then
    SuppressibleMsgBox(CustomMessage('VisualCppRefused'), mbError, MB_OK, IDOK)
  else if ResultCode = 3010 then
    RestartAfterVisualCpp := True
  else if (ResultCode <> 0) and (ResultCode <> 1638) then
    SuppressibleMsgBox(FmtMessage(CustomMessage('VisualCppInstallFailed'), [IntToStr(ResultCode)]), mbError, MB_OK, IDOK);
  DeleteFile(Installer);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  NeedsRestart := False;
  InstallVisualCppWanted := LacksVisualCpp and WizardIsTaskSelected('visualcpp');
  if InstallVisualCppWanted and not IsVisualCppReady and WizardSilent() then
    DownloadVisualCppSilently;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  if CurPageID = wpSelectDir then
    UseFolderOfES
  else if (CurPageID = wpReady) and not WizardSilent() and LacksVisualCpp and WizardIsTaskSelected('visualcpp') and not IsVisualCppReady then
    DownloadVisualCpp;
  Result := True;
end;

function NeedRestart(): Boolean;
begin
  Result := RestartAfterVisualCpp;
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
  if InstallVisualCppWanted and IsVisualCppReady then
    InstallVisualCpp;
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
