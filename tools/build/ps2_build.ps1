<#
.SYNOPSIS
    Canonical generic build tool for the project's PS2Recomp runner (CMake/Ninja MSVC).
.DESCRIPTION
    Wraps the CMake/Ninja MSVC toolchain so any build target and configuration
    can be passed as parameters. Use it as the build phase of the unified
    heavy-run script (Common_Operations\scripts\heavy_build_run.ps1), or
    standalone.

    Modes:
      build      cmake --build <BuildDir> --target <Target> --parallel <N>
                 (MSVC environment via vcvars64.bat).
      configure  cmake -S <SourceDir> -B <BuildDir> -G Ninja with -D
                 definitions from -DefinesJson (MSVC via Launch-VsDevShell).

    Result reporting (unified contract: Common_Operations
    docs/ai/decisions/2026-12-10-job-result-wording-contract.md):
      - Success is the propagated cmake exit code (0 = success), never a
        pre-specified marker. One machine-readable summary line per run:
        ps2-build: operation=<build|configure> result=<success|failure> exit=<N>
        [artifact=... | fail_at=...]
      - Artifacts are checked generically (newest exe/dll/lib under BuildDir);
        callers never pre-specify artifact paths.
.PARAMETER Mode
    build or configure (default build).
.PARAMETER BuildDir
    Build tree (absolute, or project-root-relative). Required.
.PARAMETER SourceDir
    CMake source tree for configure (absolute or root-relative).
    Default: scratch/vendor_unified/PS2Recomp.
.PARAMETER Target
    Build target (default ps2EntryRunner).
.PARAMETER Parallel
    Parallel job count (default 8).
.PARAMETER DefinesJson
    JSON object of cmake -D<key>=<value> definitions (configure only). The
    ONLY definitions form: hashtable literals cannot cross the native
    command-line boundary (one obvious way).
.PARAMETER Help
    Print this help and exit.
.EXAMPLE
    pwsh -NoProfile -File ps2_build.ps1 -Mode configure -BuildDir scratch\build\x `
      -DefinesJson '{"CMAKE_BUILD_TYPE":"Release"}'
.EXAMPLE
    pwsh -NoProfile -File ps2_build.ps1 -Mode build -BuildDir scratch\build\x -Target ps2EntryRunner
.LINK
    docs/ai/decisions/2026-12-10-job-result-wording-contract.md
#>
[CmdletBinding()]
param(
    [ValidateSet("build", "configure")]
    [string]$Mode = "build",
    [string]$BuildDir = "",
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$Target = "ps2EntryRunner",
    [ValidateRange(1, 64)]
    [int]$Parallel = 8,
    [string]$DefinesJson = "",
    [switch]$Help
)

if ($Help) { Get-Help $PSCommandPath; exit 0 }

# Top-of-script misuse checks (things validation attributes cannot catch):
# clear error + help + immediate exit; never proceed with wrong usage.
# Required parameters are checked here instead of via [Parameter(Mandatory)]
# so that -Help works without them and every miss reports usage + help.
if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    Write-Output "ps2-build: misuse: -BuildDir is required"
    Get-Help $PSCommandPath
    exit 1
}

# Top-of-script misuse checks (things validation attributes cannot catch):
# clear error + help + immediate exit; never proceed with wrong usage.
if ($Mode -eq "build" -and -not [string]::IsNullOrWhiteSpace($DefinesJson)) {
    Write-Output "ps2-build: misuse: -DefinesJson applies to -Mode configure only"
    Get-Help $PSCommandPath
    exit 1
}
if (-not [string]::IsNullOrWhiteSpace($DefinesJson)) {
    $probe = $null
    try { $probe = $DefinesJson | ConvertFrom-Json } catch { $probe = $null }
    if ($null -eq $probe) {
        Write-Output "ps2-build: misuse: -DefinesJson is not valid JSON: $DefinesJson"
        Get-Help $PSCommandPath
        exit 1
    }
}

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

function Resolve-ProjectPath {
    param([string]$Path)
    if ($Path -match '^[A-Za-z]:[\\/]') { return $Path }
    return (Join-Path $ProjectRoot $Path)
}

# Generic artifact check without caller pre-specification: newest build outputs
# under the build tree (exe/dll/lib/a), reported for the summary line.
function Get-RecentArtifacts {
    param([string]$Dir, [int]$Max = 3)
    if (-not (Test-Path -LiteralPath $Dir -PathType Container)) { return @() }
    @(Get-ChildItem -LiteralPath $Dir -Recurse -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -in ".exe", ".dll", ".lib", ".a" } |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First $Max |
        ForEach-Object { "$($_.FullName)|mtime=$($_.LastWriteTime.ToString('yyyy-MM-ddTHH:mm:ss'))|size=$($_.Length)" })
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
        Write-Output "ps2-build: misuse: build dir not found: $BuildDirFull (configure it first with -Mode configure)"
        Get-Help $PSCommandPath
        exit 1
    }
    if (-not (Test-Path -LiteralPath (Join-Path $BuildDirFull "CMakeCache.txt") -PathType Leaf)) {
        Write-Output "ps2-build: misuse: build dir is not configured (no CMakeCache.txt): $BuildDirFull (run -Mode configure first)"
        Get-Help $PSCommandPath
        exit 1
    }
    "ps2-build: mode=build build=$BuildDirFull target=$Target parallel=$Parallel"
    & cmd.exe /c "call `"$Vcvars`" >nul && cmake --build `"$BuildDirFull`" --target $Target --parallel $Parallel"
    $rc = $LASTEXITCODE
    if ($rc -eq 0) {
        $artifacts = Get-RecentArtifacts -Dir $BuildDirFull
        "ps2-build: operation=build result=success exit=0 target=$Target artifact=$($artifacts -join '; ')"
    } else {
        "ps2-build: operation=build result=failure exit=$rc fail_at=cmake-build target=$Target"
    }
    exit $rc
}

# configure
if (-not (Test-Path -LiteralPath $DevShell)) { throw "Launch-VsDevShell.ps1 not found: $DevShell" }
if (-not (Test-Path -LiteralPath $Ninja)) { throw "ninja.exe not found: $Ninja" }
if (-not (Test-Path -LiteralPath $SourceDirFull -PathType Container)) { throw "source dir not found: $SourceDirFull" }

$defines = @{}
if (-not [string]::IsNullOrWhiteSpace($DefinesJson)) {
    $parsed = $DefinesJson | ConvertFrom-Json
    foreach ($prop in $parsed.PSObject.Properties) { $defines[$prop.Name] = $prop.Value }
}

$cmakeArgs = @(
    "-S", $SourceDirFull,
    "-B", $BuildDirFull,
    "-G", "Ninja",
    "-DCMAKE_MAKE_PROGRAM=$Ninja"
)
foreach ($key in ($defines.Keys | Sort-Object)) {
    $cmakeArgs += "-D$key=$([string]$defines[$key])"
}

"ps2-build: mode=configure source=$SourceDirFull build=$BuildDirFull defines=$(@($defines.Keys).Count)"
& $DevShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
& cmake @cmakeArgs
$rc = $LASTEXITCODE
if ($rc -eq 0) {
    "ps2-build: operation=configure result=success exit=0 build=$BuildDirFull"
} else {
    "ps2-build: operation=configure result=failure exit=$rc fail_at=cmake-configure source=$SourceDirFull"
}
exit $rc