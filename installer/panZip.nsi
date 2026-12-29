Unicode true
RequestExecutionLevel user
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "x64.nsh"
!include "WinVer.nsh"
!include "FileFunc.nsh"
!include "WordFunc.nsh"

!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\panZip.Setup"
!define START_MENU "panZip 安装版"

Name "panZip ${APP_VERSION}"
OutFile "${SETUP_OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\panZip"
InstallDirRegKey HKCU "${UNINSTALL_KEY}" "InstallLocation"
Icon "${PANZIP_REPO}\src\sail.ico"
UninstallIcon "${PANZIP_REPO}\src\sail.ico"
VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey /LANG=2052 "ProductName" "panZip"
VIAddVersionKey /LANG=2052 "FileDescription" "panZip 安装程序"
VIAddVersionKey /LANG=2052 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=2052 "CompanyName" "panZip project"
VIAddVersionKey /LANG=2052 "LegalCopyright" "panZip contributors"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\panZip.exe"
!define MUI_FINISHPAGE_RUN_TEXT "启动 panZip"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"

Function .onInit
  ${IfNot} ${IsNativeAMD64}
  ${OrIfNot} ${AtLeastWin7}
    MessageBox MB_ICONSTOP "此安装包需要 Windows 7 SP1 或更新版本的 x64 Windows。" /SD IDOK
    SetErrorLevel 2
    Abort
  ${EndIf}
  ${If} ${IsWin7}
  ${AndIfNot} ${AtLeastServicePack} 1
    MessageBox MB_ICONSTOP "请先安装 Windows 7 Service Pack 1。" /SD IDOK
    SetErrorLevel 2
    Abort
  ${EndIf}
  SetShellVarContext current
  SetRegView 64
FunctionEnd

; 只检查本安装包登记的目录。应用内更新可以先替换主程序，注册表版本可能尚未同步。
Function CheckInstalledVersion
  ReadRegStr $R0 HKCU "${UNINSTALL_KEY}" "DisplayVersion"
  ${If} $R0 != ""
    ${VersionCompare} "$R0" "${APP_VERSION}" $R1
    StrCmp $R1 1 newer
  ${EndIf}
  ${If} ${FileExists} "$INSTDIR\panZip.exe"
    ${GetFileVersion} "$INSTDIR\panZip.exe" $R0
    ${If} $R0 == ""
      MessageBox MB_ICONSTOP "无法确认已安装程序的版本。为避免覆盖，请检查安装目录后重试。" /SD IDOK
      SetErrorLevel 7
      Abort
    ${EndIf}
    ${VersionCompare} "$R0" "${APP_VERSION}.0" $R1
    StrCmp $R1 1 newer
  ${EndIf}
  Return
newer:
  MessageBox MB_ICONSTOP "已安装的 panZip $R0 高于此安装包 ${APP_VERSION}。请使用相同或更新版本的安装包。" /SD IDOK
  SetErrorLevel 6
  Abort
FunctionEnd

; 安装和卸载都先检查整组文件。OPEN_EXISTING 不截断原件，也不创建缺失的文件。
; 短暂的扫描或快捷方式读取会占用文件，最多等一秒再报出具体路径。
!macro DefineTargetCheck fn access share action code
Function ${fn}
  Pop $3
  StrCpy $4 10
check:
  System::Call 'kernel32::GetFileAttributesW(w r3) i .r5 ?e'
  Pop $6
  ${If} $5 == -1
    ${If} $6 == 2
    ${OrIf} $6 == 3
      Return
    ${EndIf}
  ${Else}
    ; 不写只读文件、目录和重解析点。
    IntOp $6 $5 & 0x411
    ${If} $6 != 0
      Goto blocked
    ${EndIf}
    System::Call 'kernel32::CreateFileW(w r3, i ${access}, i ${share}, p 0, i 3, i 0x200000, p 0) p .r5'
    ${If} $5 != -1
      System::Call 'kernel32::CloseHandle(p r5)'
      Return
    ${EndIf}
  ${EndIf}
  IntCmp $4 0 blocked
  IntOp $4 $4 - 1
  Sleep 100
  Goto check
blocked:
  MessageBox MB_ICONSTOP "文件被占用或权限不足，未开始${action}。请关闭相关程序或检查权限后重试。$\r$\n$3" /SD IDOK
  SetErrorLevel ${code}
  Abort
FunctionEnd
!macroend

