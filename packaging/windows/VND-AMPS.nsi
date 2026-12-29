; VND AMPS setup for Windows: puts the VST3 where every DAW looks. makensis /DVERSION=x /DPAYLOAD=dir /DOUTPUT=file
; PAYLOAD holds the folder "VND AMPS.vst3".
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
Name "VND AMPS"
BrandingText "VND AMPS ${VERSION} by Phase3 Audio"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "VND AMPS"
VIAddVersionKey "FileDescription" "VND AMPS Setup"
VIAddVersionKey "CompanyName" "Phase3 Audio"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Phase3 Audio"
ManifestDPIAware true
OutFile "${OUTPUT}"
InstallDir "$PROGRAMFILES64\VND AMPS"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
!define PLUGIN "VND AMPS.vst3"
!define MODULE "Contents\x86_64-win\VND AMPS.vst3"
!define REGKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\VND AMPS"
!define MUI_ICON "vnd-amps.ico"
!define MUI_UNICON "vnd-amps.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "installer-side.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "installer-side.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "installer-header.bmp"
!define MUI_HEADERIMAGE_RIGHT
!define MUI_WELCOMEPAGE_TEXT "$(WELCOME)"
!define MUI_FINISHPAGE_TEXT "$(FINISH)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Greek"
LangString WELCOME ${LANG_ENGLISH} "This installs VND AMPS, a free VST3 plugin with guitar and bass amps by Phase3 Audio.$\r$\n$\r$\nClose your DAW first. Your presets and projects are kept."
LangString WELCOME ${LANG_GREEK} "Εγκατάσταση του VND AMPS, ενός δωρεάν VST3 plugin με ενισχυτές για κιθάρα και μπάσο από το Phase3 Audio.$\r$\n$\r$\nΚλείσε πρώτα το DAW σου. Τα presets και τα projects σου μένουν όπως είναι."
LangString FINISH ${LANG_ENGLISH} "Open your DAW, scan for new plugins if it does not do it by itself, and look for VND AMPS."
LangString FINISH ${LANG_GREEK} "Άνοιξε το DAW σου, κάνε σάρωση για νέα plugins αν δεν την κάνει μόνο του, και ψάξε το VND AMPS."
LangString INUSE ${LANG_ENGLISH} "VND AMPS is in use. Close your DAW and press Retry."
LangString INUSE ${LANG_GREEK} "Το VND AMPS χρησιμοποιείται. Κλείσε το DAW σου και πάτα Επανάληψη."
LangString NEED64 ${LANG_ENGLISH} "VND AMPS needs 64-bit Windows."
LangString NEED64 ${LANG_GREEK} "Το VND AMPS θέλει Windows 64-bit."

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "$(NEED64)" /SD IDOK
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd
Function un.onInit
  SetRegView 64
FunctionEnd

; Sets the folder ${DIR} aside as .old; $R2 is "" if that worked. Windows lets the folder of a loaded plugin be renamed,
; so its file is asked first: it cannot be opened for writing while a DAW has it. (Reading the error flag clears it.)
!macro SetAside DIR
  StrCpy $R2 ""
  ClearErrors
  ${If} ${FileExists} "${DIR}\${PLUGIN}\${MODULE}"
    FileOpen $R1 "${DIR}\${PLUGIN}\${MODULE}" a
    ${If} ${Errors}
      StrCpy $R2 "in use"
    ${Else}
      FileClose $R1
    ${EndIf}
  ${EndIf}
  ${If} $R2 == ""
    ClearErrors
    Rename "${DIR}\${PLUGIN}" "${DIR}\${PLUGIN}.old"
    ${If} ${Errors}
      StrCpy $R2 "in use"
    ${EndIf}
  ${EndIf}
!macroend

; Puts the plugin in the folder $R0. The copy already there is set aside first, and comes back if the new one cannot be written.
Function PutPlugin
  RMDir /r "$R0\${PLUGIN}.old"
  retry:
  ${If} ${FileExists} "$R0\${PLUGIN}\*.*"
    !insertmacro SetAside "$R0"
    ${If} $R2 != ""
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(INUSE)" /SD IDCANCEL IDRETRY retry
      SetErrorLevel 2
      Abort
    ${EndIf}
  ${EndIf}
  ClearErrors
  SetOverwrite try
  SetOutPath "$R0"
  File /r "${PAYLOAD}\${PLUGIN}"
  ${If} ${Errors}
    SetOutPath "$TEMP"
    RMDir /r "$R0\${PLUGIN}"
    Rename "$R0\${PLUGIN}.old" "$R0\${PLUGIN}"
    SetErrorLevel 3
    Abort
  ${EndIf}
  SetOutPath "$TEMP"
  RMDir /r "$R0\${PLUGIN}.old"
FunctionEnd

Section
  StrCpy $R0 "$COMMONFILES64\VST3"
  Call PutPlugin
  ; Phase3 keeps its own copy in the user's folder and looks there first: bring it to the same version
  ${If} ${FileExists} "$LOCALAPPDATA\Programs\Common\VST3\${PLUGIN}\*.*"
    StrCpy $R0 "$LOCALAPPDATA\Programs\Common\VST3"
    Call PutPlugin
  ${EndIf}
  SetOutPath "$INSTDIR"
  File "vnd-amps.ico"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${REGKEY}" "DisplayName" "VND AMPS"
  WriteRegStr HKLM "${REGKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${REGKEY}" "Publisher" "Phase3 Audio"
  WriteRegStr HKLM "${REGKEY}" "DisplayIcon" "$INSTDIR\vnd-amps.ico"
  WriteRegStr HKLM "${REGKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${REGKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${REGKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REGKEY}" "NoRepair" 1
SectionEnd

; Presets stay, and so does the copy that Phase3 installed for itself
Section "Uninstall"
  retry:
  ${If} ${FileExists} "$COMMONFILES64\VST3\${PLUGIN}\*.*"
    !insertmacro SetAside "$COMMONFILES64\VST3"
    ${If} $R2 != ""
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(INUSE)" /SD IDCANCEL IDRETRY retry
      SetErrorLevel 2
      Abort
    ${EndIf}
    RMDir /r "$COMMONFILES64\VST3\${PLUGIN}.old"
  ${EndIf}
  Delete "$INSTDIR\vnd-amps.ico"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${REGKEY}"
SectionEnd
