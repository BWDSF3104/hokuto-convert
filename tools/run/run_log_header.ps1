<#
.SYNOPSIS
    Prints a provenance header block for run logs (preventive gate 5, 2026-12-14).
.DESCRIPTION
    Emits the header to stdout AND (deterministically) to a side file under
    scratch/run_headers/. Rationale: stdout chaining through background_build
    -Command was NOT captured on the first attempt (2026-12-14 ggpo_b114_run);
    the side file is the reliable provenance record - reference it in the run's
    task record.
    Header content: profile name, host, time, exe path + sha256 + size/mtime,
    manifest id/class/flagcheck/vendor+main HEAD (sidecar manifest when present,
    otherwise allowlist reference), exe gate classification verdict.
#>
param(
    [Parameter(Mandatory)][string]$ProfileName,
    [Parameter(Mandatory)][string]$ExePath,
    [string]$Extra = "",
    [string]$OutFile = ""
)
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
if ($ExePath -notmatch '^[A-Za-z]:[\\/]') { $ExePath = Join-Path $root $ExePath }
if (-not $OutFile) {
    $hdrDir = Join-Path $root "scratch\run_headers"
    New-Item -ItemType Directory -Force $hdrDir | Out-Null
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $safe = ($ProfileName -replace '[^A-Za-z0-9_.-]', '_')
    $OutFile = Join-Path $hdrDir "$safe-$stamp.log"
}

$lines = New-Object System.Collections.Generic.List[string]
function Emit([string]$Text) { $script:lines.Add($Text); Write-Output $Text }

Emit "=== run header (gate 5) ==="
Emit "profile_name: $ProfileName"
Emit "host: $env:COMPUTERNAME"
Emit "time: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss zzz')"
if (Test-Path -LiteralPath $ExePath) {
    $exe = Get-Item -LiteralPath $ExePath
    $hash = (Get-FileHash -LiteralPath $ExePath -Algorithm SHA256).Hash
    Emit "exe_path: $ExePath"
    Emit "exe_sha256: $hash"
    Emit "exe_size: $($exe.Length)  exe_mtime: $($exe.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))"
    $sidecar = Join-Path $exe.DirectoryName "ps2EntryRunner.manifest.json"
    if (Test-Path -LiteralPath $sidecar) {
        $man = Get-Content -LiteralPath $sidecar -Raw | ConvertFrom-Json
        Emit "manifest_id: $($man.manifest_id)"
        Emit "manifest_class: $($man.class)"
        Emit "flagcheck_pass: $($man.flagcheck.pass)"
        Emit "vendor_head: $($man.vendor.head)"
        Emit "main_head: $($man.main.head)"
    } else {
        Emit "manifest_id: (none - pre-manifest exe; verified via tools/build/verified_release_exes.json allowlist)"
    }
    & python (Join-Path $root "tools\build\check_run_exe.py") -ExePath $ExePath
    Emit "exe_gate_exit: $LASTEXITCODE (0=RELEASE_OK 3=DEV 4=UNKNOWN)"
} else {
    Emit "exe_path: $ExePath (MISSING)"
}
if ($Extra) { Emit "extra: $Extra" }
Emit "=== end run header ==="

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllLines($OutFile, $lines, $utf8NoBom)
Write-Output "side_file: $OutFile"