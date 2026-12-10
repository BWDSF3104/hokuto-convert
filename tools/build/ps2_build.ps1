# ps2_build.ps1 — Canonical generic build tool for the project's PS2Recomp runner.
#
# Wraps the CMake/Ninja MSVC toolchain so any build target and build
# configuration can be passed as parameters. Use it as the build phase of the
# unified heavy-run script (Common_Operations\scripts\heavy_build_run.ps1),
# or standalone.
#
# Modes:
#   build      cmake --build <BuildDir> --target <Target> --parallel <N>
#              (MSVC environment via vcvars64.bat — the pattern proven by the
#              r004 ninja wrapper used in the jump-in cycle).
#   configure  cmake -S <SourceDir> -B <BuildDir> -G Ninja with caller-supplied
#              -D definitions (MSVC environment via Launch-VsDevShell.ps1 — the
#              pattern proven by the heavy GGPO release configure).
#
# Parameters:
#   -BuildDir   Build tree (absolute, or project-root-relative). Required.
#   -SourceDir  CMake source tree for configure (absolute or root-relative).
#               Default: scratch/vendor_unified/PS2Recomp.
#   -Target     Build target (default ps2EntryRunner).
#   -Parallel   Parallel job count (default 8).
#   -Defines    Hashtable of cmake -D<key>=<value> definitions (configure only).
#
# Exit code: propagates the cmake exit code. Fail-fast on missing toolchain or
# trees. Use-case-specific flags (e.g. Release+LTO /fp:fast settings) belong in
# -Defines at the call site, not in this tool.
# English comments per the global rule; Windows PowerShell 5.1 compatible.
[CmdletBinding()]
param(
    [ValidateSet("build", "configure")]
    [string]$Mode = "build",
    [Parameter(Mandatory = $true)]
    [string]$BuildDir,
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$Target = "ps2EntryRunner",
    [int]$Parallel = 8,
    [hashtable]$Defines = @{}
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

function Resolve-ProjectPath {
    param([string]$Path)
    if ($Path -match '^[A-Za-z]:[\\/]') { return $Path }
    return (Join-Path $ProjectRoot $Path)
}

$VsInstallPath = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
$Vcvars = Join-Path $VsInstallPath "VC\Auxiliary\Build\vcvars64.bat"
$DevShell = Join-Path $VsInstallPath "Common7\Tools\Launch-VsDevShell.ps1"
$Ninja = Join-Path $VsInstallPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"

$BuildDirFull = Resolve-ProjectPath $BuildDir
$SourceDirFull = Resolve-ProjectPath $SourceDir

if ($Mode -eq "build") {
    if (-not (Test-Path -LiteralPath $Vcvars)) { throw "vcvars64.bat not found: $Vcvars" }
    if (-not (Test-Path -LiteralPath $BuildDirFull -PathType Container)) {
        throw "build dir not found: $BuildDirFull (configure it first with -Mode configure)"
    }
    "ps2-build: mode=build build=$BuildDirFull target=$Target parallel=$Parallel"
    & cmd.exe /c "call `"$Vcvars`" >nul && cmake --build `"$BuildDirFull`" --target $Target --parallel $Parallel"
    exit $LASTEXITCODE
}

# configure
if (-not (Test-Path -LiteralPath $DevShell)) { throw "Launch-VsDevShell.ps1 not found: $DevShell" }
if (-not (Test-Path -LiteralPath $Ninja)) { throw "ninja.exe not found: $Ninja" }
if (-not (Test-Path -LiteralPath $SourceDirFull -PathType Container)) { throw "source dir not found: $SourceDirFull" }

$cmakeArgs = @(
    "-S", $SourceDirFull,
    "-B", $BuildDirFull,
    "-G", "Ninja",
    "-DCMAKE_MAKE_PROGRAM=$Ninja"
)
foreach ($key in ($Defines.Keys | Sort-Object)) {
    $cmakeArgs += "-D$key=$([string]$Defines[$key])"
}

"ps2-build: mode=configure source=$SourceDirFull build=$BuildDirFull defines=$(@($Defines.Keys).Count)"
& $DevShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
& cmake @cmakeArgs
$rc = $LASTEXITCODE
"ps2-build: configure exit=$rc"
exit $rc