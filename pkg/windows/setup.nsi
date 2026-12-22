; The installer: for the signed-in user only (no administrator), into %LOCALAPPDATA%\Programs\LisaIPTV. What the program keeps (%LOCALAPPDATA%\LisaIPTV) is
; left alone by an update, and by an uninstall unless the user says otherwise. tools/package-win.sh gives VER, STAGE, OUT, ICO.
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LisaIPTV"
Name "LisaIPTV"
OutFile "${OUT}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\LisaIPTV"
SetCompressor /SOLID lzma
VIProductVersion "${VER}.0"
VIAddVersionKey "ProductName" "LisaIPTV"
VIAddVersionKey "FileDescription" "LisaIPTV setup"
VIAddVersionKey "FileVersion" "${VER}"
VIAddVersionKey "ProductVersion" "${VER}"
VIAddVersionKey "LegalCopyright" "GPL-3.0"
!define MUI_ICON "${ICO}"
!define MUI_UNICON "${ICO}"
!define MUI_FINISHPAGE_RUN "$INSTDIR\LisaIPTV.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro CLOSED un
Function ${un}Closed
  again:
  FindWindow $0 "LisaIPTV"
  ${If} $0 <> 0
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "LisaIPTV is open. Close it, then choose Retry." /SD IDCANCEL IDRETRY again
    Abort
  ${EndIf}
FunctionEnd
!macroend
!insertmacro CLOSED ""
!insertmacro CLOSED "un."

Section
  Call Closed
  RMDir /r "$INSTDIR\assets"
  RMDir /r "$INSTDIR\licenses"
  SetOutPath "$INSTDIR"
  File /r "${STAGE}/*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\LisaIPTV.lnk" "$INSTDIR\LisaIPTV.exe"
  CreateShortcut "$DESKTOP\LisaIPTV.lnk" "$INSTDIR\LisaIPTV.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "LisaIPTV"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VER}"
  WriteRegStr HKCU "${KEY}" "Publisher" "LisaIPTV"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\LisaIPTV.exe"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Call un.Closed
  RMDir /r "$INSTDIR\assets"
  RMDir /r "$INSTDIR\licenses"
  Delete "$INSTDIR\LisaIPTV.exe"
  Delete "$INSTDIR\SDL2.dll"
  Delete "$INSTDIR\libmpv-2.dll"
  Delete "$INSTDIR\libcurl-x64.dll"
  Delete "$INSTDIR\appinfo.json"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\LisaIPTV.lnk"
  Delete "$DESKTOP\LisaIPTV.lnk"
  DeleteRegKey HKCU "${KEY}"
  MessageBox MB_YESNO|MB_DEFBUTTON2 "Also remove your sign-in, settings and watch history from this computer?" /SD IDNO IDNO keep
  RMDir /r "$LOCALAPPDATA\LisaIPTV"
  keep:
SectionEnd
