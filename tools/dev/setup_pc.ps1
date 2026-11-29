# SPDX-License-Identifier: MIT
# DualMesh - prepares a new Windows PC for development (the same setup as the old PC).
#
# Run in PowerShell (not as administrator; winget asks for permission itself where needed):
#   powershell -ExecutionPolicy Bypass -File setup_pc.ps1            # repo in Documents\Claude, tools in C:\Claude\tools
#   powershell -ExecutionPolicy Bypass -File setup_pc.ps1 -Root D:\Claude -Tools D:\Claude\tools
#
# Installs: Git, Python 3.11, CMake, Ninja, WinLibs GCC (latest, 16.2 in Nov 2026; with clang/gdb), Node.js LTS
# (the bug report page's test), GitHub CLI, PlatformIO 6.2.0 in <Tools>\platformio, Python venvs for
# MQTT tests, the Meshtastic/MeshCore CLI and the font generators, and MQTT helper scripts in
# <Tools>\mqtt. Clones the repo to <Root>\dualmesh if it does not exist, builds the firmware
# (fetches the ESP32 toolchain) and runs the host tests. Can be run again without harm.
param(
  [string]$Root = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Claude'),
  # The tools are kept separately: a short path outside OneDrive (22 Nov 2026). With Arduino-ESP32
  # 2.0.14 GCC gets several hundred -I paths with the PlatformIO folder in front; a long path breaks
  # Windows' limit of 32 767 characters ("CreateProcess: No such file or directory").
  [string]$Tools = 'C:\Claude\tools',
  [string]$Repo = 'https://github.com/geekgarage/dualmesh.git'
)
$ErrorActionPreference = 'Stop'
# PlatformIO does not like spaces or non-ASCII characters in the path.
if ($Tools -match '[^\x21-\x7E]' -or $Tools.Length -gt 30) {
  Write-Warning "The tools path '$Tools' is too long (> 30 characters) or has spaces/special characters. Use -Tools with another path."
  exit 1
}
if ($Root -match '[^\x21-\x7E]') {
  Write-Warning "The path '$Root' contains spaces or special characters that PlatformIO does not like. Use -Root with another path."
  exit 1
}
# If the tools are in OneDrive, several GB and thousands of files are synced.
if ($env:OneDrive -and $Tools.StartsWith($env:OneDrive, [StringComparison]::OrdinalIgnoreCase)) {
  Write-Warning "The tools would be in OneDrive ($Tools): the ESP32 tools (several GB) get synced."
  if ((Read-Host 'Continue anyway? (y/n)') -ne 'y') { exit 1 }
}
Write-Host "Project in $Root, tools in $Tools"
$Proj = Join-Path $Root 'dualmesh'
New-Item -ItemType Directory -Force $Root, $Tools | Out-Null
New-Item -ItemType Directory -Force $Tools | Out-Null

function Step($t) { Write-Host "`n=== $t" -ForegroundColor Cyan }
function RefreshPath {
  $m = [Environment]::GetEnvironmentVariable('Path', 'Machine')
  $u = [Environment]::GetEnvironmentVariable('Path', 'User')
  $env:Path = "$m;$u"
}
function WingetInstall($id, $extra = @()) {
  $have = winget list --id $id -e --accept-source-agreements 2>$null | Select-String $id
  if ($have) { Write-Host "$id already exists"; return }
  winget install --id $id -e --silent --accept-source-agreements --accept-package-agreements @extra
}

