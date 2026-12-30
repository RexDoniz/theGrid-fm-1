# SPDX-License-Identifier: MPL-2.0
<#
.SYNOPSIS
    Sync-checks app/dsp/grid.c against plugin/, builds VST3 + CLAP + Standalone (Windows x64),
    runs DSP/resampler + binary export verification, and packages release zip + SHA256SUMS.
.PARAMETER Version
    Optional version string override (e.g. 0.2.0). Defaults to GRID_PLUGIN_VER_STR in DistrhoPluginInfo.h.
.PARAMETER SkipPackage
    Build and verify without generating plugin/dist/*.zip.
.PARAMETER Clean
    Remove CMake build cache before configuring (keeps _deps/dpf-src cached).
#>
param(
    [string]$Version = "",
    [switch]$SkipPackage,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$RepoRoot   = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$PluginDir  = Join-Path $RepoRoot "plugin"
$BuildDir   = Join-Path $PluginDir "build"
$DistDir    = Join-Path $PluginDir "dist"
$BinDir     = Join-Path $BuildDir "bin"
$InfoHeader = Join-Path $PluginDir "src\DistrhoPluginInfo.h"

Set-Location $RepoRoot

# Resolve version
if (-not $Version) {
    $match = Select-String -Path $InfoHeader -Pattern '#define\s+GRID_PLUGIN_VER_STR\s+"([^"]+)"' | Select-Object -First 1
    if ($match) {
        $Version = $match.Matches[0].Groups[1].Value
    } else {
        $Version = "0.0.0"
    }
}
Write-Host "=== THE GRID Plugin Sync & Build (v$Version) ===" -ForegroundColor Cyan

# 1. Verify DSP <-> Plugin sync
Write-Host "`n[1/5] Checking DSP <-> Plugin sync..." -ForegroundColor Yellow
python (Join-Path $PSScriptRoot "verify_dsp_sync.py")
if ($LASTEXITCODE -ne 0) { throw "verify_dsp_sync.py failed" }

# 2. Locate CMake, Ninja, and MSVC vcvars64.bat
$ExtraPaths = @(
    (Join-Path $env:APPDATA "Python\Python313\Scripts"),
    (Join-Path $env:APPDATA "Python\Scripts")
)
foreach ($p in $ExtraPaths) {
    if ((Test-Path $p) -and ($env:PATH -notlike "*$p*")) {
        $env:PATH = "$p;$env:PATH"
    }
}
$CmakeExe = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $CmakeExe) { throw "cmake not found on PATH (install via: python -m pip install --user cmake)" }
$NinjaExe = (Get-Command ninja -ErrorAction SilentlyContinue).Source
if (-not $NinjaExe) { throw "ninja not found on PATH (install via: python -m pip install --user ninja)" }

$VcVars = $null
$Candidates = @(
    "${env:ProgramFiles}\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
    "${env:ProgramFiles}\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
    "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
    "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
)
foreach ($c in $Candidates) {
    if (Test-Path $c) { $VcVars = $c; break }
}
if (-not $VcVars) { throw "vcvars64.bat not found (install Visual Studio Build Tools C++ workload)" }

# 3. Configure & Build Release x64
Write-Host "`n[2/5] Configuring and building (Release x64)..." -ForegroundColor Yellow
if ($Clean) {
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $BuildDir "CMakeCache.txt")
    Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $BuildDir "CMakeFiles")
}
$DpfLocal = Join-Path $BuildDir "_deps\dpf-src"
$DpfArg = ""
if (Test-Path (Join-Path $DpfLocal "CMakeLists.txt")) {
    $DpfArg = "-DFETCHCONTENT_SOURCE_DIR_DPF=`"$DpfLocal`""
}

$BuildBat = @"
@echo off
call "$VcVars" >nul
set "PATH=$(Split-Path $CmakeExe -Parent);$env:PATH"
if not exist "$BuildDir\CMakeCache.txt" (
    cmake -S "$PluginDir" -B "$BuildDir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl $DpfArg
    if errorlevel 1 exit /b %errorlevel%
)
cmake --build "$BuildDir" --parallel
"@
$TmpBat = Join-Path $env:TEMP ("thegrid_build_" + [guid]::NewGuid().ToString("N") + ".cmd")
Set-Content -Path $TmpBat -Value $BuildBat -Encoding ASCII
try {
    cmd.exe /c $TmpBat
    if ($LASTEXITCODE -ne 0) { throw "CMake/Ninja build failed (exit $LASTEXITCODE)" }
} finally {
    Remove-Item -Force -ErrorAction SilentlyContinue $TmpBat
}

# 4. Run DSP/resampler & DLL export checks
Write-Host "`n[3/5] Running plugin DSP + Resampler verification..." -ForegroundColor Yellow
$VerifyExe = Join-Path $BuildDir "plugin_dsp_verify.exe"
& $VerifyExe
if ($LASTEXITCODE -ne 0) { throw "plugin_dsp_verify.exe failed" }

Write-Host "`n[4/5] Verifying CLAP and VST3 binary exports..." -ForegroundColor Yellow
$ClapPath = Join-Path $BinDir "THE-GRID.clap"
$Vst3Dir  = Join-Path $BinDir "THE-GRID.vst3"
$Vst3Bin  = Join-Path $Vst3Dir "Contents\x86_64-win\THE-GRID.vst3"
$ExePath  = Join-Path $BinDir "THE-GRID.exe"

foreach ($req in @($ClapPath, $Vst3Bin, $ExePath)) {
    if (-not (Test-Path $req)) { throw "Missing expected build artifact: $req" }
}

python -c "
import ctypes, pathlib
c_dll = ctypes.WinDLL(str(pathlib.Path(r'$ClapPath').resolve()))
assert hasattr(c_dll, 'clap_entry'), 'missing clap_entry'
v_dll = ctypes.WinDLL(str(pathlib.Path(r'$Vst3Bin').resolve()))
assert hasattr(v_dll, 'GetPluginFactory'), 'missing GetPluginFactory'
print('ok  CLAP (clap_entry) & VST3 (GetPluginFactory) verified')
"
if ($LASTEXITCODE -ne 0) { throw "DLL export verification failed" }

# 5. Package zip + SHA256SUMS
if ($SkipPackage) {
    Write-Host "`n[5/5] Skipping packaging (-SkipPackage)." -ForegroundColor DarkGray
    exit 0
}

Write-Host "`n[5/5] Packaging Windows release archive..." -ForegroundColor Yellow
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
$StageDir = Join-Path $DistDir ("THE-GRID-VST-v$Version-windows")
if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null

Copy-Item -Recurse -Force $Vst3Dir (Join-Path $StageDir "THE-GRID.vst3")
Copy-Item -Force $ClapPath (Join-Path $StageDir "THE-GRID.clap")
Copy-Item -Force $ExePath  (Join-Path $StageDir "THE-GRID.exe")

$InstallTxt = @"
THE GRID v$Version - TRON: Legacy Cinematic Synthesizer (Windows x64)
=====================================================================
By REX  |  https://rexdoniz.github.io/theGrid-fm-1/

Installation:
  - VST3:       Copy "THE-GRID.vst3" to C:\Program Files\Common Files\VST3\
  - CLAP:       Copy "THE-GRID.clap" to C:\Program Files\Common Files\CLAP\
  - Standalone: Run "THE-GRID.exe" directly (no DAW required)

Notes:
  - Shares the exact 44.1 kHz single-precision DSP engine with the M-VAVE FM-1
    firmware (app/dsp/grid.c) with internal cubic resampling for 48/88.2/96 kHz.
  - Supports MIDI Poly / Smart Chord, CC 1 (Mod), CC 64 (Sustain), CC 74 (Cutoff),
    Program Change (Scenes 01-08), Host BPM/Transport Sync, and infinite FREEZE.
  - License: MPL-2.0
"@
Set-Content -Path (Join-Path $StageDir "README-INSTALL.txt") -Value $InstallTxt -Encoding UTF8

$ZipPath = Join-Path $DistDir "THE-GRID-VST-v$Version-windows.zip"
if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $ZipPath -CompressionLevel Optimal
Remove-Item -Recurse -Force $StageDir

$Hash = (Get-FileHash -Path $ZipPath -Algorithm SHA256).Hash.ToLower()
$SumLine = "$Hash  $(Split-Path $ZipPath -Leaf)"
$SumPath = Join-Path $DistDir "THE-GRID-VST-SHA256SUMS.txt"
Set-Content -Path $SumPath -Value $SumLine -Encoding ASCII

Write-Host "`nDone! Artifacts:" -ForegroundColor Green
Write-Host "  $ZipPath"
Write-Host "  $SumPath"
Write-Host "  $SumLine"
