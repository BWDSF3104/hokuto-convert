# verify_zip_identity.ps1 - extract the distributable zip to a temp dir and
# compare every file (relative path + SHA256) against the assembled package
# folder. Read-only w.r.t. the package; writes only under the temp extract dir.
# Usage: pwsh -NoProfile -File verify_zip_identity.ps1 -PkgDir <dir> -ZipPath <zip> [-ExtractDir <dir>]
param(
    [Parameter(Mandatory = $true)][string]$PkgDir,
    [Parameter(Mandatory = $true)][string]$ZipPath,
    [string]$ExtractDir = ""
)
$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8
# Resolve to absolute paths: Get-FileMap derives relative keys via Substring
# against the root length, which corrupts keys when a relative -PkgDir is passed
# (2026-12-16 flip verification false-FAIL: every file reported MISSING/EXTRA).
$PkgDir = (Resolve-Path -LiteralPath $PkgDir).Path
$ZipPath = (Resolve-Path -LiteralPath $ZipPath).Path
Add-Type -AssemblyName System.IO.Compression.FileSystem

if (-not $ExtractDir) {
    $ExtractDir = Join-Path $env:TEMP ("kilo\pkg_extract_" + (Get-Date -Format "yyyyMMdd_HHmmss"))
}
if (Test-Path -LiteralPath $ExtractDir) { throw "extract dir already exists: $ExtractDir" }
New-Item -ItemType Directory -Path $ExtractDir -Force | Out-Null

$zip = [System.IO.Compression.ZipFile]::OpenRead($ZipPath)
# Count FILE entries only: CreateFromDirectory also stores directory entries
# (trailing-slash names, e.g. empty dirs like mc0/mc1), which are structural
# and not comparable 1:1 against files on disk.
$entryCount = @($zip.Entries | Where-Object { -not $_.FullName.EndsWith('/') }).Count
$dirEntryCount = @($zip.Entries | Where-Object { $_.FullName.EndsWith('/') }).Count
$zip.Dispose()
Write-Output "zip_file_entries=$entryCount zip_dir_entries=$dirEntryCount"

[System.IO.Compression.ZipFile]::ExtractToDirectory($ZipPath, $ExtractDir)
Write-Output "extracted_to=$ExtractDir"

function Get-FileMap([string]$root) {
    $map = @{}
    Get-ChildItem -LiteralPath $root -Recurse -File | ForEach-Object {
        $rel = $_.FullName.Substring($root.Length + 1)
        $map[$rel] = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
    }
    return $map
}

$src = Get-FileMap $PkgDir
$dst = Get-FileMap $ExtractDir
Write-Output ("pkg_files={0} extracted_files={1}" -f $src.Count, $dst.Count)

$fail = 0
foreach ($k in $src.Keys) {
    if (-not $dst.ContainsKey($k)) { Write-Output "MISSING_IN_ZIP $k"; $fail++; continue }
    if ($src[$k] -ne $dst[$k]) { Write-Output "HASH_MISMATCH $k"; $fail++ }
}
foreach ($k in $dst.Keys) {
    if (-not $src.ContainsKey($k)) { Write-Output "EXTRA_IN_ZIP $k"; $fail++ }
}
if ($fail -eq 0 -and $src.Count -eq $dst.Count -and $src.Count -eq $entryCount) {
    Write-Output "zip_identity=ALL_MATCH files=$($src.Count)"
    exit 0
}
Write-Output "zip_identity=FAIL mismatches=$fail"
exit 1
