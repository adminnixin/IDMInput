Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "WinVer.nsh"
!define VERSION "0.1.2-alpha"
!define PRODUCT "IDM 中英学习输入法"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\IDMInput"
Name "${PRODUCT} ${VERSION}"
OutFile "..\release\IDMInput-${VERSION}-Setup.exe"
InstallDir "$PROGRAMFILES64\IDMInput\${VERSION}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
ManifestDPIAware true
VIProductVersion "0.1.2.0"
VIAddVersionKey /LANG=2052 "ProductName" "${PRODUCT}"
VIAddVersionKey /LANG=2052 "FileDescription" "IDM TSF 系统输入法 Alpha 安装器"
VIAddVersionKey /LANG=2052 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=2052 "LegalCopyright" "IDM Project"
Icon "..\native\idm.ico"
UninstallIcon "..\native\idm.ico"
Var PreviousDir
Var CurrentDir
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "安装 IDM 中英学习输入法"
!define MUI_WELCOMEPAGE_TEXT "安装原生 Windows TSF 输入法（x64 与 x86）。$\r$\n$\r$\n安装需要管理员确认。安装后请从开始菜单打开“IDM 输入法 · 启用与使用”，为当前用户启用，再按 Win+Space 选择 IDM。$\r$\n$\r$\n本版为未签名 Alpha。英文上屏仅限少量演示义项，兼容性和人工语义审校尚未完成。$\r$\n$\r$\n默认不保存输入、不联网，不更改默认输入法。"
!define MUI_FINISHPAGE_TITLE "IDM 组件已安装"
!define MUI_FINISHPAGE_TEXT "下一步：关闭本安装器，从开始菜单打开“IDM 输入法 · 启用与使用”。$\r$\n$\r$\n点击“为当前用户启用”，然后用 Win+Space 选择 IDM。未出现时请注销后重新登录。$\r$\n$\r$\n启用向导请用普通用户身份打开，避免启用到 UAC 使用的另一个管理员账户。"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\docs\发行说明.txt"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "本安装包用于 Windows x64。ARM64 和 32 位系统不在本版支持范围。"
    Abort
  ${EndIf}
  System::Alloc 48
  Pop $0
  System::Call 'kernel32::GetNativeSystemInfo(p r0)'
  System::Call '*$0(&i2 .r1)'
  System::Free $0
  ${If} $1 != 9
    MessageBox MB_ICONSTOP "本安装包仅用于 AMD64/x64 Windows，ARM64 暂未支持。"
    Abort
  ${EndIf}
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "需要 Windows 10/11 x64；本版主要以 Windows 11 为目标。"
    Abort
  ${EndIf}
  SetRegView 64
  SetShellVarContext all
  ReadRegStr $PreviousDir HKLM "${UNINSTALL_KEY}" "InstallLocation"
FunctionEnd

Section "IDM TSF 输入组件" Main
  StrCpy $INSTDIR "$PROGRAMFILES64\IDMInput\${VERSION}"
  StrCpy $CurrentDir $INSTDIR
  SetOutPath "$INSTDIR\x64"
  SetOverwrite off
  File "..\build\x64\IDMInput.dll"
  File "..\build\x64\IDMControl.exe"
  SetOutPath "$INSTDIR\x86"
  File "..\build\x86\IDMInput.dll"
  File "..\build\x86\IDMControl.exe"
  SetOverwrite on
  SetOutPath "$INSTDIR\licenses"
  File "..\LICENSE.txt"
  File "..\data\CC-BY-SA-4.0.txt"
  File "..\data\JIEBA-LICENSE.txt"
  SetOutPath "$INSTDIR"
  File "..\docs\使用指南.md"
  File "..\docs\验收与限制.md"
  File "..\docs\第三方声明.md"
  File "..\data\manifest.json"
  ClearErrors
  ExecWait '"$INSTDIR\x64\IDMControl.exe" --register "$INSTDIR\x64\IDMInput.dll"' $0
  ${If} ${Errors}
    Goto Rollback
  ${EndIf}
  ${If} $0 != 0
    Goto Rollback
  ${EndIf}
  ClearErrors
  ExecWait '"$INSTDIR\x86\IDMControl.exe" --register "$INSTDIR\x86\IDMInput.dll"' $0
  ${If} ${Errors}
    Goto Rollback
  ${EndIf}
  ${If} $0 != 0
    Goto Rollback
  ${EndIf}
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "${PRODUCT} (Alpha)"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "IDM Project"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
  WriteRegStr HKLM "${UNINSTALL_KEY}" "QuietUninstallString" '$\"$INSTDIR\Uninstall.exe$\" /S'
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\x64\IDMControl.exe"
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
  CreateDirectory "$SMPROGRAMS\IDM 输入法"
  CreateShortcut "$SMPROGRAMS\IDM 输入法\IDM 输入法 · 启用与使用.lnk" "$INSTDIR\x64\IDMControl.exe"
  CreateShortcut "$SMPROGRAMS\IDM 输入法\卸载 IDM 输入法.lnk" "$INSTDIR\Uninstall.exe"
  Goto Complete
