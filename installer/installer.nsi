Unicode true
SetCompressor /SOLID lzma
Name "Shorts Generator"
OutFile "ShortsGenerator-Setup.exe"
; $PROGRAMFILES = C:\Program Files (x86) on 64-bit, C:\Program Files on 32-bit -> universal
InstallDir "$PROGRAMFILES\Shorts Generator"
InstallDirRegKey HKLM "Software\ShortsGenerator" "InstallDir"
RequestExecutionLevel admin
!include "MUI2.nsh"
!define MUI_ABORTWARNING
!define MUI_ICON "assets\app.ico"
!define MUI_UNICON "assets\app.ico"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
Section "Shorts Generator" SEC01
  SetOutPath "$INSTDIR"
  File "build\Release\ShortsGenerator.exe"
  WriteRegStr HKLM "Software\ShortsGenerator" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\Shorts Generator"
  CreateShortcut "$SMPROGRAMS\Shorts Generator\Shorts Generator.lnk" "$INSTDIR\ShortsGenerator.exe"
  CreateShortcut "$SMPROGRAMS\Shorts Generator\Uninstall.lnk" "$INSTDIR\Uninstall.exe"
  CreateShortcut "$DESKTOP\Shorts Generator.lnk" "$INSTDIR\ShortsGenerator.exe"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShortsGenerator" "DisplayName" "Shorts Generator"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShortsGenerator" "DisplayVersion" "1.0.0"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShortsGenerator" "Publisher" "Shorts Generator"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShortsGenerator" "DisplayIcon" "$INSTDIR\ShortsGenerator.exe"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShortsGenerator" "UninstallString" "$\"$INSTDIR\Uninstall.exe$\""
SectionEnd
Section "Uninstall"
  Delete "$INSTDIR\ShortsGenerator.exe"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$DESKTOP\Shorts Generator.lnk"
  Delete "$SMPROGRAMS\Shorts Generator\Shorts Generator.lnk"
  Delete "$SMPROGRAMS\Shorts Generator\Uninstall.lnk"
  RMDir "$SMPROGRAMS\Shorts Generator"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShortsGenerator"
  DeleteRegKey HKLM "Software\ShortsGenerator"
SectionEnd
