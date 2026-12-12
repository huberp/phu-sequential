#if Ver < EncodeVer(6, 6, 0) || Ver >= EncodeVer(6, 7, 0)
#error Inno Setup 6.6 is required.
#endif

[Setup]
AppId={#AppId}
AppName={#Product}
AppPublisher={#Publisher}
AppVersion={#DisplayVersion}
VersionInfoVersion={#NumericVersion}
VersionInfoProductVersion={#NumericVersion}
VersionInfoProductTextVersion={#DisplayVersion}
CreateAppDir=no
UninstallFilesDir={commonappdata}\PHU\{#Product}\Uninstall
DisableProgramGroupPage=yes
DisableReadyPage=yes
DisableWelcomePage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
WizardImageFile={#ProductImage}
UninstallDisplayName={#Product} {#DisplayVersion}
OutputBaseFilename={#Product}-{#Tag}-windows-x64
Compression=lzma2
SolidCompression=yes

[Files]
Source: "{#Redist}"; DestName: "VC_redist.x64.exe"; Flags: dontcopy
Source: "{#Binary}"; DestDir: "{commoncf64}\VST3\PHUplugins"; DestName: "{#Product}.vst3"; Flags: ignoreversion

[Code]
const
  VersionKey = 'Software\PHU\{#AppId}';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#AppId}_is1';
  RuntimeKey = 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64';

var
  RuntimeConsent: Boolean;
  RuntimeReboot: Boolean;
  RuntimeOutcome: String;
  DonationLink: TNewStaticText;

function ParseVersion(const Text: String; var Version: Int64): Boolean;
var
  Parts: TArrayOfString;
  Numbers: array[0..3] of Integer;
  I: Integer;
begin
  Result := False;
  Parts := StringSplit(Text, ['.'], stAll);
  if GetArrayLength(Parts) <> 4 then
    Exit;
  for I := 0 to 3 do
  begin
    Numbers[I] := StrToIntDef(Parts[I], -1);
    if (Numbers[I] < 0) or (Numbers[I] > 65535) then
      Exit;
  end;
  Version := PackVersionComponents(Numbers[0], Numbers[1], Numbers[2], Numbers[3]);
  Result := True;
end;

function RuntimeRegistryReady: Boolean;
var
  Installed, Major, Minor, Build, Revision: Cardinal;
  Required: Int64;
begin
  Result := False;
  if not ParseVersion('{#RuntimeVersion}', Required) then
    Exit;
  if not RegQueryDWordValue(HKLM32, RuntimeKey, 'Installed', Installed) or
     not RegQueryDWordValue(HKLM32, RuntimeKey, 'Major', Major) or
     not RegQueryDWordValue(HKLM32, RuntimeKey, 'Minor', Minor) or
     not RegQueryDWordValue(HKLM32, RuntimeKey, 'Bld', Build) or
     not RegQueryDWordValue(HKLM32, RuntimeKey, 'Rbld', Revision) then
    Exit;
  if (Major > 65535) or (Minor > 65535) or (Build > 65535) or
     (Revision > 65535) then
    Exit;
  Result := (Installed = 1) and
    (ComparePackedVersion(PackVersionComponents(Major, Minor, Build, Revision), Required) >= 0);
end;

function RuntimeDllReady(const Name: String): Boolean;
var
  MS, LS: Cardinal;
  Required: Int64;
begin
  Result := False;
  if not ParseVersion('{#RuntimeVersion}', Required) then
    Exit;
  if not GetVersionNumbers(ExpandConstant('{sys}\') + Name, MS, LS) then
    Exit;
  Result := ComparePackedVersion(
    PackVersionNumbers(MS, LS),
    Required) >= 0;
end;

function RuntimeReady: Boolean;
begin
  Result := RuntimeRegistryReady and RuntimeDllReady('vcruntime140.dll') and
    RuntimeDllReady('vcruntime140_1.dll') and RuntimeDllReady('msvcp140.dll');
end;

function InitializeSetup: Boolean;
var
  InstalledText: String;
  InstalledVersion, IncomingVersion: Int64;
begin
  Result := False;
  if not ParseVersion('{#NumericVersion}', IncomingVersion) then
  begin
    MsgBox('Invalid installer version.', mbCriticalError, MB_OK);
    Exit;
  end;
  if RegKeyExists(HKLM64, UninstallKey) or RegKeyExists(HKLM64, VersionKey) then
  begin
    if not RegQueryStringValue(HKLM64, VersionKey, 'Version', InstalledText) or
       not ParseVersion(InstalledText, InstalledVersion) then
    begin
      MsgBox('The installed product version is missing or invalid. Installation cannot continue.',
        mbCriticalError, MB_OK);
      Exit;
    end;
    if ComparePackedVersion(IncomingVersion, InstalledVersion) < 0 then
    begin
      MsgBox('A newer version is already installed.', mbCriticalError, MB_OK);
      Exit;
    end;
  end;
  Result := True;
end;

procedure OpenDonation(Sender: TObject);
var
  ErrorCode: Integer;
begin
  if not ShellExec('open', '{#DonationUrl}', '', '', SW_SHOWNORMAL, ewNoWait, ErrorCode) then
    MsgBox('Could not open the donation link. Visit {#DonationUrl}', mbInformation, MB_OK);
end;

procedure InitializeWizard;
var
  Status: String;
begin
  if RuntimeReady then
    Status := 'The required Visual C++ runtime is installed.'
  else
    Status := 'The required Visual C++ runtime is missing or needs an update.';
  WizardForm.WelcomeLabel2.Caption :=
    'Install {#Product} to:' + #13#10 +
    ExpandConstant('{commoncf64}\VST3\PHUplugins') + #13#10#13#10 + Status;
  DonationLink := TNewStaticText.Create(WizardForm);
  DonationLink.Parent := WizardForm.FinishedPage;
  DonationLink.Left := WizardForm.FinishedLabel.Left;
  DonationLink.Top := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(8);
  DonationLink.Caption := 'Support development: {#DonationUrl}';
  DonationLink.Font.Color := clBlue;
  DonationLink.Font.Style := [fsUnderline];
  DonationLink.Cursor := crHand;
  DonationLink.OnClick := @OpenDonation;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpWelcome then
    WizardForm.NextButton.Caption := 'Install';
  if CurPageID = wpFinished then
    WizardForm.FinishedLabel.Caption := WizardForm.FinishedLabel.Caption + #13#10#13#10 +
      'Visual C++ runtime: ' + RuntimeOutcome;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = wpWelcome) and not RuntimeReady then
  begin
    if WizardSilent then
    begin
      SuppressibleMsgBox('The required runtime needs explicit consent. Run the installer interactively.',
        mbError, MB_OK, IDOK);
      Result := False;
      Exit;
    end;
    RuntimeConsent := MsgBox('Install the required Microsoft Visual C++ runtime?',
      mbConfirmation, MB_YESNO) = IDYES;
    Result := RuntimeConsent;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ExitCode: Integer;
begin
  Result := '';
  RuntimeOutcome := 'already installed';
  if not RuntimeReady then
  begin
    if not RuntimeConsent then
    begin
      Result := 'The required runtime was not approved. Installation cancelled.';
      Exit;
    end;
    ExtractTemporaryFile('VC_redist.x64.exe');
    if not Exec(ExpandConstant('{tmp}\VC_redist.x64.exe'),
      '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ExitCode) then
    begin
      Result := 'Could not start the Visual C++ runtime installer.';
      Exit;
    end;
    if (ExitCode <> 0) and (ExitCode <> 3010) then
    begin
      Result := 'Visual C++ runtime installation failed with exit code ' + IntToStr(ExitCode) + '.';
      Exit;
    end;
    RuntimeReboot := ExitCode = 3010;
    if not RuntimeReady then
    begin
      NeedsRestart := RuntimeReboot;
      if RuntimeReboot then
        Result := 'The runtime requires a restart. Restart Windows and run this installer again.'
      else
        Result := 'The required Visual C++ runtime is unavailable after installation.';
      Exit;
    end;
    RuntimeOutcome := 'installed';
    if RuntimeReboot then
      RuntimeOutcome := 'installed; restart required';
  end;
end;

function NeedRestart: Boolean;
begin
  Result := RuntimeReboot;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and
     not RegWriteStringValue(HKLM64, VersionKey, 'Version', '{#NumericVersion}') then
    RaiseException('Could not record the installed product version.');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
  begin
    if not RegDeleteValue(HKLM64, VersionKey, 'Version') then
      SuppressibleMsgBox('Could not remove the product version metadata.',
        mbError, MB_OK, IDOK);
    RegDeleteKeyIfEmpty(HKLM64, VersionKey);
  end;
end;
