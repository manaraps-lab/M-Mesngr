; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (c) 2010 - 2011 Dilip Radhakrishnan.
; Copyright (c) 2026 LAN Messenger.


Unicode true

;Define the compression to be used (lzma gives best compression)
SetCompressor lzma

;------------------------------------------------------------------------------
;Includes

  !include MUI2.nsh
  !include nsDialogs.nsh
  !include "FileFunc.nsh"

  
;------------------------------------------------------------------------------
;Constants
  
  !define ProductName "MANARA Messenger"
  !define CompanyName "MANARA Messenger"
  !ifndef ProductVersion
    !error "ProductVersion is required (pass /DProductVersion=... via setup.ps1)"
  !endif
  !ifndef InstallerVersion
    !error "InstallerVersion is required (pass /DInstallerVersion=... via setup.ps1)"
  !endif
  !define ProductUrl "https://github.com/manaraps-lab/M-Mesngr"
  !define CompanyRegKey "SOFTWARE\${CompanyName}"
  !define AppRegKey "${CompanyRegKey}\${ProductName}"
  !define UninstKey "SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\${ProductName}"
  !define AppExec "MANARA-Messenger.exe"
  !define Uninstaller "Uninstall-MANARA-Messenger.exe"
  !define CompanyDataDir "$LOCALAPPDATA\${CompanyName}"
  !define AppDataDir "${CompanyDataDir}\${ProductName}"
  !define AppSettingsDir "$APPDATA\${CompanyName}"
  !define StartMenuDir "$SMPROGRAMS\${ProductName}"


;------------------------------------------------------------------------------
;General

  ;Name and file
  Name "${ProductName}"
  BrandingText $BrandText
  OutFile "MANARA-Messenger-Setup-${ProductVersion}-win64.exe"

  ;Default installation folder (64-bit app: $PROGRAMFILES would resolve to x86)
  InstallDir "$PROGRAMFILES64\${ProductName}"

  ;Get installation folder from registry if available
  InstallDirRegKey HKLM "${AppRegKey}" "InstallDir"

  ;Request application privileges for Windows Vista and above
  RequestExecutionLevel admin

  ;Show details in the installation/uninstallation pages by default
  ShowInstDetails show
  ShowUninstDetails show
  
;------------------------------------------------------------------------------
;Interface Settings

  !define MUI_ICON "package\images\setup.ico"
  !define MUI_UNICON "package\images\setup.ico"
  !define MUI_HEADERIMAGE
  !define MUI_HEADERIMAGE_BITMAP "package\images\header-r.bmp"
  !define MUI_HEADERIMAGE_UNBITMAP "package\images\header-r.bmp"
  !define MUI_HEADERIMAGE_RIGHT
  !define MUI_WELCOMEFINISHPAGE_BITMAP "package\images\banner.bmp"
  !define MUI_UNWELCOMEFINISHPAGE_BITMAP "package\images\banner.bmp"
  !define MUI_ABORTWARNING


;------------------------------------------------------------------------------
;Pages

  !define MUI_WELCOMEPAGE_TITLE_3LINES
  !define MUI_WELCOMEPAGE_TITLE "مرحباً بك في ${ProductName}"
  !define MUI_WELCOMEPAGE_TEXT "سيقوم هذا المعالج بتثبيت ${ProductName} على جهازك بخطوات بسيطة.$\r$\n$\r$\nيعمل البرنامج على الشبكة المحلية دون خادم ودون أي إعداد."
  !insertmacro MUI_PAGE_WELCOME
  !insertmacro MUI_PAGE_DIRECTORY
  Page custom AnimPageShow AnimPageLeave
  !insertmacro MUI_PAGE_INSTFILES
  !define MUI_FINISHPAGE_TITLE_3LINES
  !define MUI_FINISHPAGE_RUN "$INSTDIR\${AppExec}"
  !define MUI_PAGE_CUSTOMFUNCTION_SHOW FinishPageShow
  !insertmacro MUI_PAGE_FINISH


  !define MUI_WELCOMEPAGE_TITLE_3LINES
  !define MUI_PAGE_CUSTOMFUNCTION_LEAVE un.WelcomePageLeave
  !insertmacro MUI_UNPAGE_WELCOME
  UninstPage custom un.OptionsPageShow un.OptionsPageLeave
  !insertmacro MUI_UNPAGE_INSTFILES
  !insertmacro MUI_UNPAGE_FINISH


