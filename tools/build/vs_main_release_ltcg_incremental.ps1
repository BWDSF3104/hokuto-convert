param(
    [ValidateSet("configure", "patch", "build", "verify")]
    [string]$Mode = "build",
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$BuildDir = "scratch/build/PS2Recomp_unified_ltcg_incr",
    [int]$Parallel = 4,
    [switch]$SkipVendorCleanCheck
)

# Release LTCG:INCREMENTAL variant wrapper (2026-12-14, user instruction:
# /LTCG:INCREMENTAL equivalence evaluation - goal is to avoid hours-long full
# LTCG links for every iteration build).
#
# SAME SOURCE MANIFEST as the normal Release LTCG line (vs_main_release_ltcg.ps1):
# same source dir, vendor clean gate, same compile flags (CMAKE_CXX_FLAGS_RELEASE),
# same PS2X options. Build-config differences ONLY:
#   - BuildDir: scratch/build/PS2Recomp_unified_ltcg_incr (separate tree; the
#     normal line's dir/exe/.iobj are never touched by this wrapper). Name kept
#     SHORT on purpose: FetchContent (toml11) hits Windows MAX_PATH "Filename
#     too long" with the longer ..._release_ltcg_incr prefix (measured
#     2026-12-14; B13's 86-char prefix worked, 91 failed -> 82-char prefix).
#   - Link: /LTCG:INCREMENTAL instead of bare /LTCG, with /LTCGOUT pinned to a
#     fixed .iobj path INSIDE the build dir (stable across iteration links).
#
# Why a vcxproj post-configure patch is needed (measured 2026-12-14):
#   - CMake's VS generator normalizes recognized linker flags into structured
#     vcxproj properties: recipe /LTCG + ReleaseMode.cmake /LTCG collapsed into
#     a single <LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</...> and the
#     linker <AdditionalOptions> stayed "/machine:x64" only (B13 vcxproj/rsp).
#   - MSBuild emits bare /LTCG from that property; there is NO structured MSBuild
#     property for /LTCG:INCREMENTAL, and ReleaseMode.cmake (vendor, MUST NOT be
#     modified - same-source-manifest requirement) always injects /LTCG.
#   - The patch therefore: (1) removes the structured LTCG property so MSBuild
#     emits no bare /LTCG, and (2) injects raw /LTCG:INCREMENTAL + quoted
#     /LTCGOUT:<pinned .iobj> into the Release|x64 <Link><AdditionalOptions>
#     (each checked independently; idempotent). Result: link.exe sees exactly
#     ONE LTCG switch = /LTCG:INCREMENTAL. /LTCGOUT is NOT passed through
#     CMake -D (quoting/backslash risk); the patch owns it.
#
# Ops rules (canonical: docs/ai/reference/release-ltcg-incremental.md):
#   - Do NOT delete the build dir or the pinned .iobj in normal operation.
#     Losing the .iobj = next link falls back to full codegen (slow, still safe).
#   - Do NOT run Clean (MSBuild/CMake) on this build dir.
#   - Re-configure ONLY via this wrapper (patch is re-applied on configure).
#   - Equivalence vs full /LTCG (behavior + speed + GGPO) must PASS before this
#     exe becomes the default for speed/GGPO judgment runs (user instruction
#     2026-12-14 items 5/6). Until PASS, judgment runs use the normal line exe.

$ErrorActionPreference = "Stop"
$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\.."))
if ($SourceDir -notmatch '^[A-Za-z]:\\') { $SourceDir = Join-Path $ProjectRoot $SourceDir }
if ($BuildDir -notmatch '^[A-Za-z]:\\') { $BuildDir = Join-Path $ProjectRoot $BuildDir }
# Pinned .iobj location (INSIDE the build dir; backslashes for link.exe, quoted in XML).
$iobjWin = Join-Path $BuildDir "ps2xRuntime\ps2EntryRunner.dir\Release\ps2EntryRunner.iobj"
$vcxproj = Join-Path $BuildDir "ps2xRuntime\ps2EntryRunner.vcxproj"
$cache = Join-Path $BuildDir "CMakeCache.txt"
$exe = Join-Path $BuildDir "ps2xRuntime\Release\ps2EntryRunner.exe"

