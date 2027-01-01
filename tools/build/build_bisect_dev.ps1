# Bisect driver: plant regenerated parts into a detached nested worktree
# and build a Ninja dev ps2EntryRunner from it. The worktree must be a
# wholesale checkout of one nested commit and the parts must be regenerated
# at that same commit (never mix hand-written code from one commit with
# generated parts from another).
# Usage (from repo root):
#   pwsh -NoProfile -File tools/build/build_bisect_dev.ps1 `
#     -SourceDir <worktree> -BuildDir <build-dir> `
#     -PartsDir <split-parts-dir> -RegenOutDir <combined-output-dir>
# The worktree must be a detached checkout of scratch/vendor_unified/PS2Recomp.
# Generated parts, headers, register_functions.cpp and third_party are copied
# from the given regen output / the main nested tree. Fails fast on missing
# inputs. Produces <BuildDir>/ps2xRuntime/ps2EntryRunner.exe.
param(
    [Parameter(Mandatory = $true)][string]$SourceDir,
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$PartsDir,
    [Parameter(Mandatory = $true)][string]$RegenOutDir,
    [switch]$UseRegenRegister
)
$ErrorActionPreference = "Stop"
$ProjectRoot = (Get-Location).Path
if ($SourceDir -notmatch '^[A-Za-z]:\\') { $SourceDir = Join-Path $ProjectRoot $SourceDir }
if ($BuildDir -notmatch '^[A-Za-z]:\\') { $BuildDir = Join-Path $ProjectRoot $BuildDir }
if ($PartsDir -notmatch '^[A-Za-z]:\\') { $PartsDir = Join-Path $ProjectRoot $PartsDir }
if ($RegenOutDir -notmatch '^[A-Za-z]:\\') { $RegenOutDir = Join-Path $ProjectRoot $RegenOutDir }
$MainTree = Join-Path $ProjectRoot "scratch\vendor_unified\PS2Recomp"
foreach ($p in @($SourceDir, $PartsDir, $RegenOutDir)) {
    if (-not (Test-Path -LiteralPath $p)) { throw "missing required input: $p" }
}
# Generated headers live either directly in a regen output dir or under
# ps2xRuntime/include in a source tree (live-parts control builds).
$headerSrc = $RegenOutDir
if (-not (Test-Path -LiteralPath (Join-Path $headerSrc "ps2_recompiled_functions.h"))) {
    $headerSrc = Join-Path $RegenOutDir "ps2xRuntime\include"
}
foreach ($h in @("ps2_recompiled_functions.h", "ps2_recompiled_stubs.h")) {
    if (-not (Test-Path -LiteralPath (Join-Path $headerSrc $h))) { throw "missing required input: $(Join-Path $headerSrc $h)" }
}
$genDir = Join-Path $SourceDir "ps2xRuntime\src\runner\generated"
New-Item -ItemType Directory -Force -Path $genDir | Out-Null
Copy-Item -Path (Join-Path $PartsDir "ps2_recompiled_functions_part_*.cpp") -Destination $genDir -Force
Copy-Item -Path (Join-Path $headerSrc "ps2_recompiled_functions.h") -Destination (Join-Path $SourceDir "ps2xRuntime\include") -Force
Copy-Item -Path (Join-Path $headerSrc "ps2_recompiled_stubs.h") -Destination (Join-Path $SourceDir "ps2xRuntime\include") -Force
# register_functions.cpp defaults to the main tree (live): regen register
# tables omit interior entry addresses that the generator discovered only
# in the live generation era (e.g. 0x2a46b0), which breaks dispatch
# (missing-target spin) even when the switch case and label are present.
# Entry coverage is held constant at live; the variable under bisect is
# the generated-part emission only. -UseRegenRegister takes the register
# table from the regen output instead (strict same-commit baseline, e.g.
# d09ce14, whose own generator produced its entry coverage).
$registerSrc = if ($UseRegenRegister) { Join-Path $RegenOutDir "register_functions.cpp" } else { Join-Path $MainTree "ps2xRuntime\src\runner\register_functions.cpp" }
if (-not (Test-Path -LiteralPath $registerSrc)) { throw "missing required input: $registerSrc" }
Copy-Item -Path $registerSrc -Destination (Join-Path $SourceDir "ps2xRuntime\src\runner") -Force
$tpDst = Join-Path $SourceDir "ps2xRuntime\third_party"
if (-not (Test-Path -LiteralPath $tpDst)) {
    Copy-Item -Recurse -Path (Join-Path $MainTree "ps2xRuntime\third_party") -Destination $tpDst
}
# Untracked hand-written files present only in the main nested tree.
foreach ($f in @("ggpo_nat.cpp", "ggpo_nat.h")) {
    $src = Join-Path $MainTree "ps2xRuntime\src\runner\$f"
    if (Test-Path -LiteralPath $src) {
        Copy-Item -Path $src -Destination (Join-Path $SourceDir "ps2xRuntime\src\runner") -Force
    }
}
# Copy-Item preserves source timestamps, which can leave copied files older
# than their build outputs and make ninja skip the rebuild. Touch every
# copied file so ninja always re-evaluates it.
foreach ($copied in @(
        (Join-Path $genDir "ps2_recompiled_functions_part_*.cpp"),
        (Join-Path $SourceDir "ps2xRuntime\include\ps2_recompiled_functions.h"),
        (Join-Path $SourceDir "ps2xRuntime\include\ps2_recompiled_stubs.h"),
        (Join-Path $SourceDir "ps2xRuntime\src\runner\register_functions.cpp"),
        (Join-Path $SourceDir "ps2xRuntime\src\runner\ggpo_nat.cpp"),
        (Join-Path $SourceDir "ps2xRuntime\src\runner\ggpo_nat.h"))) {
    Get-Item $copied -ErrorAction SilentlyContinue | ForEach-Object { $_.LastWriteTime = Get-Date }
}
# Unity build units include the copied sources; touch them too so a stale
# unity object cannot survive a register/parts swap.
Get-ChildItem -Path $BuildDir -Recurse -Filter "unity_*.cxx" -ErrorAction SilentlyContinue | ForEach-Object { $_.LastWriteTime = Get-Date }
$Vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path -LiteralPath $Vcvars)) { throw "vcvars64.bat not found: $Vcvars" }
if (-not (Test-Path -LiteralPath (Join-Path $BuildDir "CMakeCache.txt"))) {
    $cfg = "call `"$Vcvars`" >nul && cmake -S `"$SourceDir`" -B `"$BuildDir`" -G Ninja -DCMAKE_BUILD_TYPE=Custom -DFMT_UNICODE=OFF"
    & cmd /c $cfg
    if ($LASTEXITCODE -ne 0) { throw "cmake configure failed with exit $LASTEXITCODE" }
}
& cmd /c "call `"$Vcvars`" >nul && cmake --build `"$BuildDir`" --config Custom --target ps2EntryRunner --parallel 8"
if ($LASTEXITCODE -ne 0) { throw "cmake build ps2EntryRunner failed with exit $LASTEXITCODE" }
$exe = Join-Path $BuildDir "ps2xRuntime\ps2EntryRunner.exe"
if (-not (Test-Path -LiteralPath $exe)) { throw "ps2EntryRunner.exe not found: $exe" }
Get-Item -LiteralPath $exe | Select-Object FullName, Length, LastWriteTime