;------------------------------------------------------------------------------
;Languages

  ;Define Uninstall confirmation constant for fetching strings from language file.
  !insertmacro MUI_SET MUI_UNCONFIRMPAGE ""
  !insertmacro MUI_LANGUAGE "Arabic"


;------------------------------------------------------------------------------
;Version Information

  VIProductVersion "${InstallerVersion}"
  VIAddVersionKey /LANG=${LANG_ARABIC} "ProductName" "${ProductName}"
  VIAddVersionKey /LANG=${LANG_ARABIC} "CompanyName" "${CompanyName}"
  VIAddVersionKey /LANG=${LANG_ARABIC} "LegalCopyright" "Copyright (c) 2026 MANARA Messenger. Based on LAN Messenger (GPL-3.0)."
  VIAddVersionKey /LANG=${LANG_ARABIC} "FileDescription" "${ProductName} Installer"
  VIAddVersionKey /LANG=${LANG_ARABIC} "FileVersion" "${ProductVersion}"


;------------------------------------------------------------------------------
;Global variables

  Var DeleteHistory
  Var DeleteSettings
  Var BrandText
  Var SilentMode
  Var ConfigFile
  Var InstallDone
  Var FrameNo
  Var AnimTicks
  Var AnimStage
  Var AnimPage
  Var hFrameCtl
  Var hFrameImg
  Var hProgress
  Var hStatus
  
;------------------------------------------------------------------------------
;Installer Sections

Section

  ;Normal (GUI) installs are done by the animated page (AnimPageShow/AnimTick).
  ;Silent installs never show that page, so they install here, step by step.
  SetAutoClose true
  ${If} $InstallDone != 1
    Call RunSilentInstall
  ${EndIf}

SectionEnd


;------------------------------------------------------------------------------
;Uninstaller Section

Section "Uninstall"

  DetailPrint "Uninstalling ${ProductName}"
  
  ;Delete Start menu shortcuts
  DetailPrint "Removing Start menu shortcuts"
  SetShellVarContext all
  Delete "$DESKTOP\${ProductName}.lnk"
  Delete "${StartMenuDir}\*.*"
  RMDir "${StartMenuDir}"
  SetShellVarContext current
  
  DetailPrint "Removing Windows Firewall rules '${ProductName}'"
  nsExec::ExecToLog 'netsh advfirewall firewall delete rule name="${ProductName}"'
  Pop $0
  DetailPrint "Firewall remove exit code: $0"
  
  ;Remove registry keys
  DetailPrint "Deleting registry entries and keys..."
  DeleteRegKey HKLM "${UninstKey}"
  DeleteRegKey HKLM "${AppRegKey}"
  DeleteRegKey /ifempty HKLM "${CompanyRegKey}"
  
  DetailPrint "Removing files and folders"
  ;Delete settings and history files if selected by user
  ExecWait "$INSTDIR\${AppExec} $DeleteHistory $DeleteSettings /silent /unsync /quit"

  RMDir "$DOCUMENTS\Received Files"
  
  RMDir /r "${AppDataDir}\cache"
  RMDir /r "${AppDataDir}\themes"
  RMDir /r "${AppDataDir}\lang"
  RMDir /r "${AppDataDir}\logs"
  
  RMDir "${AppDataDir}"
  RMDir "${CompanyDataDir}"
  RMDir "${AppSettingsDir}"
  
  ;Delete application files and folder
  Delete "$INSTDIR\${Uninstaller}"
  RMDir /r "$INSTDIR"
  
SectionEnd


