Target amd64-unicode
RequestExecutionLevel user
SetCompressor /SOLID lzma
!include nsDialogs.nsh
!include LogicLib.nsh
!ifndef OUT
!define OUT "..\build\win64\out"
!endif
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\BeatVernier"
!define VST "$LOCALAPPDATA\Programs\Common\VST3\BeatVernier.vst3\Contents\x86_64-win"
Name "BeatVernier"
Caption "BeatVernier 1.1 Setup"
BrandingText "BeatVernier 1.1"
Icon bunny.ico
UninstallIcon bunny.ico
VIProductVersion "1.1.0.0"
VIAddVersionKey "ProductName" "BeatVernier"
VIAddVersionKey "FileDescription" "BeatVernier Setup"
VIAddVersionKey "FileVersion" "1.1"
VIAddVersionKey "ProductVersion" "1.1"
VIAddVersionKey "LegalCopyright" "BeatVernier contributors"
OutFile "${OUT}\BeatVernier-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\BeatVernier"
AutoCloseWindow true
ShowInstDetails nevershow
UninstallText "BeatVernier를 제거할까요? 연습 기록은 유지됩니다.$\r$\nRemove BeatVernier? Your session logs will be kept."
UninstallButtonText "제거 / Remove"
Page custom Setup Save
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Var app
Var vst
Var link
Var head
Var langBtn
Var english
Var wantApp
Var wantVst
Var wantLink
Var bmp

Function .onInit
  StrCpy $wantApp 1
  StrCpy $wantVst 1
  StrCpy $wantLink 1
  StrCpy $english 0
FunctionEnd

Function Setup
  nsDialogs::Create 1018
  Pop $0
  SetCtlColors $0 0xf4f6f9 0x15171c
  InitPluginsDir
  File /oname=$PLUGINSDIR\bunny.bmp "bunny.bmp"
  ${NSD_CreateBitmap} 6u 2u 54u 48u ""
  Pop $1
  ${NSD_SetStretchedBitmap} $1 "$PLUGINSDIR\bunny.bmp" $bmp
  ${NSD_CreateLabel} 65u 9u 130u 23u "BeatVernier"
  Pop $1
  SetCtlColors $1 0xf4f6f9 0x15171c
  CreateFont $2 "Segoe UI" 17 700
  SendMessage $1 ${WM_SETFONT} $2 1
  ${NSD_CreateLabel} 67u 33u 151u 13u "VERSION 1.1    /    x64"
  Pop $1
  SetCtlColors $1 0x4ad89d 0x15171c
  ${NSD_CreateButton} 199u 14u 60u 18u ""
  Pop $langBtn
  ${NSD_OnClick} $langBtn Toggle
  ${NSD_CreateLabel} 18u 55u 270u 13u ""
  Pop $head
  SetCtlColors $head 0x4ad89d 0x15171c
  ${NSD_CreateCheckbox} 18u 72u 240u 15u ""
  Pop $app
  ${NSD_CreateCheckbox} 18u 93u 240u 15u ""
  Pop $vst
  ${NSD_CreateCheckbox} 18u 114u 240u 15u ""
  Pop $link
  SetCtlColors $app 0xf4f6f9 0x15171c
  SetCtlColors $vst 0xf4f6f9 0x15171c
  SetCtlColors $link 0xf4f6f9 0x15171c
  ${NSD_Check} $app
  ${NSD_Check} $vst
  ${NSD_Check} $link
  ${NSD_OnClick} $app Changed
  ${NSD_OnClick} $vst Changed
  CreateFont $2 "Malgun Gothic" 9 400
  GetDlgItem $0 $HWNDPARENT 1
  GetDlgItem $1 $HWNDPARENT 2
  SendMessage $head ${WM_SETFONT} $2 1
  SendMessage $app ${WM_SETFONT} $2 1
  SendMessage $vst ${WM_SETFONT} $2 1
  SendMessage $link ${WM_SETFONT} $2 1
  SendMessage $langBtn ${WM_SETFONT} $2 1
  SendMessage $0 ${WM_SETFONT} $2 1
  SendMessage $1 ${WM_SETFONT} $2 1
  Call Translate
  nsDialogs::Show
  ${NSD_FreeBitmap} $bmp
FunctionEnd

Function Toggle
  Pop $0
  IntOp $english $english ^ 1
  Call Translate
FunctionEnd

