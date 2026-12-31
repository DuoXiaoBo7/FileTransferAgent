; FileTransferAgent installer (Chinese only, admin, httpd-style -k service control)
; Payload: real\ (flat exe + licenses + static\)
#define AppName "FileTransferAgent"
#define AppVersion "1.0.0"

[Setup]
AppId={{78BAA2F6-2852-5ADD-9664-AFE3D28E0624}
AppName={#AppName}
AppVerName={#AppName} {#AppVersion}
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}
VersionInfoProductVersion={#AppVersion}
AppPublisher=James Ma
DefaultDirName={commonpf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppName}.exe
UninstallDisplayName={#AppName}
ArchitecturesAllowed=x64compatible
PrivilegesRequired=admin
ArchitecturesInstallIn64BitMode=x64compatible
DefaultGroupName=文件传输助手
OutputDir=.
OutputBaseFilename={#AppName}Setup
SetupIconFile=..\src\static\FileTransferAgent.ico
SolidCompression=yes
WizardStyle=modern dynamic windows11
LanguageDetectionMethod=none
UsePreviousLanguage=no
UsePreviousAppDir=no

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Files]
Source: ".\real\*"; DestDir: "{app}"; Excludes: "*.old"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\文件传输助手"; Filename: "{app}\{#AppName}.exe"
Name: "{autodesktop}\文件传输助手"; Filename: "{app}\{#AppName}.exe"

[UninstallDelete]
Type: filesandordirs; Name: "{app}\logs"

[Code]
procedure RunServiceCommand(const Cmd: String);
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{app}\{#AppName}.exe'), '-k ' + Cmd, '',
       SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    RunServiceCommand('uninstall');
    RunServiceCommand('install');
    RunServiceCommand('start');
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    RunServiceCommand('uninstall');
end;