;------------------------------------------------------------------------------
;Functions

  Function .onInit
  
    InitPluginsDir
    StrCpy $InstallDone 0
    StrCpy $BrandText "${ProductName} v${ProductVersion} Installer"
    Call IsAlreadyInstalled
    
  FunctionEnd
  
  
  ;Check if the application is already installed. It must be uninstalled first.
  Function IsAlreadyInstalled
    
    ;Get uninstaller path of installed version. if any
    ReadRegStr $R0 HKLM "${UninstKey}" "UninstallString"
    StrCmp $R0 "" NotInstalled
    ;Ask user whether current installation should be removed or not. If not, abort installation
    MessageBox MB_OKCANCEL|MB_ICONEXCLAMATION \
      "${ProductName} has already been installed on your computer.$\n$\n\
      Click OK to remove the previous version and continue this installation or Cancel to quit." \
      /SD IDOK IDOK Uninst
    Abort
    
    Uninst:
    ;Get previous install directory
    ReadRegStr $R1 HKLM "${UninstKey}" "InstallLocation"
    ClearErrors
    StrCpy $SilentMode ""
    ;If silent mode, jump to next line, else jump to line after next
    IfSilent +1 +2
    StrCpy $SilentMode "/S"
    ExecWait "$R0 $SilentMode _?=$R1" $0
    ;Check exit code of uninstaller to see if uninstallation was succesful, else abort installation
    IntCmp $0 0 0 UninstCancelled UninstCancelled
    IfErrors UninstError
    ;Delete uninstaller and install directory of previous version
    Delete "$R0"
    RMDir "$R1"
    goto NotInstalled
    
    UninstError:
    
    UninstCancelled:
    ;Abort setup after showing an error message
    MessageBox MB_OK|MB_ICONSTOP "Uninstallation of the previous version was cancelled.$\n$\nSetup will now exit." /SD IDOK
    Abort
    
    NotInstalled:
    
  FunctionEnd
  
  
  Function un.onInit
  
    StrCpy $BrandText "${ProductName} v${ProductVersion} Uninstaller"
    ;Page callback function will not be called for silent uninstall, so check for App running here
    IfSilent +1 +2
  	Call un.IsAppRunning
    
  FunctionEnd
  
  
  ;Check if the application is currently running. If running ask for user confirmation to close app.
  Function un.IsAppRunning
  
    ;Check if application is running.
    ;Run the application executable with /inst switch. Returns 0 if not running, 1 otherwise.
    ExecWait "$INSTDIR\${AppExec} /inst" $0
    IntCmp $0 0 NotRunning
    
    MessageBox MB_OKCANCEL|MB_ICONQUESTION \
      "${ProductName} must be closed to proceed with the uninstall.$\n$\n\
      Click OK to close ${ProductName} or Cancel to quit." \
      /SD IDOK IDOK CloseApp
    ;Set exit code to 1 (user cancel) and quit setup.
    SetErrorLevel 1
    Quit
    
    CloseApp:
    ExecWait "$INSTDIR\${AppExec} /silent /termwait" $0
    IntCmp $0 0 NotRunning
    MessageBox MB_OK|MB_ICONSTOP \
      "${ProductName} is still running and could not be closed automatically.$\n$\n\
      Please close it manually and run the uninstaller again." \
      /SD IDOK
    SetErrorLevel $0
    Quit
    
    NotRunning:
    
  FunctionEnd
  
  

