param(
    [string]$Root = ".",
    [ValidateSet("none", "generated", "register", "both")]
    [string]$Mode = "none",
    [string]$BuildDir = "scratch/build/PS2Recomp_release_pdb",
    [switch]$ConfigureIfMissing,
    [switch]$Build
)

$ErrorActionPreference = "Stop"
$rootPath = (Resolve-Path -LiteralPath $Root).Path

& python tools/analysis/r004/r004_candidate_isolation_apply.py --root $rootPath --mode $Mode --backup
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

$buildPath = Join-Path $rootPath $BuildDir

if ($ConfigureIfMissing -and -not (Test-Path -LiteralPath $buildPath)) {
    & pwsh -NoProfile -File tools/analysis/crash/prepare_pdb_release_build.ps1 -Root $rootPath -BuildDir $BuildDir
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

if ($Build) {
    & cmake --build $BuildDir --config Release --target ps2EntryRunner
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

& python tools/analysis/r004/r004_candidate_isolation_apply.py --root $rootPath --mode audit
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

exit 0
