; The installer of Goggles Utils, made with Inno Setup 6, which build.ps1 calls: it installs for the user,
; without asking for administrator rights, in %LOCALAPPDATA%\Programs\Goggles Utils, with the shortcut in the Start
; menu and the uninstaller in Settings > Apps. The version comes from goggles-utils.exe itself. When
; uninstalling, it deletes the power profile that the app writes to the NVIDIA driver, the settings of the app in the
; Windows registry and the diagnostics. The recordings stay.
#define Versao GetStringFileInfo(AddBackslash(SourcePath) + "build\goggles-utils.exe", "ProductVersion")

[Setup]
AppId={{390BC7F0-0562-48B1-803C-4ABCE6C32E2B}
AppName=Goggles Utils
AppVersion={#Versao}
AppVerName=Goggles Utils {#Versao}
AppComments={cm:Resumo}
AppPublisher=Vinícius Serafim
AppPublisherURL=https://github.com/vsserafim/goggles-utils
AppSupportURL=https://github.com/vsserafim/goggles-utils/issues
DefaultDirName={autopf}\Goggles Utils
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
OutputDir=build
OutputBaseFilename=goggles-utils-{#Versao}
SetupIconFile=goggles-utils.ico
UninstallDisplayIcon={app}\goggles-utils.exe
UninstallDisplayName=Goggles Utils
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Languages]
; Inno Setup opens in the language of Windows, or in the first one here.
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[CustomMessages]
en.Resumo=Shows and records the Goggles 3 LiveView, sends a PC screen or window to the goggles, and converts analog DVR recordings
pt.Resumo=Vê e grava o LiveView do Goggles 3, manda a ele uma tela ou uma janela do PC, e converte as gravações do DVR analógico
es.Resumo=Muestra y graba el LiveView de las Goggles 3, les envía una pantalla o una ventana del PC y convierte las grabaciones del DVR analógico
fr.Resumo=Affiche et enregistre le LiveView des Goggles 3, leur envoie un écran ou une fenêtre du PC et convertit les enregistrements du DVR analogique
it.Resumo=Mostra e registra il LiveView dei Goggles 3, invia loro uno schermo o una finestra del PC e converte le registrazioni del DVR analogico
pl.Resumo=Pokazuje i nagrywa LiveView z gogli Goggles 3, wysyła do nich ekran lub okno z komputera i konwertuje nagrania z analogowego DVR
de.Resumo=Zeigt das LiveView der Goggles 3 und nimmt es auf, sendet einen Bildschirm oder ein Fenster des PCs an die Brille und konvertiert analoge DVR-Aufnahmen
en.Atalho=See what the goggles show, and send them a screen or a window
pt.Atalho=Vê o que os óculos mostram, e manda a eles uma tela ou uma janela
es.Atalho=Mira lo que muestran las gafas y envíales una pantalla o una ventana
fr.Atalho=Voir ce que montre le casque, et lui envoyer un écran ou une fenêtre
it.Atalho=Vedi ciò che mostrano gli occhiali e invia loro uno schermo o una finestra
pl.Atalho=Zobacz, co pokazują gogle, i wyślij do nich ekran lub okno
de.Atalho=Sehen, was die Brille zeigt, und einen Bildschirm oder ein Fenster an sie senden
en.AbertoAoInstalar=Goggles Utils is still open. Close it and try again.
pt.AbertoAoInstalar=O Goggles Utils continua aberto. Feche-o e tente de novo.
es.AbertoAoInstalar=Goggles Utils sigue abierto. Ciérrelo e inténtelo de nuevo.
fr.AbertoAoInstalar=Goggles Utils est toujours ouvert. Fermez-le et réessayez.
it.AbertoAoInstalar=Goggles Utils è ancora aperto. Chiudilo e riprova.
pl.AbertoAoInstalar=Program Goggles Utils jest nadal otwarty. Zamknij go i spróbuj ponownie.
de.AbertoAoInstalar=Goggles Utils ist noch geöffnet. Schließen Sie es und versuchen Sie es erneut.
en.AbertoAoDesinstalar=Goggles Utils is still open. Close it and uninstall again.
pt.AbertoAoDesinstalar=O Goggles Utils continua aberto. Feche-o e desinstale de novo.
es.AbertoAoDesinstalar=Goggles Utils sigue abierto. Ciérrelo y vuelva a desinstalarlo.
fr.AbertoAoDesinstalar=Goggles Utils est toujours ouvert. Fermez-le et relancez la désinstallation.
it.AbertoAoDesinstalar=Goggles Utils è ancora aperto. Chiudilo e ripeti la disinstallazione.
pl.AbertoAoDesinstalar=Program Goggles Utils jest nadal otwarty. Zamknij go i spróbuj odinstalować ponownie.
de.AbertoAoDesinstalar=Goggles Utils ist noch geöffnet. Schließen Sie es und starten Sie die Deinstallation erneut.

[Tasks]
Name: "atalho"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "build\goggles-utils.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\goggles-utils-cli.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "ffmpeg\ffmpeg.exe"; DestDir: "{app}\ffmpeg"; Flags: ignoreversion
Source: "ai\realesr-general-x4v3.bin"; DestDir: "{app}\ai"; Flags: ignoreversion
Source: "build\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion

[InstallDelete]
; The folders of the licenses and of the neural network up to 0.2.0.
Type: filesandordirs; Name: "{app}\licencas"
Type: filesandordirs; Name: "{app}\ia"

[Icons]
Name: "{autoprograms}\Goggles Utils"; Filename: "{app}\goggles-utils.exe"; Comment: "{cm:Atalho}"
Name: "{autodesktop}\Goggles Utils"; Filename: "{app}\goggles-utils.exe"; Tasks: atalho

[Run]
Filename: "{app}\goggles-utils.exe"; Description: "{cm:LaunchProgram,Goggles Utils}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\goggles-utils-cli.exe"; Parameters: "power off"; Flags: runhidden; RunOnceId: "energia"

[UninstallDelete]
Type: filesandordirs; Name: "{localappdata}\Goggles Utils"

[Registry]
Root: HKCU; Subkey: "Software\Goggles Utils"; Flags: uninsdeletekey

[Code]
// Installing over it and uninstalling both close the open app, which saves the recording in progress and exits. The
// closing of Inno Setup itself is not enough: it gives up when an ffmpeg of the app is running. And WM_CLOSE alone
// is not enough either: during VTX, it sends the window to the tray. It is kept for the versions without Exit.
function FecharAplicativo(): Boolean;
var
  Janela: HWND;
  I: Integer;
begin
  Janela := FindWindowByClassName('goggles-utils.janela');
  if Janela <> 0 then begin
    PostMessage(Janela, 273, 122, 0);  // WM_COMMAND, with the ID_SAIR of window.cpp
    PostMessage(Janela, 16, 0, 0);     // WM_CLOSE
  end;
  for I := 1 to 400 do begin
    if not CheckForMutexes('Local\goggles-utils.aplicativo') then
      Break;
    Sleep(100);
  end;
  Result := not CheckForMutexes('Local\goggles-utils.aplicativo');
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if not FecharAplicativo() then
    Result := CustomMessage('AbertoAoInstalar');
end;

function InitializeUninstall(): Boolean;
begin
  Result := FecharAplicativo();
  if not Result then
    SuppressibleMsgBox(CustomMessage('AbertoAoDesinstalar'), mbError, MB_OK, IDOK);
end;