;------------------------------------------------------------------------------
;Installation steps (shared by the animated page and silent installs)

  ;Unpack the payload (stored, not recompressed) and the VC++ runtime, and write
  ;the script that installs them. Nothing is executed here.
  Function PrepareInstall

    SetOutPath $PLUGINSDIR
    SetCompress off
    File "package\payload.zip"
    File "..\..\${ExeFolder}\vc_redist.x64.exe"
    SetCompress auto

    Delete "$PLUGINSDIR\install.done"
    Delete "$PLUGINSDIR\redist.code"
    Delete "$PLUGINSDIR\extract.code"

    FileOpen $0 "$PLUGINSDIR\install.cmd" w
    FileWrite $0 `@echo off$\r$\n`
    FileWrite $0 `"$PLUGINSDIR\vc_redist.x64.exe" /quiet /norestart$\r$\n`
    FileWrite $0 `>"$PLUGINSDIR\redist.code" echo %ERRORLEVEL%$\r$\n`
    FileWrite $0 `if not exist "$INSTDIR" mkdir "$INSTDIR"$\r$\n`
    FileWrite $0 `tar -xf "$PLUGINSDIR\payload.zip" -C "$INSTDIR"$\r$\n`
    FileWrite $0 `if errorlevel 1 powershell -NoProfile -ExecutionPolicy Bypass -Command "Expand-Archive -Force -LiteralPath '$PLUGINSDIR\payload.zip' -DestinationPath '$INSTDIR'"$\r$\n`
    FileWrite $0 `>"$PLUGINSDIR\extract.code" echo %ERRORLEVEL%$\r$\n`
    FileWrite $0 `>"$PLUGINSDIR\install.done" echo done$\r$\n`
    FileClose $0

  FunctionEnd


  ;Read a one-line status file written by install.cmd into $0 (without line breaks).
  Function ReadCode

    Exch $1
    StrCpy $0 "x"
    ClearErrors
    FileOpen $2 $1 r
    IfErrors readCodeDone
    FileRead $2 $0
    FileClose $2
    StrCpy $3 $0 1 -1
    ${If} $3 == "$\n"
    ${OrIf} $3 == "$\r"
      StrCpy $0 $0 -1
    ${EndIf}
    StrCpy $3 $0 1 -1
    ${If} $3 == "$\n"
    ${OrIf} $3 == "$\r"
      StrCpy $0 $0 -1
    ${EndIf}
    readCodeDone:
    Pop $1

  FunctionEnd


  ;Silent install: run the same script synchronously, then finish.
  Function RunSilentInstall

    Call PrepareInstall
    ExecWait '"$SYSDIR\cmd.exe" /c ""$PLUGINSDIR\install.cmd""'
    Call FinishInstall

  FunctionEnd


  ;Everything that happens after the files are in place.
  Function FinishInstall

    Push "$PLUGINSDIR\redist.code"
    Call ReadCode
    ${If} $0 == "3010"
      SetRebootFlag true
    ${ElseIf} $0 != "0"
    ${AndIf} $0 != "1638"
      MessageBox MB_OK|MB_ICONSTOP "تعذّر تثبيت مكوّنات Visual C++ (الرمز $0).$\n$\nسيتم إغلاق المثبّت." /SD IDOK
      Quit
    ${EndIf}

    Push "$PLUGINSDIR\extract.code"
    Call ReadCode
    ${If} $0 != "0"
      MessageBox MB_OK|MB_ICONSTOP "تعذّر نسخ ملفات البرنامج (الرمز $0).$\n$\nسيتم إغلاق المثبّت." /SD IDOK
      Quit
    ${EndIf}

    SetOutPath $INSTDIR
    File "..\..\src\resources\text\license.txt"

    ;Create directories in user's Application Data folder
    CreateDirectory "${AppDataDir}\cache"
    CreateDirectory "${AppDataDir}\lang"
    CreateDirectory "${AppDataDir}\logs"

    ;Create directory in user's Documents folder storing received files
    CreateDirectory "$DOCUMENTS\Received Files"

    ;Create uninstaller
    WriteUninstaller "$INSTDIR\${Uninstaller}"

    ;Write application information into the registry
    WriteRegStr HKLM "${AppRegKey}" "InstallDir" $INSTDIR
    WriteRegStr HKLM "${AppRegKey}" "Version" "${ProductVersion}"
    WriteRegStr HKLM "${AppRegkey}" "FirstRun" "0"

    StrCpy $ConfigFile ""
    ${GetParameters} $R0
    ${GetOptions} $R0 "/config=" $R1
    IfErrors +2 +1
    StrCpy $ConfigFile "/config=$\"$R1$\""

    ;Write the application path into the startup application group in registry
    ;based on the value in the settings file. Calling application with /sync
    ;switch will handle this.
    ExecWait "$INSTDIR\${AppExec} $ConfigFile /silent /sync /quit"

    ;Write the uninstall keys for Windows
    WriteRegStr HKLM "${UninstKey}" "DisplayName" "${ProductName}"
    WriteRegStr HKLM "${UninstKey}" "UninstallString" "$INSTDIR\${Uninstaller}"
    WriteRegStr HKLM "${UninstKey}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UninstKey}" "DisplayIcon" "$INSTDIR\${AppExec},0"
    WriteRegStr HKLM "${UninstKey}" "DisplayVersion" "${ProductVersion}"
    WriteRegStr HKLM "${UninstKey}" "Publisher" "${CompanyName}"
    WriteRegStr HKLM "${UninstKey}" "URLInfoAbout" "${ProductUrl}"
    WriteRegStr HKLM "${UninstKey}" "URLUpdateInfo" "${ProductUrl}"
    WriteRegDWORD HKLM "${UninstKey}" "NoModify" 1
    WriteRegDWORD HKLM "${UninstKey}" "NoRepair" 1

    ; Inbound allow (all network profiles): ports vary, so match by program, not by port.
    nsExec::ExecToLog 'netsh advfirewall firewall delete rule name="${ProductName}"'
    Pop $0
    nsExec::ExecToLog 'netsh advfirewall firewall add rule name="${ProductName}" dir=in action=allow program="$INSTDIR\${AppExec}" enable=yes profile=any protocol=TCP description="${ProductName} inbound TCP"'
    Pop $0
    nsExec::ExecToLog 'netsh advfirewall firewall add rule name="${ProductName}" dir=in action=allow program="$INSTDIR\${AppExec}" enable=yes profile=any protocol=UDP description="${ProductName} inbound UDP"'
    Pop $0

    ;Create Start menu shortcuts (for all users)
    SetShellVarContext all
    CreateDirectory "${StartMenuDir}"
    CreateShortCut "${StartMenuDir}\${ProductName}.lnk" "$INSTDIR\${AppExec}" "" "$INSTDIR\${AppExec}" \
      0 SW_SHOWNORMAL "" "${ProductName}"
    CreateShortCut "${StartMenuDir}\Uninstall ${ProductName}.lnk" "$INSTDIR\${Uninstaller}" "" "$INSTDIR\${Uninstaller}" \
      0 SW_SHOWNORMAL "" "Uninstall ${ProductName}"
    CreateShortCut "$DESKTOP\${ProductName}.lnk" "$INSTDIR\${AppExec}" "" "$INSTDIR\${AppExec}" \
      0 SW_SHOWNORMAL "" "${ProductName}"
    SetShellVarContext current

    StrCpy $InstallDone 1

  FunctionEnd


