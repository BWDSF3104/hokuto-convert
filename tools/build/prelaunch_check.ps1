# tools/build/prelaunch_check.ps1 - Mechanical pre-launch validation.
# Fail-fast: exits 1 with a reason on the first failed check; never compiles.
# Checks (from 2026-12-24 failures):
#   1. Longest path under the build dir (incl. predicted FetchContent
#      submodule paths) must not exceed 260 characters (MAX_PATH).
#   2. Required files exist in the source tree (generated files included).
#   3. Build environment tools exist (cmake; vcvars64.bat; ninja if -NeedNinja).
#   4. file(GLOB) source completeness: every .cpp matching the runtime GLOB
#      patterns must already be referenced by an existing build dir; if not,
#      a reconfigure is required before building.
#   5. Launch scripts parse cleanly and do not assign to PowerShell reserved
#      automatic variables ($pid, $host, $home, $input, $args, $error,
#      $myInvocation, $psitem, $this).
#   6. Generated + hand-written code must come from the same commit: when
#      -GeneratedSourceDir differs from -SourceDir, both trees' HEAD must
#      match and the generated files must be byte-identical copies.
#   7. Live origin for the mainline build tree: when -SourceDir is the
#      self-contained scratch/vendor_unified tree, the 17 generated parts
#      plus register_functions.cpp and ps2_recompiled_functions.cpp must be
#      byte-identical to vendor/new-ggpo (live import). Stale or regen
#      generated files must fail fast instead of producing a black-screen
#      exe (2026-12-28: scratch/vendor_unified parts CA416D12.. were stale
#      while vendor/new-ggpo parts are 677606D4..).
# Usage: pwsh -NoProfile -File tools/build/prelaunch_check.ps1 `
#   -SourceDir scratch/vendor_unified/PS2Recomp -BuildDir scratch/build/<name> `
#   [-ScriptPaths @('tools/run/launch_runner.ps1')] [-NeedNinja] `
#   [-GeneratedSourceDir <dir>] [-SkipGeneratedCheck]
param(
    [Parameter(Mandatory = $true)][string]$SourceDir,
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [string[]]$ScriptPaths = @(),
    [string]$GeneratedSourceDir = "",
    [string]$LiveGeneratedDir = "",
    [switch]$NeedNinja,
    [switch]$SkipGeneratedCheck
)
$ErrorActionPreference = "Stop"
$ProjectRoot = (Get-Location).Path
if ($SourceDir -notmatch '^[A-Za-z]:\\') { $SourceDir = Join-Path $ProjectRoot $SourceDir }
if ($BuildDir -notmatch '^[A-Za-z]:\\') { $BuildDir = Join-Path $ProjectRoot $BuildDir }
if ($GeneratedSourceDir -and $GeneratedSourceDir -notmatch '^[A-Za-z]:\\') {
    $GeneratedSourceDir = Join-Path $ProjectRoot $GeneratedSourceDir
}
if (-not $GeneratedSourceDir) { $GeneratedSourceDir = $SourceDir }
$failures = New-Object System.Collections.Generic.List[string]
function Fail([string]$msg) { $script:failures.Add($msg) }
# Get-FileHash on large generated files intermittently stalls (observed
# 2026-12-28); compute SHA256 via .NET instead for the live-origin check.
function Get-Sha256Hex([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $hash = $sha.ComputeHash([System.IO.File]::ReadAllBytes($Path))
        return ([System.BitConverter]::ToString($hash) -replace '-', '')
    } finally { $sha.Dispose() }
}

# --- 1. Path length -------------------------------------------------------
$maxLen = 0; $worst = ""
if (Test-Path -LiteralPath $BuildDir) {
    Get-ChildItem -LiteralPath $BuildDir -Recurse -File -ErrorAction SilentlyContinue |
        ForEach-Object { if ($_.FullName.Length -gt $maxLen) { $maxLen = $_.FullName.Length; $worst = $_.FullName } }
}
# Predicted worst FetchContent submodule path (toml11, observed 2026-12-24).
$predicted = Join-Path $BuildDir "_deps\toml11-src\tests\extlib\doctest\examples\combining_the_same_tests_built_differently_in_multiple_shared_objects\test_output\same_tests_multiple_configurations_junit.txt"
if ($predicted.Length -gt $maxLen) { $maxLen = $predicted.Length; $worst = $predicted + " (predicted)" }
if ($maxLen -ge 260) {
    Fail "path length: longest path $maxLen chars (>=260 MAX_PATH): $worst"
} else {
    Write-Output "prelaunch: path length OK (longest $maxLen)"
}