Step 'Programs (winget)'
WingetInstall 'Git.Git'
WingetInstall 'GitHub.cli'   # gh (log in afterwards with: gh auth login)
WingetInstall 'Python.Python.3.11'
WingetInstall 'Kitware.CMake'
WingetInstall 'Ninja-build.Ninja'
WingetInstall 'OpenJS.NodeJS.LTS'
WingetInstall 'BrechtSanders.WinLibs.POSIX.UCRT.LLVM' @('--location', (Join-Path $Tools 'winlibs'))
RefreshPath
# GCC from WinLibs on the user's PATH (the host tests use g++ and Ninja).
$gccBin = Join-Path $Tools 'winlibs\mingw64\bin'
if (Test-Path $gccBin) {
  $u = [Environment]::GetEnvironmentVariable('Path', 'User')
  if ($u -notlike "*$gccBin*") { [Environment]::SetEnvironmentVariable('Path', "$u;$gccBin", 'User') }
  RefreshPath
}
$py = 'python'
if (Get-Command py -ErrorAction SilentlyContinue) { $py = 'py' }
$pyArgs = if ($py -eq 'py') { @('-3.11') } else { @() }

Step 'The repo'
if (-not (Test-Path (Join-Path $Proj '.git'))) {
  git clone $Repo $Proj
} else {
  git -C $Proj fetch --all
  Write-Host "The repo already exists in $Proj (fetch done)"
}

Step 'PlatformIO 6.2.0'
$pioCore = Join-Path $Tools 'platformio'
[Environment]::SetEnvironmentVariable('PLATFORMIO_CORE_DIR', $pioCore, 'User')
$env:PLATFORMIO_CORE_DIR = $pioCore
$penv = Join-Path $pioCore 'penv'
if (-not (Test-Path (Join-Path $penv 'Scripts\python.exe'))) { & $py @pyArgs -m venv $penv }
& (Join-Path $penv 'Scripts\python.exe') -m pip install -q --upgrade pip
& (Join-Path $penv 'Scripts\python.exe') -m pip install -q 'platformio==6.2.0' pyserial
$pio = Join-Path $penv 'Scripts\pio.exe'

Step 'Python venvs'
$venvs = [ordered]@{
  'mqtt-venv' = @('amqtt==0.12.2', 'paho-mqtt==2.2.0')
  'mtvenv'    = @('meshtastic==2.7.11', 'meshcore-cli==1.6.10', 'esptool==5.6.0', 'bleak==3.1.0', 'pyserial')
  'fontvenv'  = @('fonttools==4.68.0', 'freetype-py==2.5.1', 'pillow==13.0.0')
}
foreach ($v in $venvs.Keys) {
  $dir = Join-Path $Tools $v
  if (-not (Test-Path (Join-Path $dir 'Scripts\python.exe'))) { & $py @pyArgs -m venv $dir }
  & (Join-Path $dir 'Scripts\python.exe') -m pip install -q --upgrade pip
  & (Join-Path $dir 'Scripts\python.exe') -m pip install -q @($venvs[$v])
  Write-Host "$v ready"
}

Step 'MQTT helper scripts'
$mq = Join-Path $Tools 'mqtt'
New-Item -ItemType Directory -Force $mq | Out-Null
Copy-Item (Join-Path $Proj 'tools\dev\mqtt\*.py') $mq -Force
Write-Host "Copied to $mq"

Step 'Build the firmware (the first time the ESP32 toolchain is fetched, several minutes)'
Push-Location $Proj
RefreshPath   # python must be found during the build (tools/git_rev.py)
& $pio run -e tdeck_plus
if ($LASTEXITCODE -ne 0) { Write-Warning 'The firmware build failed' }

Step 'Host tests (simulator and tests)'
cmake -S host -B build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build build
cmd /c 'build\sim.exe > build\sim_ny.txt'   # cmd: PowerShell's > writes UTF-16/BOM
git diff --no-index --stat host/sim_results.txt build/sim_ny.txt
if ($LASTEXITCODE -eq 0) { Write-Host 'Simulation unchanged' } else { Write-Warning 'The simulation differs from host/sim_results.txt' }
.\build\test_phy.exe
.\build\test_presets.exe
.\build\test_report.exe
.\build\test_i18n.exe
Pop-Location

Step 'Done'
Write-Host "Projekt: $Proj"
Write-Host "PlatformIO: $pio  (PLATFORMIO_CORE_DIR=$pioCore)"
Write-Host 'Open a NEW terminal (so PATH and PLATFORMIO_CORE_DIR are updated), and start Claude Code in the project folder.'
