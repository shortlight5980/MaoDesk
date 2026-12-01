#ifndef AppBinary
  #define AppBinary SourcePath + "\..\build\Release\MaoDesk.exe"
#endif
#define PetName "小猫映射桌宠"
#define PetVersion GetVersionNumbersString(AppBinary)

[Setup]
AppId=MaoDesk.DesktopPet
AppName={#PetName}
AppVersion={#PetVersion}
AppPublisher=MaoDesk
VersionInfoVersion={#PetVersion}
VersionInfoDescription={#PetName}安装程序
DefaultDirName={userpf}\MaoDesk
DefaultGroupName={#PetName}
PrivilegesRequired=lowest
MinVersion=10.0.17134
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableWelcomePage=yes
DisableDirPage=no
DisableProgramGroupPage=yes
ShowLanguageDialog=no
WizardStyle=modern
SetupIconFile=..\mao.ico
UninstallDisplayIcon={app}\MaoDesk.exe
OutputDir=..\build\Installer
OutputBaseFilename=小猫映射桌宠-安装包
Compression=lzma2
SolidCompression=yes
RestartApplications=no

[Languages]
Name: "zhcn"; MessagesFile: "ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; Flags: unchecked

[Files]
Source: "{#AppBinary}"; DestDir: "{app}"; DestName: "MaoDesk.exe"; Flags: ignoreversion

[Icons]
Name: "{group}\{#PetName}"; Filename: "{app}\MaoDesk.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\{#PetName}"; Filename: "{app}\MaoDesk.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\MaoDesk.exe"; Description: "启动{#PetName}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent
