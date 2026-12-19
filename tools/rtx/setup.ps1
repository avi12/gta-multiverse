# Makes a San Andreas copy run under RTX Remix, or refreshes one:
#   setup.ps1 -Target <copy> [-Source <game>] [-Remix <dir>] [-Preset x86-test]
# -Source copies the game into a new -Target; -Remix copies an extracted Remix
# runtime into it (neither is downloaded or kept in this repository). The plugins
# must already be built (tools\build.cmd <preset>). A running copy takes the new
# options, lights and live DLL at once; the loader and *.conf at its next start.
param(
  [Parameter(Mandatory)][string]$Target,
  [string]$Source,
  [string]$Remix,
  [ValidateSet('x86-release', 'x86-test')][string]$Preset = 'x86-release'
)
$ErrorActionPreference = 'Stop'
$repository = Resolve-Path "$PSScriptRoot\..\.."

if ($Source -and -not (Test-Path "$Target\gta_sa.exe")) {
  robocopy $Source $Target /E /NFL /NDL /NJH /NJS | Out-Null
  if ($LASTEXITCODE -ge 8) { throw "robocopy failed: $LASTEXITCODE" }
}
if (-not (Test-Path "$Target\gta_sa.exe")) { throw "No gta_sa.exe in $Target" }
if ($Remix) { Copy-Item "$Remix\*" $Target -Recurse -Force }
if (-not (Test-Path "$Target\.trex")) { throw "No Remix runtime in $Target (pass -Remix)" }

# The Remix API, which the live DLL drives, is off unless both sides allow it.
foreach ($file in "$Target\bridge.conf", "$Target\.trex\bridge.conf") {
  $lines = @(if (Test-Path $file) { Get-Content $file })
  if ($lines -notcontains 'exposeRemixApi = True') {
    $lines = @($lines -notmatch '^\s*exposeRemixApi\s*=') + 'exposeRemixApi = True'
    Set-Content $file $lines
  }
}
Copy-Item "$PSScriptRoot\config\rtx.conf" $Target -Force
New-Item -ItemType Directory -Force "$Target\scripts\multiverse" | Out-Null
Copy-Item "$PSScriptRoot\config\multiverse_rtx.ini" "$Target\scripts" -Force

$cmake = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\18\BuildTools" +
  '\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake --install "$repository\build\$Preset" --prefix $Target --component rtx
if ($LASTEXITCODE) { throw 'install of the live DLL failed' }
# A running game holds the loader; it only changes with a restart anyway.
$loader = "$repository\build\$Preset\multiverse_rtx.asi"
$installed = "$Target\scripts\multiverse_rtx.asi"
if (-not (Test-Path $installed) -or
  (Get-FileHash $loader).Hash -ne (Get-FileHash $installed).Hash) {
  & $cmake --install "$repository\build\$Preset" --prefix $Target --component rtx-loader
  if ($LASTEXITCODE) {
    Write-Warning 'The running copy holds multiverse_rtx.asi: rerun once it is closed.'
  }
}