; 覆盖需要写入权限和独占访问，卸载只需要能删除。
!insertmacro DefineTargetCheck CheckWriteTarget 0x40000000 0 覆盖 4
!insertmacro DefineTargetCheck un.CheckDeleteTarget 0x10000 7 卸载 5
!macro CheckTargets fn
  Push "$INSTDIR\panZip.exe"
  Call ${fn}
  Push "$INSTDIR\LICENSE"
  Call ${fn}
  Push "$INSTDIR\使用说明.txt"
  Call ${fn}
  Push "$INSTDIR\Uninstall.exe"
  Call ${fn}
  Push "$SMPROGRAMS\${START_MENU}\panZip.lnk"
  Call ${fn}
  Push "$SMPROGRAMS\${START_MENU}\卸载 panZip.lnk"
  Call ${fn}
!macroend

Section "panZip"
  ReadRegStr $0 HKCU "${UNINSTALL_KEY}" "InstallLocation"
  ${If} $0 != ""
  ${AndIf} $0 != $INSTDIR
    MessageBox MB_ICONSTOP "panZip 已安装在 $0。请使用原目录，或卸载后再更换位置。" /SD IDOK
    SetErrorLevel 3
    Abort
  ${EndIf}
  ${If} $0 == ""
    ${If} ${FileExists} "$INSTDIR\panZip.exe"
    ${OrIf} ${FileExists} "$INSTDIR\Uninstall.exe"
    ${OrIf} ${FileExists} "$INSTDIR\LICENSE"
    ${OrIf} ${FileExists} "$INSTDIR\使用说明.txt"
      MessageBox MB_ICONSTOP "此目录已有同名文件，请选择其他安装目录。" /SD IDOK
      SetErrorLevel 3
      Abort
    ${EndIf}
    StrCpy $2 "1"
    ReadRegStr $1 HKCU "Software\Classes\AllFilesystemObjects\shell\FengZip" "ExplorerCommandHandler"
    ${If} $1 != ""
      StrCpy $2 "0"
    ${EndIf}
    ReadRegStr $1 HKCU "Software\Classes\CLSID\{2A103E05-FC47-4BF1-8407-A8FB47D08BC9}\InprocServer32" ""
    ${If} $1 != ""
      StrCpy $2 "0"
    ${EndIf}
  ${Else}
    Call CheckInstalledVersion
    ReadRegStr $2 HKCU "${UNINSTALL_KEY}" "CleanupMenu"
  ${EndIf}

  !insertmacro CheckTargets CheckWriteTarget
  ClearErrors
  SetOutPath "$INSTDIR"
  SetOverwrite on
  File "${PANZIP_REPO}\panZip.exe"
  File "${PANZIP_REPO}\LICENSE"
  File "${PANZIP_REPO}\使用说明.txt"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  IfErrors failed

  CreateDirectory "$SMPROGRAMS\${START_MENU}"
  CreateShortcut "$SMPROGRAMS\${START_MENU}\panZip.lnk" "$INSTDIR\panZip.exe"
  CreateShortcut "$SMPROGRAMS\${START_MENU}\卸载 panZip.lnk" "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "panZip"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "panZip project"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "URLInfoAbout" "https://github.com/javahbp-cpu/panZip"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\panZip.exe,0"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '$\"$INSTDIR\Uninstall.exe$\" /S'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "CleanupMenu" "$2"
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
  IfErrors failed
  Goto done
failed:
  MessageBox MB_ICONSTOP "安装未完成。请关闭 panZip，并确认安装目录可写后重试。" /SD IDOK
  SetErrorLevel 4
  Abort
done:
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  SetRegView 64
  ReadRegStr $2 HKCU "${UNINSTALL_KEY}" "CleanupMenu"
  !insertmacro CheckTargets un.CheckDeleteTarget
  InitPluginsDir
  SetOutPath "$PLUGINSDIR"
  File "${CLEANUP_EXE}"
  ExecWait '$\"$PLUGINSDIR\cleanup.exe$\" $\"$INSTDIR\panZip.exe$\" $\"$2$\"'

  ClearErrors
  Delete "$INSTDIR\panZip.exe"
  IfErrors removeFailed
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\使用说明.txt"
  Delete "$SMPROGRAMS\${START_MENU}\panZip.lnk"
  Delete "$SMPROGRAMS\${START_MENU}\卸载 panZip.lnk"
  IfErrors removeFailed
  Delete "$INSTDIR\Uninstall.exe"
  IfErrors removeFailed
  DeleteRegKey HKCU "${UNINSTALL_KEY}"
  RMDir "$SMPROGRAMS\${START_MENU}"
  RMDir "$INSTDIR"
  Goto removed
removeFailed:
  MessageBox MB_ICONSTOP "卸载未完成。请关闭相关程序并检查权限后重试。" /SD IDOK
  SetErrorLevel 5
  Abort
removed:
SectionEnd