;------------------------------------------------------------------------------
;Animated installation page

  !define FrameCount 47

  Function AnimPageShow

    nsDialogs::Create 1018
    Pop $AnimPage
    ${If} $AnimPage == error
      Abort
    ${EndIf}

    !insertmacro MUI_HEADER_TEXT "جارٍ التثبيت" "يرجى الانتظار قليلاً أثناء تثبيت ${ProductName}."

    ;Nothing to click while files are copied
    GetDlgItem $0 $HWNDPARENT 1
    EnableWindow $0 0
    GetDlgItem $0 $HWNDPARENT 2
    EnableWindow $0 0
    GetDlgItem $0 $HWNDPARENT 3
    EnableWindow $0 0

    SetOutPath $PLUGINSDIR
    File "package\frames\*.bmp"

    SetCtlColors $AnimPage "" 0xFFFFFF
    ${NSD_CreateBitmap} 100u 2u 100u 82u ""
    Pop $hFrameCtl
    ${NSD_CreateLabel} 0u 90u 100% 11u "جارٍ نسخ الملفات وتجهيز البرنامج..."
    Pop $hStatus
    SetCtlColors $hStatus 0x4A5675 0xFFFFFF
    ${NSD_AddStyle} $hStatus 0x1
    ${NSD_CreateProgressBar} 50u 108u 200u 7u ""
    Pop $hProgress
    ${NSD_AddStyle} $hProgress 0x8
    SendMessage $hProgress 0x40A 1 40

    StrCpy $FrameNo 1
    StrCpy $AnimTicks 0
    StrCpy $AnimStage 0
    ${NSD_SetImage} $hFrameCtl "$PLUGINSDIR\f01.bmp" $hFrameImg

    GetFunctionAddress $0 AnimTick
    nsDialogs::CreateTimer $0 100
    nsDialogs::Show

  FunctionEnd


  Function AnimTick

    IntOp $AnimTicks $AnimTicks + 1
    IntOp $FrameNo $FrameNo + 1
    ${If} $FrameNo > ${FrameCount}
      StrCpy $FrameNo 1
    ${EndIf}
    IntFmt $0 "%02d" $FrameNo
    ${NSD_FreeImage} $hFrameImg
    ${NSD_SetImage} $hFrameCtl "$PLUGINSDIR\f$0.bmp" $hFrameImg

    ${If} $AnimStage == 0
      ;First tick: the page is on screen, start the real work in the background.
      StrCpy $AnimStage 1
      Call PrepareInstall
      ExecShell "open" "$PLUGINSDIR\install.cmd" "" SW_HIDE
      Return
    ${EndIf}

    ${If} $AnimStage == 1
      ${If} ${FileExists} "$PLUGINSDIR\install.done"
        StrCpy $AnimStage 2
      ${ElseIf} $AnimTicks > 6000
        StrCpy $AnimStage 2
      ${EndIf}
      ${If} $AnimStage == 2
        GetFunctionAddress $0 AnimTick
        nsDialogs::KillTimer $0
        ${NSD_SetText} $hStatus "إنهاء التثبيت..."
        Call FinishInstall
        GetDlgItem $0 $HWNDPARENT 1
        EnableWindow $0 1
        SendMessage $HWNDPARENT 0x408 1 0
      ${EndIf}
    ${EndIf}

  FunctionEnd


  Function AnimPageLeave

    GetDlgItem $0 $HWNDPARENT 1
    EnableWindow $0 1
    GetDlgItem $0 $HWNDPARENT 2
    EnableWindow $0 1

  FunctionEnd


