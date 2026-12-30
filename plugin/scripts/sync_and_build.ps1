# SPDX-License-Identifier: MPL-2.0
<#
.SYNOPSIS
    Sync-checks app/dsp/grid.c against plugin/, builds VST3 + CLAP + Standalone (Windows x64)
    using MinGW-w64 UCRT (required by DPF for native WASAPI + WinMM MIDI standalone without JACK),
    verifies DSP/resampler + DLL exports + static runtime deps, and packages zip + SHA256SUMS.
.PARAMETER Version
    Optional version string override (e.g. 0.3.2). Defaults to GRID_PLUGIN_VER_STR in DistrhoPluginInfo.h.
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

# 2. Locate MinGW-w64 UCRT (gcc, g++, objdump), CMake, and Ninja
$ExtraPaths = @(
    (Join-Path $env:APPDATA "Python\Python313\Scripts"),
    (Join-Path $env:APPDATA "Python\Scripts"),
    "C:\msys64\ucrt64\bin"
)
$WinGetPkgs = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
if (Test-Path $WinGetPkgs) {
    $WinLibsBins = Get-ChildItem $WinGetPkgs -Directory -Filter "BrechtSanders.WinLibs.POSIX.UCRT*" -ErrorAction SilentlyContinue |
        ForEach-Object { Join-Path $_.FullName "mingw64\bin" } |
        Where-Object { Test-Path (Join-Path $_ "gcc.exe") }
    $ExtraPaths = @($WinLibsBins) + $ExtraPaths
}
foreach ($p in $ExtraPaths) {
    if ($p -and (Test-Path $p) -and ($env:PATH -notlike "*$p*")) {
        $env:PATH = "$p;$env:PATH"
    }
}

$GccExe     = (Get-Command gcc -ErrorAction SilentlyContinue).Source
$GxxExe     = (Get-Command g++ -ErrorAction SilentlyContinue).Source
$ObjdumpExe = (Get-Command objdump -ErrorAction SilentlyContinue).Source
$CmakeExe   = (Get-Command cmake -ErrorAction SilentlyContinue).Source
$NinjaExe   = (Get-Command ninja -ErrorAction SilentlyContinue).Source

if (-not $GccExe -or -not $GxxExe) {
    throw "MinGW-w64 UCRT gcc/g++ not found. Install via: winget install --id BrechtSanders.WinLibs.POSIX.UCRT -e"
}
if (-not $CmakeExe) { throw "cmake not found on PATH (install via: python -m pip install --user cmake)" }
if (-not $NinjaExe) { throw "ninja not found on PATH (install via: python -m pip install --user ninja)" }
Write-Host "  Compiler: $GccExe"
Write-Host "  CMake:    $CmakeExe"
Write-Host "  Ninja:    $NinjaExe"

# 3. Configure & Build Release x64 (MinGW-w64 UCRT + Ninja)
Write-Host "`n[2/5] Configuring and building (Release x64, MinGW-w64 UCRT + WASAPI/WinMM)..." -ForegroundColor Yellow
if ($Clean) {
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $BuildDir "CMakeCache.txt")
    Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $BuildDir "CMakeFiles")
}
$DpfLocal = Join-Path $BuildDir "_deps\dpf-src"
$CmakeArgs = @(
    "-S", $PluginDir,
    "-B", $BuildDir,
    "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_C_COMPILER=$GccExe",
    "-DCMAKE_CXX_COMPILER=$GxxExe"
)
if (Test-Path (Join-Path $DpfLocal "CMakeLists.txt")) {
    $CmakeArgs += "-DFETCHCONTENT_SOURCE_DIR_DPF=$DpfLocal"
}

if (-not (Test-Path (Join-Path $BuildDir "CMakeCache.txt"))) {
    & $CmakeExe @CmakeArgs
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (exit $LASTEXITCODE)" }
}
& $CmakeExe --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake/Ninja build failed (exit $LASTEXITCODE)" }

# 4. Run DSP/resampler, DLL dependency & export checks
Write-Host "`n[3/5] Running plugin DSP + Resampler verification..." -ForegroundColor Yellow
$VerifyExe = Join-Path $BuildDir "plugin_dsp_verify.exe"
& $VerifyExe
if ($LASTEXITCODE -ne 0) { throw "plugin_dsp_verify.exe failed" }

Write-Host "`n[4/5] Verifying self-contained DLL dependencies and CLAP/VST3 exports..." -ForegroundColor Yellow
$ClapPath = Join-Path $BinDir "THE-GRID.clap"
$Vst3Dir  = Join-Path $BinDir "THE-GRID.vst3"
$Vst3Bin  = Join-Path $Vst3Dir "Contents\x86_64-win\THE-GRID.vst3"
$ExePath  = Join-Path $BinDir "THE-GRID.exe"

foreach ($req in @($ClapPath, $Vst3Bin, $ExePath)) {
    if (-not (Test-Path $req)) { throw "Missing expected build artifact: $req" }
}

if ($ObjdumpExe) {
    foreach ($bin in @($ExePath, $ClapPath, $Vst3Bin)) {
        $dlls = & $ObjdumpExe -p $bin | Select-String -Pattern 'DLL Name:\s*(.+)$' | ForEach-Object { $_.Matches[0].Groups[1].Value.Trim() }
        $bad = $dlls | Where-Object { $_ -match '^(libgcc|libstdc\+\+|libwinpthread|libjack)' }
        if ($bad) {
            throw "Forbidden non-system DLL dependency in $(Split-Path $bin -Leaf): $($bad -join ', ')"
        }
        Write-Host "  ok  $(Split-Path $bin -Leaf) deps: $($dlls -join ', ')"
    }
}

$PythonExe = (Get-Command python -ErrorAction SilentlyContinue).Source
if (-not $PythonExe) { throw "python not found on PATH" }
$SavedPath = $env:PATH
try {
    # Isolate PATH to System32 only so LoadLibrary proves zero MinGW/JACK DLL deps are needed
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    @'
import ctypes, pathlib
c_dll = ctypes.WinDLL(str(pathlib.Path(r'plugin/build/bin/THE-GRID.clap').resolve()))
assert hasattr(c_dll, 'clap_entry'), 'missing clap_entry'
v_dll = ctypes.WinDLL(str(pathlib.Path(r'plugin/build/bin/THE-GRID.vst3/Contents/x86_64-win/THE-GRID.vst3').resolve()))
assert hasattr(v_dll, 'GetPluginFactory'), 'missing GetPluginFactory'
print('  ok  CLAP (clap_entry) & VST3 (GetPluginFactory) load cleanly with System32-only PATH')
'@ | & $PythonExe -
    if ($LASTEXITCODE -ne 0) { throw "DLL export verification failed" }
} finally {
    $env:PATH = $SavedPath
}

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
By REX  |  https://rexdoniz.github.io/theGrid-fm-1/vst/

Installation:
  - VST3:       Copy "THE-GRID.vst3" to C:\Program Files\Common Files\VST3\
  - CLAP:       Copy "THE-GRID.clap" to C:\Program Files\Common Files\CLAP\
  - Standalone: Run "THE-GRID.exe" directly (native WASAPI audio + WinMM MIDI, no JACK required)

Notes:
  - Shares the exact 44.1 kHz single-precision DSP engine with the M-VAVE FM-1
    firmware (app/dsp/grid.c) with internal resampling for 48/88.2/96 kHz.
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
