param(
    [int]$DurationSeconds = 21600,
    [int]$IntervalSeconds = 10,
    [string]$OutputCsv = "scratch/ninja_review_dev_noltcg_build_1_metrics.csv",
    [string]$StatusFile = "scratch/ninja_review_dev_noltcg_build_1.status"
)

$ErrorActionPreference = "Stop"
$Utf8NoBom = [System.Text.UTF8Encoding]::new($false)
$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\..\.."))

if (-not [System.IO.Path]::IsPathRooted($OutputCsv)) { $OutputCsv = Join-Path $ProjectRoot $OutputCsv }
if (-not [System.IO.Path]::IsPathRooted($StatusFile)) { $StatusFile = Join-Path $ProjectRoot $StatusFile }

$parent = Split-Path -Parent $OutputCsv
if ($parent -and -not (Test-Path -LiteralPath $parent)) {
    New-Item -ItemType Directory -Force -Path $parent | Out-Null
}

[System.IO.File]::WriteAllText($OutputCsv, "timestamp,cl_count,link_count,ninja_count,total_cl_mb,max_cl_mb,peak_total_mb,peak_max_cl_mb,peak_cl_count`r`n", $Utf8NoBom)

$start = Get-Date
$end = $start.AddSeconds($DurationSeconds)
$peakTotalMl = [long]0
$peakMaxMl = [long]0
$peakClCount = 0
$peakLinkCount = 0
$peakNinjaCount = 0

while ((Get-Date) -lt $end) {
    $clCount = 0
    $linkCount = 0
    $ninjaCount = 0
    $totalClBytes = [long]0
    $maxClBytes = [long]0

    foreach ($proc in @(Get-Process -ErrorAction SilentlyContinue)) {
        $name = $proc.ProcessName.ToLowerInvariant()
        $ws = [long]0
        try { $ws = $proc.WorkingSet64 } catch { $ws = [long]0 }

        if ($name -eq "cl") {
            $clCount++
            $totalClBytes += $ws
            if ($ws -gt $maxClBytes) { $maxClBytes = $ws }
        } elseif ($name -eq "link") {
            $linkCount++
        } elseif ($name -eq "ninja") {
            $ninjaCount++
        }
    }

    $totalClMl = [math]::Round($totalClBytes / 1MB, 1)
    $maxClMl = [math]::Round($maxClBytes / 1MB, 1)
    if ($totalClBytes -gt $peakTotalMl) { $peakTotalMl = $totalClBytes }
    if ($maxClBytes -gt $peakMaxMl) { $peakMaxMl = $maxClBytes }
    if ($clCount -gt $peakClCount) { $peakClCount = $clCount }
    if ($linkCount -gt $peakLinkCount) { $peakLinkCount = $linkCount }
    if ($ninjaCount -gt $peakNinjaCount) { $peakNinjaCount = $ninjaCount }

    $peakTotalMlVal = [math]::Round($peakTotalMl / 1MB, 1)
    $peakMaxMlVal = [math]::Round($peakMaxMl / 1MB, 1)
    $row = @(
        (Get-Date -Format "yyyy-MM-dd HH:mm:ss"),
        $clCount,
        $linkCount,
        $ninjaCount,
        $totalClMl,
        $maxClMl,
        $peakTotalMlVal,
        $peakMaxMlVal,
        $peakClCount
    ) -join ","
    [System.IO.File]::AppendAllText($OutputCsv, "$row`r`n", $Utf8NoBom)

    if (Test-Path -LiteralPath $StatusFile) {
        try {
            $status = [System.IO.File]::ReadAllText($StatusFile).Trim()
            if ($status -match "^exit:") { break }
        } catch {}
    }

    Start-Sleep -Seconds $IntervalSeconds
}

$summary = @(
    "timestamp",
    "peak_cl_count",
    "peak_link_count",
    "peak_ninja_count",
    "peak_total_cl_mb",
    "peak_max_cl_mb"
) -join ","
$summaryRow = @(
    (Get-Date -Format "yyyy-MM-dd HH:mm:ss"),
    $peakClCount,
    $peakLinkCount,
    $peakNinjaCount,
    [math]::Round($peakTotalMl / 1MB, 1),
    [math]::Round($peakMaxMl / 1MB, 1)
) -join ","
[System.IO.File]::AppendAllText($OutputCsv, "$summary`r`n$summaryRow`r`n", $Utf8NoBom)
