param(
    [ValidateSet("build", "probe", "run")]
    [string]$Mode = "build",
    [string]$SourceDir = "scratch/vendor_review/PS2Recomp",
    [string]$BuildDir = "scratch/build/PS2Recomp_review_dev_noltcg_ninja",
    [int]$Parallel = 8
)

$ErrorActionPreference = "Stop"

$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\..\.."))
if ($SourceDir -notmatch '^[A-Za-z]:\\') { $SourceDir = Join-Path $ProjectRoot $SourceDir }
if ($BuildDir -notmatch '^[A-Za-z]:\\') { $BuildDir = Join-Path $ProjectRoot $BuildDir }
$RunnerExe = Join-Path $BuildDir "ps2xRuntime/ps2EntryRunner.exe"
$Elf = Join-Path $ProjectRoot "scratch/extracted/SLPM_666.60"
$NinjaPath = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
$Vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

if (-not (Test-Path -LiteralPath $Vcvars)) {
    throw "vcvars64.bat not found: $Vcvars"
}
if (-not (Test-Path -LiteralPath $NinjaPath)) {
    throw "VS Ninja not found: $NinjaPath"
}

function Invoke-VsCmd {
    param([string]$Command)
    $full = "call `"$Vcvars`" >nul && $Command"
    & cmd.exe /c $full
    if ($LASTEXITCODE -ne 0) {
        throw "command failed with exit $LASTEXITCODE"
    }
}

if ($Mode -eq "build") {
    Invoke-VsCmd "cmake --build `"$BuildDir`" --target ps2EntryRunner --parallel $Parallel"
    exit $LASTEXITCODE
}

if ($Mode -eq "probe") {
    if (-not (Test-Path -LiteralPath $RunnerExe)) {
        throw "runner exe not found: $RunnerExe"
    }
    $env:PS2X_BOOT_PROBE = "before-run"
    & $RunnerExe $Elf
    exit $LASTEXITCODE
}

if ($Mode -eq "run") {
    if (-not (Test-Path -LiteralPath $RunnerExe)) {
        throw "runner exe not found: $RunnerExe"
    }
    $env:PS2X_CALLBACK_STACK_DIAG = "1"
    $env:PS2X_R004_DIAG_STOP = "1"
    & $RunnerExe $Elf
    exit $LASTEXITCODE
}