# --- 2 + 6. Required files and same-commit generated code -----------------
$generatedRel = @(
    "ps2xRuntime\include\ps2_recompiled_functions.h",
    "ps2xRuntime\include\ps2_recompiled_stubs.h",
    "ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
)
$generatedParts = @()
if (-not $SkipGeneratedCheck) {
    $failBefore = $failures.Count
    $genDir = Join-Path $SourceDir "ps2xRuntime\src\runner\generated"
    if (Test-Path -LiteralPath $genDir) {
        $generatedParts = @(Get-ChildItem -LiteralPath $genDir -Filter "ps2_recompiled_functions_part_*.cpp" -File |
            Sort-Object Name | Select-Object -ExpandProperty Name)
    }
    $required = @(
        "ps2xRuntime\CMakeLists.txt",
        "ps2xRuntime\src\main.cpp",
        "ps2xRuntime\src\runner\ggpo_nat.h",
        "ps2xRuntime\src\runner\ggpo_nat.cpp",
        "ps2xRuntime\third_party"
    ) + $generatedRel
    foreach ($rel in $required) {
        if (-not (Test-Path -LiteralPath (Join-Path $SourceDir $rel))) {
            Fail "required file missing: $rel (in $SourceDir)"
        }
    }
    if ($generatedParts.Count -lt 17) {
        Fail "generated parts incomplete: $($generatedParts.Count)/17 part files in $genDir"
    }
    # Same-commit rule: generated files must originate from the same HEAD as
    # the hand-written tree they are built with. A linked worktree must
    # declare where its generated files came from; otherwise fail fast.
    $isWorktree = (Test-Path -LiteralPath (Join-Path $SourceDir ".git")) -and
                  (-not (Test-Path -LiteralPath (Join-Path $SourceDir ".git") -PathType Container))
    if ($isWorktree -and -not $PSBoundParameters.ContainsKey("GeneratedSourceDir")) {
        Fail "mixed-commit risk: $SourceDir is a linked worktree; declare -GeneratedSourceDir (origin of the generated files) so same-commit can be verified"
    }
    if ($GeneratedSourceDir -ne $SourceDir) {
        $headA = & git -C $SourceDir rev-parse HEAD 2>$null
        $headB = & git -C $GeneratedSourceDir rev-parse HEAD 2>$null
        if ($LASTEXITCODE -ne 0 -or -not $headA -or -not $headB) {
            Fail "mixed-commit check: cannot resolve HEAD for $SourceDir / $GeneratedSourceDir"
        } elseif ($headA -ne $headB) {
            Fail "mixed-commit: hand-written HEAD $headA ($SourceDir) != generated HEAD $headB ($GeneratedSourceDir); regenerate generated files at $headA or use a whole-commit checkout"
        } else {
            foreach ($rel in $generatedRel + $generatedParts) {
                $srcPath = Join-Path $GeneratedSourceDir $rel
                $dstPath = Join-Path $SourceDir $rel
                if (-not (Test-Path -LiteralPath $srcPath)) {
                    Fail "generated source missing: $rel (in $GeneratedSourceDir)"
                } elseif ((Test-Path -LiteralPath $dstPath) -and
                          ((Get-FileHash -LiteralPath $srcPath).Hash -ne (Get-FileHash -LiteralPath $dstPath).Hash)) {
                    Fail "generated file differs from origin: $rel (copy mismatch)"
                }
            }
            Write-Output "prelaunch: generated files same-commit OK (HEAD $headA)"
        }
    } elseif ($failures.Count -eq $failBefore) {
        Write-Output "prelaunch: required files OK ($($generatedParts.Count) parts)"
    }
    # --- 7. Live origin for the self-contained mainline tree -------------
    if ($GeneratedSourceDir -eq $SourceDir -and $SourceDir -match 'scratch\\vendor_unified') {
        if (-not $LiveGeneratedDir) { $LiveGeneratedDir = Join-Path $ProjectRoot "vendor\new-ggpo\PS2Recomp" }
        elseif ($LiveGeneratedDir -notmatch '^[A-Za-z]:\\') { $LiveGeneratedDir = Join-Path $ProjectRoot $LiveGeneratedDir }
        $liveGenDir = Join-Path $LiveGeneratedDir "ps2xRuntime\src\runner\generated"
        $liveRunner = Join-Path $LiveGeneratedDir "ps2xRuntime\src\runner"
        $liveTargets = @($generatedParts | ForEach-Object { @{ Name = $_; Live = Join-Path $liveGenDir $_; Cand = Join-Path $genDir $_ } }) +
            @(@{ Name = "register_functions.cpp"; Live = Join-Path $liveRunner "register_functions.cpp"; Cand = Join-Path $SourceDir "ps2xRuntime\src\runner\register_functions.cpp" },
              @{ Name = "ps2_recompiled_functions.cpp"; Live = Join-Path $liveRunner "ps2_recompiled_functions.cpp"; Cand = Join-Path $SourceDir "ps2xRuntime\src\runner\ps2_recompiled_functions.cpp" })
        foreach ($t in $liveTargets) {
            if (-not (Test-Path -LiteralPath $t.Live)) {
                Fail "live-origin: live file missing: $($t.Name) (in $liveGenDir)"
            } elseif (-not (Test-Path -LiteralPath $t.Cand)) {
                Fail "live-origin: generated file missing: $($t.Name) (in $genDir)"
            } elseif ((Get-Sha256Hex $t.Live) -ne (Get-Sha256Hex $t.Cand)) {
                Fail "live-origin: generated file differs from vendor/new-ggpo live import: $($t.Name)"
            }
        }
        if ($failures.Count -eq $failBefore) {
            Write-Output "prelaunch: generated live-origin OK ($($liveTargets.Count) files match vendor/new-ggpo)"
        }
    }
} else {
    Write-Output "prelaunch: generated check skipped"
}

