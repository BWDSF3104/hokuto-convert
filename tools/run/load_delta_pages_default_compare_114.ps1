# Default-condition ON/OFF load comparison (2026-12-28).
# Same scenario as load_delta_pages_measure_114.ps1 except BASE_INTERVAL=10
# (default). -DeltaOn switches PS2X_LOAD_DELTA_PAGES on/off.
param([switch]$DeltaOn, [string]$Tag = "default",
      [int]$TargetFrames = 24000, [int]$TimeoutMs = 2400000)
$ErrorActionPreference = "Stop"
$minTimeoutMs = [int]($TargetFrames / 12.6 * 1000.0 * 1.2)
if ($TimeoutMs -lt $minTimeoutMs) {
    throw "preflight FAIL: TimeoutMs=$TimeoutMs < required $minTimeoutMs ms"
}
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe"
$asset = Join-Path $root "scratch\runs\vs2p\asset_4400_vs2p_p2.bin"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('alt1', (Join-Path $root 'docs\ai\tmp\alt_p1.txt')), @('alt2', (Join-Path $root 'docs\ai\tmp\alt_p2.txt')), @('launcher', $launcher))) {
    if (-not (Test-Path -LiteralPath $req[1])) { throw "missing $($req[0]): $($req[1])" }
}
$m = Get-Content -Raw -LiteralPath (Join-Path (Split-Path $exe) "ps2EntryRunner.manifest.json") | ConvertFrom-Json
if ($m.flagcheck -and -not $m.flagcheck.pass) { throw "flagcheck FAIL in sidecar manifest" }
Write-Output "manifest OK vendor=$($m.vendor.head) generated=$($m.generated.aggregate_sha256)"
if ($DeltaOn) { $env:PS2X_LOAD_DELTA_PAGES = "1" } else { Remove-Item -Path "env:PS2X_LOAD_DELTA_PAGES" -ErrorAction SilentlyContinue }
$env:PS2X_GGPO_FRAME_DELAY = "0"
$env:PS2X_GGPO_BASE_INTERVAL = "10"
$env:PS2X_LOAD_PROF = "1"
$env:PS2X_ONLINE_INPUT_LOG = "1"
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '4400', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', "$TimeoutMs", '-ConnectTimeoutMs', '600000')
$aa1 = $common + @('-Seat', '1', '-InputScriptFile', (Join-Path $root 'docs\ai\tmp\alt_p1.txt'), '-LogPrefix', "load_delta_default_${Tag}_seat1")
$aa2 = $common + @('-Seat', '2', '-InputScriptFile', (Join-Path $root 'docs\ai\tmp\alt_p2.txt'), '-LogPrefix', "load_delta_default_${Tag}_seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
$p1.WaitForExit(); $p2.WaitForExit()
$outDir = Join-Path $root "scratch\load_delta_default_$Tag"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$allLines = @()
foreach ($seat in 1, 2) {
    $errLog = Join-Path $root "scratch\load_delta_default_${Tag}_seat${seat}_err.log"
    $text = Get-Content -Raw -LiteralPath $errLog
    if ($text -notmatch "\[online\] loop end frames=$TargetFrames ") { throw "seat ${seat}: loop end frames=$TargetFrames missing" }
    $allLines += "===== seat ${seat} ====="
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[ggpo:timing\] (load|step|save) ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[rdram-dirty-pages\] ' | ForEach-Object { $_.Line }
    Write-Output "seat ${seat}: loop end OK"
}
$summary = Join-Path $outDir "summary.txt"
Set-Content -LiteralPath $summary -Value $allLines -Encoding UTF8
Write-Output "summary written: $summary"
