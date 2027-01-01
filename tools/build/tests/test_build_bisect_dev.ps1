# Tests for tools/build/build_bisect_dev.ps1 (parse + fail-fast only).
# Run from the repo root: pwsh -NoProfile -File tools/build/tests/test_build_bisect_dev.ps1
$ErrorActionPreference = "Stop"
$Script = Join-Path $PSScriptRoot "..\build_bisect_dev.ps1"
$tokens = $null; $errors = $null
[System.Management.Automation.Language.Parser]::ParseFile((Resolve-Path $Script).Path, [ref]$tokens, [ref]$errors) | Out-Null
if ($errors.Count -gt 0) { throw "parse errors: $($errors[0].Message)" }
Write-Output "PASS: parse"
# Missing mandatory inputs must fail fast before any copy/build.
$out = & pwsh -NoProfile -File $Script -SourceDir "docs/ai/tmp/no_such_worktree" -BuildDir "scratch/build/no_such_build" -PartsDir "docs/ai/tmp/no_such_parts" -RegenOutDir "docs/ai/tmp/no_such_regen" 2>&1
if ($LASTEXITCODE -eq 0) { throw "expected non-zero exit for missing inputs" }
$text = $out -join "`n"
if ($text -notmatch 'missing required input') { throw "expected fail-fast message, got: $text" }
Write-Output "PASS: fail-fast on missing inputs"
Write-Output "ALL PASS"
