# Build the Windows NSIS installer: setup.ps1 <ExeFolder> <ProductVersion>
# Example: setup.ps1 release 1.3.21 (setup.bat is a thin cmd wrapper).

param(
  [Parameter(Position = 0)]
  [string]$ExeFolder = '',
  [Parameter(Position = 1)]
  [string]$ProductVersion = ''
)

if ([string]::IsNullOrWhiteSpace($ExeFolder) -or [string]::IsNullOrWhiteSpace($ProductVersion)) {
  throw "Usage: setup.ps1 <ExeFolder> <ProductVersion>`nExample: setup.ps1 release 1.3.21"
}

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

# makensis File/move paths are relative: run from the script dir,
# restoring the caller's directory afterwards.
Push-Location $PSScriptRoot
try {
  $exe = Join-Path $PSScriptRoot "..\..\$ExeFolder\MANARA-Messenger.exe"
  if (-not (Test-Path $exe)) { throw "MANARA-Messenger.exe not found in $exe." }
  $redist = Join-Path $PSScriptRoot "..\..\$ExeFolder\vc_redist.x64.exe"
  if (-not (Test-Path $redist)) { throw "vc_redist.x64.exe not found in $ExeFolder. Run windeployqt from a Visual Studio environment (vcvars) first." }

  # Stamps come from the exe: FileVersion string must match the argument,
  # numeric FileVersionRaw becomes the InstallerVersion.
  $vi = (Get-Item $exe).VersionInfo
  if ([string]::IsNullOrEmpty($vi.FileVersion)) { throw 'Could not read FileVersion from MANARA-Messenger.exe.' }
  if ($vi.FileVersion -ne $ProductVersion) {
    throw "MANARA-Messenger.exe FileVersion '$($vi.FileVersion)' != ProductVersion '$ProductVersion'."
  }
  $installerVersion = "$($vi.FileVersionRaw)"
  if ([string]::IsNullOrEmpty($installerVersion)) { throw 'Could not read FILEVERSION from MANARA-Messenger.exe.' }

  # The installer carries the whole release tree as ONE zip (extracted in the
  # background while the animation plays) plus the animation frames.
  $rel = (Resolve-Path (Join-Path $PSScriptRoot "..\..\$ExeFolder")).Path
  $payload = Join-Path $PSScriptRoot 'package\payload.zip'
  if (Test-Path $payload) { Remove-Item -Force $payload }
  # The build output already carries the product name; an older tree may still hold lmc.exe.
  $stage = Join-Path $env:TEMP ('manara-stage-' + [guid]::NewGuid().ToString('N'))
  Copy-Item -Recurse -Force $rel $stage
  if (Test-Path (Join-Path $stage 'lmc.exe')) { Rename-Item -LiteralPath (Join-Path $stage 'lmc.exe') -NewName 'MANARA-Messenger.exe' }
  & tar.exe -a -c -f $payload --exclude 'vc_redist.x64.exe' -C $stage .
  Remove-Item -Recurse -Force $stage
  if ($LASTEXITCODE -ne 0 -or -not (Test-Path $payload)) { throw "tar failed to create payload.zip (exit $LASTEXITCODE)." }
  Write-Host ("payload.zip: {0:N1} MB" -f ((Get-Item $payload).Length / 1MB))
  $frames = Join-Path $PSScriptRoot 'package\frames'
  if (Test-Path $frames) { Remove-Item -Recurse -Force $frames }
  Expand-Archive -Force -LiteralPath (Join-Path $PSScriptRoot 'package\frames.zip') -DestinationPath $frames
  $frameCount = (Get-ChildItem $frames -Filter 'f*.bmp').Count
  if ($frameCount -ne 47) { throw "Expected 47 animation frames, found $frameCount." }

  $makensis = if ($env:MAKENSIS) { $env:MAKENSIS } else { 'C:\Program Files (x86)\NSIS\makensis.exe' }
  & $makensis "/DExeFolder=$ExeFolder" "/DProductVersion=$ProductVersion" "/DInstallerVersion=$installerVersion" 'setup.nsi'
  if ($LASTEXITCODE -ne 0) {
    # Safety net: the animated installer failed to compile; build the classic one so a release is never blocked.
    Write-Warning "setup.nsi (animated installer) failed with exit code $LASTEXITCODE - building setup-classic.nsi instead."
    & $makensis "/DExeFolder=$ExeFolder" "/DProductVersion=$ProductVersion" "/DInstallerVersion=$installerVersion" 'setup-classic.nsi'
    if ($LASTEXITCODE -ne 0) { throw "makensis failed with exit code $LASTEXITCODE." }
  }

  $installer = "MANARA-Messenger-Setup-$ProductVersion-win64.exe"
  if (-not (Test-Path $installer)) { throw "installer $installer not built." }
  Move-Item -Force $installer (Join-Path '..' $installer)
}
finally {
  Pop-Location
}