Rollback:
  DetailPrint "注册失败，撤销本次输入组件注册。"
  ExecWait '"$INSTDIR\x86\IDMControl.exe" --unregister "$INSTDIR\x86\IDMInput.dll"'
  ExecWait '"$INSTDIR\x64\IDMControl.exe" --unregister "$INSTDIR\x64\IDMInput.dll"'
  ${If} $PreviousDir != ""
    ExecWait '"$PreviousDir\x64\IDMControl.exe" --register "$PreviousDir\x64\IDMInput.dll"'
    ExecWait '"$PreviousDir\x86\IDMControl.exe" --register "$PreviousDir\x86\IDMInput.dll"'
  ${EndIf}
  ; All removal targets are the exact installer-owned version directory.
  ${If} $PreviousDir != $INSTDIR
    Delete "$INSTDIR\x64\IDMInput.dll"
    Delete "$INSTDIR\x64\IDMControl.exe"
    Delete "$INSTDIR\x86\IDMInput.dll"
    Delete "$INSTDIR\x86\IDMControl.exe"
    RMDir "$INSTDIR\x64"
    RMDir "$INSTDIR\x86"
    Delete "$INSTDIR\licenses\CC-BY-SA-4.0.txt"
    Delete "$INSTDIR\licenses\JIEBA-LICENSE.txt"
    Delete "$INSTDIR\licenses\LICENSE.txt"
    RMDir "$INSTDIR\licenses"
    Delete "$INSTDIR\使用指南.md"
    Delete "$INSTDIR\验收与限制.md"
    Delete "$INSTDIR\第三方声明.md"
    Delete "$INSTDIR\manifest.json"
    RMDir "$INSTDIR"
  ${EndIf}
  SetErrorLevel 1
  MessageBox MB_ICONSTOP "输入法注册失败，已尝试回滚。没有更改默认输入法。请保留安装日志以便诊断。"
  Abort
Complete:
SectionEnd

Section "Uninstall"
  SetRegView 64
  SetShellVarContext all
  ExecWait '"$INSTDIR\x64\IDMControl.exe" --unregister "$INSTDIR\x64\IDMInput.dll"' $0
  ${If} $0 != 0
    MessageBox MB_ICONSTOP "x64 输入服务反注册失败，程序文件暂时保留。请关闭使用 IDM 的应用或注销后重试。"
    SetErrorLevel 1
    Abort
  ${EndIf}
  ExecWait '"$INSTDIR\x86\IDMControl.exe" --unregister "$INSTDIR\x86\IDMInput.dll"' $0
  ${If} $0 != 0
    ExecWait '"$INSTDIR\x64\IDMControl.exe" --register "$INSTDIR\x64\IDMInput.dll"'
    MessageBox MB_ICONSTOP "x86 输入服务反注册失败，已尝试恢复 x64 注册。请注销后重试卸载。"
    SetErrorLevel 1
    Abort
  ${EndIf}
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  Delete "$SMPROGRAMS\IDM 输入法\IDM 输入法 · 启用与使用.lnk"
  Delete "$SMPROGRAMS\IDM 输入法\卸载 IDM 输入法.lnk"
  RMDir "$SMPROGRAMS\IDM 输入法"
  Delete /REBOOTOK "$INSTDIR\x64\IDMInput.dll"
  Delete /REBOOTOK "$INSTDIR\x64\IDMControl.exe"
  Delete /REBOOTOK "$INSTDIR\x86\IDMInput.dll"
  Delete /REBOOTOK "$INSTDIR\x86\IDMControl.exe"
  RMDir /REBOOTOK "$INSTDIR\x64"
  RMDir /REBOOTOK "$INSTDIR\x86"
  Delete "$INSTDIR\licenses\CC-BY-SA-4.0.txt"
  Delete "$INSTDIR\licenses\JIEBA-LICENSE.txt"
  Delete "$INSTDIR\licenses\LICENSE.txt"
  RMDir "$INSTDIR\licenses"
  Delete "$INSTDIR\使用指南.md"
  Delete "$INSTDIR\验收与限制.md"
  Delete "$INSTDIR\第三方声明.md"
  Delete "$INSTDIR\manifest.json"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe"
  RMDir /REBOOTOK "$INSTDIR"
  ; No deletion of AppData, legacy applications, or other input methods.
SectionEnd
