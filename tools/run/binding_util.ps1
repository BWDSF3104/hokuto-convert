<#
.SYNOPSIS
    Shared helpers for run_binding.json (design v6 condition 4).
.DESCRIPTION
    Dot-source from checkpoint_register.ps1 / checkpoint_verify.ps1 /
    promotion_check.ps1. binding_hash is the SHA256 of the UTF-8 bytes of
    ConvertTo-Json -Depth 6 of the binding object WITHOUT the binding_hash
    property, in the property order stored on disk. Recomputation parses
    the file, removes binding_hash, and re-serializes with the same depth,
    so a binding written by ggpo_battle_visual_run.ps1 round-trips here.
    Observation only: no file is written by these helpers.
#>

function Get-BindingHash([object]$bindingWithoutHash) {
    $json = $bindingWithoutHash | ConvertTo-Json -Depth 6
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($json)
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { return ([System.BitConverter]::ToString($sha.ComputeHash($bytes)) -replace '-', '') }
    finally { $sha.Dispose() }
}

function Get-FileHashInfo([string]$path) {
    $item = Get-Item -LiteralPath $path
    return [ordered]@{ sha256 = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash; size = $item.Length }
}

function Get-BindingRecomputedHash([string]$bindingPath) {
    if (-not (Test-Path -LiteralPath $bindingPath)) { return $null }
    $binding = Get-Content -LiteralPath $bindingPath -Raw | ConvertFrom-Json
    if ($binding.PSObject.Properties.Name -notcontains "binding_hash") { return $null }
    $ordered = [ordered]@{}
    foreach ($prop in $binding.PSObject.Properties) {
        if ($prop.Name -ne "binding_hash") { $ordered[$prop.Name] = $prop.Value }
    }
    return Get-BindingHash $ordered
}

function Test-BindingFile([string]$evidenceDir) {
    # Returns the parsed binding when it exists, its binding_hash recomputes,
    # and the file-hash fields match the evidence files on disk; otherwise
    # $null. Callers must FAIL on $null.
    $bindingPath = Join-Path $evidenceDir "run_binding.json"
    if (-not (Test-Path -LiteralPath $bindingPath)) { return $null }
    $binding = Get-Content -LiteralPath $bindingPath -Raw | ConvertFrom-Json
    $recomputed = Get-BindingRecomputedHash $bindingPath
    if (-not ($recomputed -and $recomputed -eq $binding.binding_hash)) { return $null }
    $manifestPath = Join-Path $evidenceDir "manifest.json"
    $gatePath = Join-Path $evidenceDir "gate_result.json"
    $summaryPath = Join-Path $evidenceDir "run_summary.json"
    foreach ($pair in @(@($binding.manifest_sha256, $manifestPath), @($binding.gate_result_sha256, $gatePath), @($binding.run_summary_sha256, $summaryPath))) {
        if (-not (Test-Path -LiteralPath $pair[1]) -or (Get-FileHash -LiteralPath $pair[1] -Algorithm SHA256).Hash -ne $pair[0]) { return $null }
    }
    if ((Test-Path -LiteralPath $manifestPath)) {
        $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        if ([string]$manifest.exe.sha256 -ne [string]$binding.exe_sha256) { return $null }
        if ([string]$manifest.run_id -ne [string]$binding.run_id) { return $null }
    }
    return $binding
}