if (-not $SkipVendorCleanCheck) {
    $status = & git -C $SourceDir status --porcelain --untracked-files=no
    if ($LASTEXITCODE -ne 0) { throw "git status failed for $SourceDir" }
    if ($status) { throw "vendor tree has uncommitted changes; commit/clean before building (source management condition 2):`n$status" }
    $head = & git -C $SourceDir rev-parse HEAD
    Write-Output "vendor clean gate: PASS (HEAD $head)"
}

# --- vcxproj patch (deterministic; safe to re-run) ---------------------------
function Test-PatchApplied {
    if (-not (Test-Path -LiteralPath $vcxproj)) { return $false }
    # UTF8 no-BOM read (never Get-Content/Set-Content pipelines: global rule)
    $t = [System.IO.File]::ReadAllText($vcxproj)
    if ($t.Contains('<LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>')) { return $false }
    $m = [regex]::Match($t, '<ItemDefinitionGroup Condition="[^"]*Release\|x64[^"]*">([\s\S]*?)</ItemDefinitionGroup>')
    if (-not $m.Success) { return $false }
    $lm = [regex]::Match($m.Groups[1].Value, '<Link>([\s\S]*?)</Link>')
    if (-not $lm.Success) { return $false }
    $link = $lm.Groups[1].Value
    return ($link.Contains('/LTCG:INCREMENTAL') -and $link.Contains('/LTCGOUT:'))
}