Function Translate
  GetDlgItem $0 $HWNDPARENT 1
  GetDlgItem $1 $HWNDPARENT 2
  ${If} $english = 0
    ${NSD_SetText} $langBtn "English"
    ${NSD_SetText} $head "설치할 구성 요소"
    ${NSD_SetText} $app "BeatVernier 독립 실행 앱"
    ${NSD_SetText} $vst "VST3 플러그인 (DAW용)"
    ${NSD_SetText} $link "바탕화면에 아이콘 만들기"
    ${NSD_SetText} $0 "설치"
    ${NSD_SetText} $1 "취소"
  ${Else}
    ${NSD_SetText} $langBtn "한국어"
    ${NSD_SetText} $head "Choose components"
    ${NSD_SetText} $app "BeatVernier standalone app"
    ${NSD_SetText} $vst "VST3 plug-in for DAWs"
    ${NSD_SetText} $link "Create a desktop shortcut"
    ${NSD_SetText} $0 "Install"
    ${NSD_SetText} $1 "Cancel"
  ${EndIf}
FunctionEnd

Function Changed
  Pop $0
  ${NSD_GetState} $app $wantApp
  ${NSD_GetState} $vst $wantVst
  EnableWindow $link $wantApp
  ${If} $wantApp = 0
    ${NSD_Uncheck} $link
  ${EndIf}
  IntOp $0 $wantApp | $wantVst
  GetDlgItem $1 $HWNDPARENT 1
  EnableWindow $1 $0
FunctionEnd

Function Save
  ${NSD_GetState} $link $wantLink
FunctionEnd

Section
  SetOutPath "$INSTDIR"
  ${If} $wantVst = 1
    SetOutPath "${VST}"
    ReadRegDWORD $0 HKCU "${KEY}" "VST3"
    ${If} $0 != 1
    ${AndIf} ${FileExists} "$OUTDIR\BeatVernier.vst3"
      ClearErrors
      Rename "$OUTDIR\BeatVernier.vst3" "$OUTDIR\BeatVernier.pre-setup"
      IfErrors 0 +2
      Abort "DAW를 종료하고 다시 시도하세요. / Close your DAW and retry."
    ${EndIf}
    File "${OUT}\BeatVernier.vst3\Contents\x86_64-win\BeatVernier.vst3"
    WriteRegDWORD HKCU "${KEY}" "VST3" 1
  ${EndIf}
  SetOutPath "$INSTDIR"
  ${If} $wantApp = 1
    File "${OUT}\BeatVernier.exe"
    CreateShortcut "$SMPROGRAMS\BeatVernier.lnk" "$INSTDIR\BeatVernier.exe"
    WriteRegDWORD HKCU "${KEY}" "App" 1
    ${If} $wantLink = 1
      CreateShortcut "$DESKTOP\BeatVernier.lnk" "$INSTDIR\BeatVernier.exe"
      WriteRegDWORD HKCU "${KEY}" "Shortcut" 1
    ${EndIf}
  ${EndIf}
  File "..\tools\trends.html"
  SetOutPath "$INSTDIR\licenses"
  File "${OUT}\licenses\*.txt"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "BeatVernier"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "1.1"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  ReadRegDWORD $0 HKCU "${KEY}" "App"
  ${If} $0 = 1
    Delete "$SMPROGRAMS\BeatVernier.lnk"
    Delete "$INSTDIR\BeatVernier.exe"
  ${EndIf}
  ReadRegDWORD $0 HKCU "${KEY}" "Shortcut"
  ${If} $0 = 1
    Delete "$DESKTOP\BeatVernier.lnk"
  ${EndIf}
  ReadRegDWORD $0 HKCU "${KEY}" "VST3"
  ${If} $0 = 1
    Delete "${VST}\BeatVernier.vst3"
    Rename "${VST}\BeatVernier.pre-setup" "${VST}\BeatVernier.vst3"
    RMDir "${VST}"
    RMDir "$LOCALAPPDATA\Programs\Common\VST3\BeatVernier.vst3\Contents"
    RMDir "$LOCALAPPDATA\Programs\Common\VST3\BeatVernier.vst3"
  ${EndIf}
  Delete "$INSTDIR\licenses\Apache-2.0.txt"
  Delete "$INSTDIR\licenses\BeatVernier.txt"
  Delete "$INSTDIR\licenses\Hangul-OFL.txt"
  Delete "$INSTDIR\licenses\GCC.txt"
  Delete "$INSTDIR\licenses\MinGW-w64.txt"
  Delete "$INSTDIR\licenses\VST3-interfaces.txt"
  RMDir "$INSTDIR\licenses"
  Delete "$INSTDIR\trends.html"
  Delete "$INSTDIR\Uninstall.exe"
  DeleteRegKey HKCU "${KEY}"
  RMDir "$INSTDIR"
SectionEnd
