; CNTNT Windows installer (Inno Setup 6): the VST3 for your DAW, plus the CNTNT app (standalone).
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

[Setup]
AppId={{B7E3F1A2-5C4D-4E8F-9A61-2D7C0E3B5F48}
AppName=CNTNT
AppVersion={#AppVersion}
AppPublisher=World Is Bond
AppPublisherURL=https://github.com/armyzennbeats-sys/cntnt
DefaultDirName={autopf}\World Is Bond\CNTNT
DisableDirPage=yes
DefaultGroupName=CNTNT
DisableProgramGroupPage=yes
UninstallDisplayName=CNTNT (World Is Bond)
UninstallDisplayIcon={app}\CNTNT.exe
OutputDir=..\dist
OutputBaseFilename=CNTNT-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
SetupIconFile=cntnt.ico
CloseApplications=yes

[Messages]
WelcomeLabel2=This installs CNTNT by World Is Bond:%n%n- the VST3 plug-in in C:\Program Files\Common Files\VST3, where Cubase, FL Studio, Ableton Live, Studio One, Reaper and Bitwig find it%n- the CNTNT app, for full-screen visuals, filming with your camera and exporting without a DAW%n%nClose your DAW before continuing.

[Tasks]
Name: "desktopicon"; Description: "Put a CNTNT shortcut on the desktop"; Flags: unchecked

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\CNTNT.vst3"

[Files]
Source: "..\dist\CNTNT\CNTNT.vst3\*"; DestDir: "{commoncf64}\VST3\CNTNT.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\dist\CNTNT\CNTNT.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\CNTNT\INSTALL.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\CNTNT"; Filename: "{app}\CNTNT.exe"
Name: "{autodesktop}\CNTNT"; Filename: "{app}\CNTNT.exe"; Tasks: desktopicon

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""CNTNT Send to phone"""; Flags: runhidden; RunOnceId: "fw"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\CNTNT.vst3"

[Run]
; "Send to phone": let phones on your home/private Wi-Fi reach CNTNT's link (ports 47810-47829, private networks only)
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""CNTNT Send to phone"""; Flags: runhidden
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""CNTNT Send to phone"" dir=in action=allow protocol=TCP localport=47810-47829 profile=private"; Flags: runhidden
Filename: "{app}\CNTNT.exe"; Description: "Open the CNTNT app now"; Flags: postinstall nowait skipifsilent unchecked
