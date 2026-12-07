param(
    [string]$Root = ".",
    [string]$Vendor = "scratch/vendor_unified/PS2Recomp",
    [string]$BuildDir = "scratch/build/PS2Recomp_release_pdb",
    [string]$CxxFlagsRelease = "/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-",
    [string]$LinkerFlagsRelease = "/DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF"
)

$ErrorActionPreference = "Stop"

$rootPath = (Resolve-Path -LiteralPath $Root).Path
$vendorPath = Join-Path $rootPath $Vendor
$buildPath = Join-Path $rootPath $BuildDir

if (-not (Test-Path -LiteralPath $vendorPath)) {
    Write-Host "VENDOR_MISSING=$vendorPath"
    exit 2
}

if (Test-Path -LiteralPath $buildPath) {
    Write-Host "BUILD_DIR_EXISTS=$buildPath"
    exit 2
}

$args = @(
    "-S", $vendorPath,
    "-B", $buildPath,
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_CXX_FLAGS_RELEASE=$CxxFlagsRelease",
    "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=$LinkerFlagsRelease",
    "-DPS2X_ENABLE_LTO=ON",
    "-DPS2X_ENABLE_DEBUG_UI=ON",
    "-DPS2X_ENABLE_RUNNER_UNITY_BUILD=ON",
    "-DPS2X_ENABLE_RUNNER_PCH=ON",
    "-DPS2X_ENABLE_RUNTIME_LOGS=ON"
)

& cmake @args
if ($LASTEXITCODE -ne 0) {
    Write-Host "CONFIGURE_FAILED=$LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "CONFIGURED=$buildPath"
