Unicode true
RequestExecutionLevel user
Name "DevRunnerc"
OutFile "${DESTINO}"
InstallDir "$LOCALAPPDATA\Programs\DevRunnerc"
Icon "..\assets\icon.ico"
UninstallIcon "..\assets\icon.ico"
SetCompressor /SOLID lzma
BrandingText "DevRunnerc ${VERSAO}"
VIProductVersion "${VERSAO}.0"
VIAddVersionKey "ProductName" "DevRunnerc"
VIAddVersionKey "FileDescription" "Instalador do DevRunnerc"
VIAddVersionKey "FileVersion" "${VERSAO}"
VIAddVersionKey "LegalCopyright" "DevRunnerc"

!include "MUI2.nsh"
!define CHAVE "Software\Microsoft\Windows\CurrentVersion\Uninstall\DevRunnerc"
!define MUI_FINISHPAGE_RUN "$INSTDIR\bin\DevRunnerc.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "PortugueseBR"

!macro exigirFechado
    SetShellVarContext current
    conferir:
    IfFileExists "$APPDATA\DevRunner-C\app.lock" 0 pronto
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Feche o DevRunnerc e clique em Repetir. Se ele já estiver fechado, abra e feche o aplicativo para liberar o bloqueio." /SD IDCANCEL IDRETRY conferir
    Abort
    pronto:
!macroend

Section "DevRunnerc"
    !insertmacro exigirFechado
    SetOutPath "$INSTDIR"
    File /r "${PASTA}\*"
    WriteUninstaller "$INSTDIR\Desinstalar.exe"
    CreateShortcut "$SMPROGRAMS\DevRunnerc.lnk" "$INSTDIR\bin\DevRunnerc.exe"
    CreateShortcut "$DESKTOP\DevRunnerc.lnk" "$INSTDIR\bin\DevRunnerc.exe"
    WriteRegStr HKCU "${CHAVE}" "DisplayName" "DevRunnerc"
    WriteRegStr HKCU "${CHAVE}" "DisplayVersion" "${VERSAO}"
    WriteRegStr HKCU "${CHAVE}" "DisplayIcon" "$INSTDIR\bin\DevRunnerc.exe"
    WriteRegStr HKCU "${CHAVE}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${CHAVE}" "UninstallString" '"$INSTDIR\Desinstalar.exe"'
    WriteRegDWORD HKCU "${CHAVE}" "NoModify" 1
    WriteRegDWORD HKCU "${CHAVE}" "NoRepair" 1
    WriteRegStr HKCU "Software\DevRunnerc" "Instalacao" "$INSTDIR\bin\DevRunnerc.exe"
SectionEnd

Section "Uninstall"
    !insertmacro exigirFechado
    Delete "$SMPROGRAMS\DevRunnerc.lnk"
    Delete "$DESKTOP\DevRunnerc.lnk"
    !include "${PASTA}.nsh"
    Delete "$INSTDIR\Desinstalar.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${CHAVE}"
    DeleteRegValue HKCU "Software\DevRunnerc" "Instalacao"
    DeleteRegKey /ifempty HKCU "Software\DevRunnerc"
SectionEnd
