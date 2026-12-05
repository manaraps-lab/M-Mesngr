; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (c) 2026 LAN Messenger.
; One-file carrier for the MANARA Setup wizard: unpacks the release tree plus MANARA-Setup.exe into a temp
; folder, runs the wizard from there, and removes the temp folder when the wizard ends. It shows no UI of its
; own; everything the user sees is the Qt wizard.
;   makensis /DTREE=<folder with MANARA-Setup.exe and the release tree> /DOUTFILE=<out.exe> wrapper.nsi

Unicode true
SetCompressor /SOLID lzma

!ifndef TREE
  !error "TREE is required"
!endif
!ifndef OUTFILE
  !error "OUTFILE is required"
!endif

Icon "package\images\setup.ico"
Name "MANARA Messenger Setup"
OutFile "${OUTFILE}"
RequestExecutionLevel admin
SilentInstall silent
ShowInstDetails nevershow
AutoCloseWindow true

Section
  InitPluginsDir
  SetOutPath "$PLUGINSDIR\pkg"
  File /r "${TREE}\*.*"
  ExecWait '"$PLUGINSDIR\pkg\MANARA-Setup.exe"'
SectionEnd