# --- 3. Build environment --------------------------------------------------
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { Fail "cmake not found on PATH" }
$vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path -LiteralPath $vcvars)) { Fail "vcvars64.bat not found: $vcvars" }
if ($NeedNinja -and -not (Get-Command ninja -ErrorAction SilentlyContinue)) { Fail "ninja not found on PATH" }
if ($failures.Count -eq 0) { Write-Output "prelaunch: build environment OK" }

# --- 4. GLOB completeness / reconfigure need -------------------------------
$globPatterns = @(
    "src\lib\Kernel\*.cpp",
    "src\runner\*.cpp",
    "src\runner\generated\*.cpp"
)
$cmakeFilesDir = Join-Path $BuildDir "CMakeFiles"
if (Test-Path -LiteralPath $cmakeFilesDir) {
    $buildText = ""
    Get-ChildItem -LiteralPath $cmakeFilesDir -Recurse -File -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -notmatch '\\_deps\\' } |
        ForEach-Object { $buildText += (Get-Content -LiteralPath $_.FullName -Raw -ErrorAction SilentlyContinue) + "`n" }
    $stale = @()
    foreach ($pat in $globPatterns) {
        Get-ChildItem -LiteralPath (Join-Path $SourceDir "ps2xRuntime") -Filter (Split-Path $pat -Leaf) -Recurse -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -match [regex]::Escape((Split-Path $pat -Parent)) } |
            ForEach-Object { if ($buildText -notmatch [regex]::Escape($_.Name)) { $stale += $_.FullName } }
    }
    if ($stale.Count -gt 0) {
        Fail "GLOB stale: $($stale.Count) source file(s) not referenced by existing build dir (reconfigure required): $($stale -join '; ')"
    } else {
        Write-Output "prelaunch: GLOB source list OK"
    }
} else {
    Write-Output "prelaunch: no existing build dir (fresh configure will pick up all sources)"
}

# --- 5. Script parse + reserved-variable scan ------------------------------
$reserved = 'pid|host|home|input|args|error|myInvocation|psitem|this'
foreach ($sp in $ScriptPaths) {
    $full = if ($sp -match '^[A-Za-z]:\\') { $sp } else { Join-Path $ProjectRoot $sp }
    if ($full -match '(?i)[\\/]docs[\\/]ai[\\/]tmp[\\/]') {
        Fail "script must not live in docs/ai/tmp/ (long-term scripts belong in tools/): $sp"
        continue
    }
    if (-not (Test-Path -LiteralPath $full)) { Fail "script missing: $sp"; continue }
    $tokens = $null; $errors = $null
    [System.Management.Automation.Language.Parser]::ParseFile($full, [ref]$tokens, [ref]$errors) | Out-Null
    if ($errors.Count -gt 0) {
        foreach ($e in $errors) { Fail "script parse error: $sp line $($e.Extent.StartLineNumber): $($e.Message)" }
    }
    $lines = [System.IO.File]::ReadAllLines($full)
    for ($i = 0; $i -lt $lines.Length; $i++) {
        if ($lines[$i] -match ('\$(' + $reserved + ')\s*(=|\bin\b)')) {
            Fail "script static error: $sp line $($i + 1): assignment to reserved automatic variable $($Matches[1])"
        }
    }
    if ($errors.Count -eq 0) { Write-Output "prelaunch: script OK: $sp" }
}

if ($failures.Count -gt 0) {
    Write-Error ("prelaunch check FAILED:`n" + ($failures | ForEach-Object { "- $_" } | Out-String))
    exit 1
}
Write-Output "prelaunch check: PASS"
exit 0
