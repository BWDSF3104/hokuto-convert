$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$helper = Join-Path $root "tools\run\extracted_hash_check.ps1"
$failed = @()
function Assert([bool]$Condition, [string]$Name) {
    if ($Condition) { Write-Output "PASS: $Name" } else { Write-Output "FAIL: $Name"; $script:failed += $Name }
}
$tokens = $null; $errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile($helper, [ref]$tokens, [ref]$errors)
Assert ($errors.Count -eq 0) "syntax parse: $helper"
. $helper
$goodDir = Join-Path $root "scratch\extracted"
if (Test-Path -LiteralPath $goodDir) {
    try { Assert-ExtractedHashes -ExtractedDir $goodDir; Assert $true "known-good extracted passes" } catch { Assert $false "known-good extracted passes" }
} else { Write-Output "SKIP: local extracted missing" }
$badDir = Join-Path $env:TEMP "extracted_hash_test_$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $badDir -Force | Out-Null
try { Assert-ExtractedHashes -ExtractedDir $badDir; Assert $false "incomplete extracted rejected" } catch { Assert $true "incomplete extracted rejected" }
if ($failed.Count -eq 0) { Write-Output "RESULT=ALL PASS" } else { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