function Apply-Patch {
    if (-not (Test-Path -LiteralPath $vcxproj)) { throw "vcxproj missing: $vcxproj (run -Mode configure first)" }
    $t = [System.IO.File]::ReadAllText($vcxproj)
    $orig = $t
    $removedProp = $false
    if ($t.Contains('<LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>')) {
        $t = $t.Replace('<LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>', '')
        $removedProp = $true
    }
    $m = [regex]::Match($t, '(<ItemDefinitionGroup Condition="[^"]*Release\|x64[^"]*">[\s\S]*?</ItemDefinitionGroup>)')
    if (-not $m.Success) { throw "Release|x64 ItemDefinitionGroup not found in $vcxproj" }
    $group = $m.Groups[1].Value
    $lm = [regex]::Match($group, '<Link>([\s\S]*?)</Link>')
    if (-not $lm.Success) { throw "<Link> not found in Release|x64 group" }
    $link = $lm.Groups[1].Value
    # Inject each flag independently (CMake may leave either one raw or consume it).
    $extra = ""
    if (-not $link.Contains('/LTCG:INCREMENTAL')) { $extra += " /LTCG:INCREMENTAL" }
    if (-not $link.Contains('/LTCGOUT:')) { $extra += " /LTCGOUT:`"$iobjWin`"" }
    if ($extra) {
        $ao = [regex]::Match($group, '(<Link>[\s\S]*?<AdditionalOptions>)([^<]*)(</AdditionalOptions>)')
        if (-not $ao.Success) { throw "Link <AdditionalOptions> not found in Release|x64 group" }
        $newGroup = $group.Replace($ao.Groups[0].Value, $ao.Groups[1].Value + $ao.Groups[2].Value + $extra + $ao.Groups[3].Value)
        $t = $t.Replace($group, $newGroup)
    }
    if ($t -ne $orig) {
        # UTF8 no-BOM write (.NET; never Set-Content: global rule forbids it)
        [System.IO.File]::WriteAllText($vcxproj, $t, (New-Object System.Text.UTF8Encoding($false)))
    }
    Write-Output ("patch: removedStructuredLTCGProperty={0} injectedFlags='{1}' iobj={2}" -f $removedProp, $extra.Trim(), $iobjWin)
    if (-not (Test-PatchApplied)) { throw "patch verification failed after apply" }
}

# --- configure ----------------------------------------------------------------
# /LTCGOUT is intentionally NOT in the CMake flags (quoting/backslash risk);
# the patch injects it. /LTCG:INCREMENTAL IS passed (documents intent in
# CMakeCache for manifest provenance; if CMake consumes it into the structured
# property, the patch removes the property and injects the raw flag instead).
$cmakeArgs = @(
    "-S", $SourceDir,
    "-B", $BuildDir,
    "-G", "Visual Studio 17 2022",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_CXX_FLAGS_RELEASE=/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-",
    "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG:FULL /MAP /LTCG:INCREMENTAL /OPT:REF /OPT:ICF",
    "-DPS2X_ENABLE_AGRESSIVE_LOGS=ON",
    "-DPS2X_ENABLE_DEBUG_UI=ON",
    "-DPS2X_ENABLE_FFMPEG=ON",
    "-DPS2X_ENABLE_IOP_RPC_TRACE=ON",
    "-DPS2X_ENABLE_LTO=ON",
    "-DPS2X_ENABLE_RUNNER_PCH=ON",
    "-DPS2X_ENABLE_RUNNER_UNITY_BUILD=ON",
    "-DPS2X_ENABLE_RUNTIME_LOGS=ON",
    "-DPS2X_ENABLE_SCCACHE=ON"
)

if ($Mode -eq "configure") {
    if (-not (Test-Path -LiteralPath $cache)) {
        Write-Output "configure: $SourceDir -> $BuildDir (incremental LTCG)"
        & cmake @cmakeArgs
        if ($LASTEXITCODE -ne 0) { throw "cmake configure failed with exit $LASTEXITCODE" }
    } else {
        Write-Output "configure: CMakeCache exists, skipping cmake (delete the dir manually to force a fresh configure)"
    }
    Apply-Patch
}

if ($Mode -eq "patch") {
    Apply-Patch
}

# --- build --------------------------------------------------------------------
if ($Mode -eq "build") {
    if (-not (Test-Path -LiteralPath $cache)) { throw "not configured: $cache missing (run -Mode configure)" }
    if (-not (Test-PatchApplied)) {
        Write-Output "build: vcxproj not in incremental state (re-configure detected?) - re-applying patch"
        Apply-Patch
    }
    Write-Output "build: cmake --build $BuildDir --config Release --target ps2EntryRunner --parallel $Parallel"
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    & cmake --build $BuildDir --config Release --target ps2EntryRunner --parallel $Parallel
    $buildExit = $LASTEXITCODE
    $sw.Stop()
    if ($buildExit -ne 0) { throw "cmake build failed with exit $buildExit" }
    $elapsed = [math]::Round($sw.Elapsed.TotalSeconds, 1)
    if (-not (Test-Path -LiteralPath $exe)) { throw "exe not found after build: $exe" }
    $item = Get-Item -LiteralPath $exe
    Write-Output ("exe: {0} bytes, LastWriteTime {1}, build_elapsed_sec={2}" -f $item.Length, $item.LastWriteTime, $elapsed)
    if (Test-Path -LiteralPath $iobjWin) {
        $io = Get-Item -LiteralPath $iobjWin
        Write-Output ("iobj: {0} bytes, LastWriteTime {1}" -f $io.Length, $io.LastWriteTime)
    } else {
        Write-Output "WARNING: pinned .iobj NOT found at $iobjWin (incremental link did not write it - verify /LTCG:INCREMENTAL reached link.exe)"
    }
}

# --- verify -------------------------------------------------------------------
if ($Mode -eq "verify") {
    $patched = Test-PatchApplied
    $hasExe = Test-Path -LiteralPath $exe
    $hasIobj = Test-Path -LiteralPath $iobjWin
    Write-Output ("verify: patched={0} exe={1} iobj={2} iobjPath={3}" -f $patched, $hasExe, $hasIobj, $iobjWin)
    if (-not $patched) { throw "vcxproj not in incremental state" }
}