;------------------------------------------------------------------------------
;Custom Page Functions
  
  ;Interface variables
  Var OptionsPage
  Var OptionsPage.DirectoryText
  Var OptionsPage.Directory
  Var OptionsPage.DeleteHistory
  Var OptionsPage.DeleteHistory_State
  Var OptionsPage.DeleteSettings
  Var OptionsPage.DeleteSettings_State
  Var OptionsPage.Text
  Var FinishPage.FinishText
  
  
  ;Function called when installation finish page is shown
  Function FinishPageShow
  
    IntCmp $R8 0 NotAborted
    ${NSD_SetText} $mui.FinishPage.Title "${ProductName} was not installed"
    ${NSD_SetText} $mui.FinishPage.Text "The wizard was interrupted before ${ProductName} could be completely installed.$\n$\n\
        Your system has not been modified. To install this program at a later time, please run the installation again."
        
    SendMessage $mui.FinishPage.Run ${BM_SETCHECK} ${BST_UNCHECKED} 0
    ShowWindow $mui.FinishPage.Run ${SW_HIDE}
    
    ${NSD_CreateLabel} 120u 120u 195u 10u "Click Finish to close this wizard."
    Pop $FinishPage.FinishText
    SetCtlColors $FinishPage.FinishText "" "${MUI_BGCOLOR}"
    
    SetErrorLevel 1
    
    NotAborted:
    
  FunctionEnd
  
  
  ;Function called when user clicks Next on uninstall welcome page
  Function un.WelcomePageLeave
    
    Call un.IsAppRunning

  FunctionEnd  
  
  
  ;Displays a custom uninstallation confirm page.
  ;Checkboxes are shown giving the user the option to delete history and preferences when uninstalling.
  Function un.OptionsPageShow
    
    nsDialogs::Create 1018
    Pop $OptionsPage
    GetFunctionAddress $0 un.OptionsPageLeave
    nsDialogs::OnBack $0
    
    ${If} $OptionsPage == error
      Abort
    ${EndIf}
    
    ;Set header text and sub text
    !insertmacro MUI_HEADER_TEXT_PAGE $(MUI_UNTEXT_CONFIRM_TITLE) $(MUI_UNTEXT_CONFIRM_SUBTITLE)
    
    ;Add controls to the page
    ${NSD_CreateLabel} 0 0 100% 12u "${ProductName} will be uninstalled from the following location:"
    Pop $OptionsPage.DirectoryText
    
    ${NSD_CreateText} 0 13u 100% 12u "$INSTDIR"
    Pop $OptionsPage.Directory
    SendMessage $OptionsPage.Directory ${EM_SETREADONLY} 1 0
    
    ${NSD_CreateCheckBox} 0 40u 100% 10u "Delete history"
    Pop $OptionsPage.DeleteHistory
    ;Set checked state based on previous user input
    ${NSD_SetState} $OptionsPage.DeleteHistory $OptionsPage.DeleteHistory_State
    
    ${NSD_CreateCheckBox} 0 55u 100% 10u "Delete preferences"
    Pop $OptionsPage.DeleteSettings
    ;Set checked state based on previous user input
    ${NSD_SetState} $OptionsPage.DeleteSettings $OptionsPage.DeleteSettings_State
    
    ${NSD_CreateLabel} 0 -13u 100% 12u "Click Uninstall to continue."
    Pop $OptionsPage.Text
    
    nsDialogs::Show

  FunctionEnd

  
  ;Remembers the state of checkboxes when user navigates backward or forward from the page
  Function un.OptionsPageLeave

    ${NSD_GetState} $OptionsPage.DeleteHistory $OptionsPage.DeleteHistory_State
    ${If} $OptionsPage.DeleteHistory_State == ${BST_CHECKED}
      StrCpy $DeleteHistory "/nohistory /nofilehistory"
    ${Else}
      StrCpy $DeleteHistory ""
    ${EndIf}
    
    ${NSD_GetState} $OptionsPage.DeleteSettings $OptionsPage.DeleteSettings_State
    ${If} $OptionsPage.DeleteSettings_State == ${BST_CHECKED}
      StrCpy $DeleteSettings "/noconfig"
    ${Else}
      StrCpy $DeleteSettings ""
    ${EndIf}

  FunctionEnd