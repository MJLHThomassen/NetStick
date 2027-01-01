; The installer for Windows, made with Inno Setup. installer/build.ts runs this.
#define Data "{commonappdata}\NetStick"

[Setup]
AppId=NetStick
AppName=NetStick
AppVersion={#Version}
AppPublisher=NetStick
AppPublisherURL=https://github.com/MJLHThomassen/NetStick
DefaultDirName={commonpf64}\NetStick
OutputDir=..\build
OutputBaseFilename=NetStick-Windows
SetupIconFile=netstick.ico
UninstallDisplayIcon={app}\NetStick.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
; Only two screens: install and ready.
DisableWelcomePage=no
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
CloseApplications=no

[Messages]
SetupWindowTitle=NetStick Setup
WelcomeLabel1=Install NetStick on this computer
WelcomeLabel2=NetStick keeps your files in one place and sends them to your sticks over Wi-Fi.%n%n•  It starts together with Windows.%n•  Devices in your own network can reach it.%n•  This computer has to be on to sync your sticks.
FinishedHeadingLabel=NetStick is installed
FinishedLabelNoIcons=Choose a password in your browser to finish. You can find NetStick in the Start menu later.
FinishedLabel=Choose a password in your browser to finish. You can find NetStick in the Start menu later.
ClickNext=
ClickFinish=
ConfirmUninstall=Do you want to remove NetStick from this computer?

[InstallDelete]
Type: filesandordirs; Name: "{app}\server"

[Files]
Source: "..\build\app\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
Source: "task.xml"; DestDir: "{tmp}"; Flags: deleteafterinstall

[Dirs]
Name: "{#Data}"; Flags: uninsneveruninstall
Name: "{#Data}\data"; Flags: uninsneveruninstall

[Icons]
Name: "{autoprograms}\NetStick"; Filename: "{app}\NetStick.exe"; Parameters: "--open"

[Registry]
; Show the icon next to the clock for everyone who signs in.
Root: HKLM64; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "NetStick"; ValueData: """{app}\NetStick.exe"""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\NetStick.exe"; Flags: nowait runasoriginaluser skipifsilent
Filename: "{app}\NetStick.exe"; Parameters: "--open"; Description: "Open NetStick now"; Flags: postinstall nowait skipifsilent

[Code]
{ Run a program of Windows without showing it. Returns if it worked. }
function RunHidden(Name, Params: String): Boolean;
var
  ExitCode: Integer;
begin
  Result := Exec(ExpandConstant('{sys}\') + Name, ExpandConstant(Params), '', SW_HIDE, ewWaitUntilTerminated, ExitCode) and (ExitCode = 0);
  Log(Name + ' ' + Params + ': ' + IntToStr(ExitCode));
end;

{ Stop the server and the icon, and wait until Windows lets go of their files. }
function StopServer(): Boolean;
var
  Tries: Integer;
  Node: String;
begin
  Node := ExpandConstant('{app}\node.exe');
  RunHidden('taskkill.exe', '/F /IM NetStick.exe');
  RunHidden('schtasks.exe', '/End /TN NetStick');
  for Tries := 1 to 30 do
  begin
    Result := not FileExists(Node) or DeleteFile(Node);
    if Result then exit;
    Sleep(500);
  end;
end;

{ Make the window look like the design, without the picture on the left. }
procedure InitializeWizard();
var
  Left, Width: Integer;
begin
  Left := ScaleX(28);
  Width := WizardForm.WelcomePage.ClientWidth - 2 * Left;
  WizardForm.WizardBitmapImage.Visible := False;
  WizardForm.WizardBitmapImage2.Visible := False;
  WizardForm.WelcomeLabel1.Left := Left;
  WizardForm.WelcomeLabel1.Width := Width;
  WizardForm.WelcomeLabel2.Left := Left;
  WizardForm.WelcomeLabel2.Width := Width;
  WizardForm.FinishedHeadingLabel.Left := Left;
  WizardForm.FinishedHeadingLabel.Width := Width;
  WizardForm.FinishedLabel.Left := Left;
  WizardForm.FinishedLabel.Width := Width;
  WizardForm.RunList.Left := Left;
  WizardForm.RunList.Width := Width;
end;

procedure CurPageChanged(PageId: Integer);
begin
  if PageId = wpWelcome then WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if not StopServer() then Result := 'The older version of NetStick doesn''t stop. Restart your computer and try again.';
end;

{ Let the server write in its folder. Only the server and administrators can read the data. }
procedure SetPermissions();
begin
  RunHidden('icacls.exe', '"{#Data}" /inheritance:r /grant:r *S-1-5-18:(OI)(CI)F *S-1-5-32-544:(OI)(CI)F *S-1-5-19:(OI)(CI)M *S-1-5-32-545:(OI)(CI)RX');
  RunHidden('icacls.exe', '"{#Data}\data" /inheritance:r /grant:r *S-1-5-18:(OI)(CI)F *S-1-5-32-544:(OI)(CI)F *S-1-5-19:(OI)(CI)M');
end;

{ Let everyone who uses this computer start and stop the server, for the icon next to the clock. }
procedure AllowStartAndStop();
var
  Service, Task: Variant;
begin
  Service := CreateOleObject('Schedule.Service');
  Service.Connect();
  Task := Service.GetFolder('\').GetTask('NetStick');
  Task.SetSecurityDescriptor('D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;IU)', 0);
end;

procedure RemoveFirewallRule();
begin
  RunHidden('netsh.exe', 'advfirewall firewall delete rule name=NetStick');
end;

procedure StartServer();
var
  Tries: Integer;
  Address: String;
begin
  Address := ExpandConstant('{#Data}\address.txt');
  DeleteFile(Address);
  RemoveFirewallRule();
  RunHidden('netsh.exe', 'advfirewall firewall add rule name=NetStick dir=in action=allow profile=any remoteip=localsubnet program="{app}\node.exe"');
  RunHidden('schtasks.exe', '/Create /F /TN NetStick /XML "{tmp}\task.xml"');
  AllowStartAndStop();
  RunHidden('schtasks.exe', '/Run /TN NetStick');
  for Tries := 1 to 120 do
  begin
    if FileExists(Address) then exit;
    Sleep(500);
  end;
  SuppressibleMsgBox('NetStick is installed, but it doesn''t start. You can find the reason in ' + ExpandConstant('{#Data}\netstick.log'), mbError, MB_OK, IDOK);
end;

procedure CurStepChanged(Step: TSetupStep);
begin
  if Step = ssPostInstall then
  begin
    SetPermissions();
    StartServer();
  end;
end;

{ Delete the data in the folder that somebody chose in the dashboard. Other files in it stay. }
procedure DeleteChosenFolder();
var
  Text: AnsiString;
  Folder: String;
begin
  if not LoadStringFromFile(ExpandConstant('{#Data}\data-folder.txt'), Text) then exit;
  Folder := Trim(UTF8Decode(Text));
  if not FileExists(Folder + '\netstick.db') then exit;
  DelTree(Folder + '\netstick.db*', False, True, False);
  DeleteFile(Folder + '\https.pem');
  DelTree(Folder + '\files', True, True, True);
  DelTree(Folder + '\incoming', True, True, True);
  RemoveDir(Folder);
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Answer: Integer;
begin
  if Step <> usUninstall then exit;
  Answer := SuppressibleTaskDialogMsgBox('Do you want to keep your files?',
    'If you keep them, they are back when you install NetStick again. The files on your sticks stay in both cases.',
    mbConfirmation, MB_YESNO, ['Keep my files', 'Delete my files'], 0, IDYES);
  StopServer();
  RunHidden('schtasks.exe', '/Delete /F /TN NetStick');
  RemoveFirewallRule();
  DeleteFile(ExpandConstant('{#Data}\address.txt'));
  if Answer = IDNO then
  begin
    DeleteChosenFolder();
    DelTree(ExpandConstant('{#Data}'), True, True, True);
  end;
end;
