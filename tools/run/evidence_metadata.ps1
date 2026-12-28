# Orders captures by seat, then by numeric frame number (string sort put
# f13700 before f3000). Dense evidence is sampled per seat (first 50
# frames each, total 100) so both seats stay visible.
function Get-ContactSheetOrder {
    param([string]$EvidenceDir)
    $files = @(Get-ChildItem -LiteralPath $EvidenceDir -Recurse -Filter "capture_*.png" -ErrorAction SilentlyContinue)
    if ($files.Count -eq 0) { return @() }
    $parsed = foreach ($f in $files) {
        $seat = Split-Path -Leaf (Split-Path -Parent $f.FullName)
        $frame = if ($f.BaseName -match '^capture_f(\d+)$') { [int]$Matches[1] } else { -1 }
        [pscustomobject]@{ File = $f; Seat = $seat; Frame = $frame }
    }
    $ordered = @($parsed | Sort-Object { $_.Seat }, { $_.Frame })
    if ($ordered.Count -gt 100) {
        $sampled = @()
        foreach ($group in ($ordered | Group-Object Seat)) {
            $sampled += @($group.Group | Select-Object -First 50)
        }
        $ordered = @($sampled | Sort-Object { $_.Seat }, { $_.Frame })
    }
    return $ordered
}

function Write-EvidenceContactSheet {
    param([string]$EvidenceDir)
    Add-Type -AssemblyName System.Drawing
    $ordered = Get-ContactSheetOrder -EvidenceDir $EvidenceDir
    if ($ordered.Count -eq 0) { return $null }
    $files = @($ordered | ForEach-Object { $_.File })
    $thumbWidth = 320
    $firstImage = [System.Drawing.Image]::FromFile($files[0].FullName)
    try {
        $thumbHeight = [int][Math]::Round($thumbWidth * $firstImage.Height / [double]$firstImage.Width)
    } finally {
        $firstImage.Dispose()
    }
    $labelHeight = 24
    $columns = 5
    $rows = [int][Math]::Ceiling($files.Count / [double]$columns)
    $sheetWidth = $columns * $thumbWidth
    $sheetHeight = $rows * ($thumbHeight + $labelHeight)
    $sheet = [System.Drawing.Bitmap]::new($sheetWidth, $sheetHeight)
    $graphics = [System.Drawing.Graphics]::FromImage($sheet)
    $font = [System.Drawing.Font]::new("Arial", 10)
    try {
        $graphics.Clear([System.Drawing.Color]::White)
        for ($i = 0; $i -lt $files.Count; $i++) {
            $image = [System.Drawing.Image]::FromFile($files[$i].FullName)
            try {
                $x = ($i % $columns) * $thumbWidth
                $y = [int]($i / $columns) * ($thumbHeight + $labelHeight)
                $rectangle = [System.Drawing.Rectangle]::new($x, $y, $thumbWidth, $thumbHeight)
                $graphics.DrawImage($image, $rectangle)
                $graphics.DrawString("$($ordered[$i].Seat) f$($ordered[$i].Frame)", $font, [System.Drawing.Brushes]::Black, [float]($x + 4), [float]($y + $thumbHeight + 4))
            } finally {
                $image.Dispose()
            }
        }
        $path = Join-Path $EvidenceDir "contact_sheet.png"
        $sheet.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
        $check = [System.Drawing.Image]::FromFile($path)
        try {
            if ($check.Width -ne $sheetWidth -or $check.Height -ne $sheetHeight) {
                throw "contact sheet aspect validation failed: expected ${sheetWidth}x${sheetHeight}, got $($check.Width)x$($check.Height)"
            }
        } finally {
            $check.Dispose()
        }
        return $path
    } finally {
        $font.Dispose()
        $graphics.Dispose()
        $sheet.Dispose()
    }
}

function Assert-EvidenceConditions {
    param([Parameter(Mandatory = $true)][object]$Conditions)
    $missing = @()
    if ([string]::IsNullOrWhiteSpace([string]$Conditions.run_id)) { $missing += "run_id" }
    if ([string]::IsNullOrWhiteSpace([string]$Conditions.mode)) { $missing += "mode" }
    if ([string]::IsNullOrWhiteSpace([string]$Conditions.source_state.commit)) { $missing += "source_state.commit" }
    if ([string]::IsNullOrWhiteSpace([string]$Conditions.source_state.date)) { $missing += "source_state.date" }
    if ([string]::IsNullOrWhiteSpace([string]$Conditions.exe.path)) { $missing += "exe.path" }
    if ([string]$Conditions.exe.sha256 -notmatch '^[0-9A-Fa-f]{64}$') { $missing += "exe.sha256" }
    if (-not $Conditions.capture_conditions.frames -or @($Conditions.capture_conditions.frames).Count -lt 3) { $missing += "capture_conditions.frames" }
    if (-not $Conditions.capture_conditions.target_frames) { $missing += "capture_conditions.target_frames" }
    if ([string]$Conditions.inputs.p1_sha256 -notmatch '^[0-9A-Fa-f]{64}$') { $missing += "inputs.p1_sha256" }
    if ([string]$Conditions.inputs.p2_sha256 -notmatch '^[0-9A-Fa-f]{64}$') { $missing += "inputs.p2_sha256" }
    if ($missing.Count -gt 0) { throw "evidence conditions incomplete: $($missing -join ', ')" }
}

function Write-EvidenceMetadata {
    param(
        [Parameter(Mandatory = $true)][string]$EvidenceDir,
        [Parameter(Mandatory = $true)][object]$Conditions,
        [ValidateSet("pending", "normal", "abnormal", "FAIL")][string]$Judgment = "pending",
        [switch]$Initialize,
        [switch]$Finalize
    )
    $ErrorActionPreference = "Stop"
    if ($Initialize -and $Finalize) { throw "Initialize and Finalize are mutually exclusive" }
    if (-not $Initialize -and -not $Finalize) { throw "Initialize or Finalize is required" }
    $manifestPath = Join-Path $EvidenceDir "manifest.json"
    $existing = $null
    if (Test-Path -LiteralPath $manifestPath) {
        $existing = [System.IO.File]::ReadAllText($manifestPath) | ConvertFrom-Json
    }
    if ($Finalize) {
        if ($null -eq $existing -or [string]$existing.evidence_schema -ne "2") {
            throw "refusing to rewrite evidence without evidence_schema=2: $EvidenceDir"
        }
    } elseif ($null -ne $existing) {
        $expectedRunId = [string]$Conditions.run_id
        if ([string]::IsNullOrWhiteSpace($expectedRunId) -or [string]$existing.run_id -ne $expectedRunId) {
            throw "refusing to initialize an existing evidence manifest: $EvidenceDir"
        }
        if ([string]$existing.evidence_schema -eq "2") { throw "evidence schema is already initialized: $EvidenceDir" }
    }
    if ($Finalize) { Assert-EvidenceConditions -Conditions $Conditions }
    $manifest = [ordered]@{}
    if ($null -ne $existing) {
        foreach ($property in $existing.PSObject.Properties) { $manifest[$property.Name] = $property.Value }
    }
    foreach ($key in $Conditions.Keys) { $manifest[$key] = $Conditions[$key] }
    $manifest.evidence_schema = 2
    $manifest.judgment = $Judgment
    if ($Finalize) {
        $manifest.judgment_at = (Get-Date).ToString("o")
        $manifest.judgment_method = if ($Judgment -in @("normal", "abnormal")) { "main-session-direct-image-review" } elseif ($Judgment -eq "FAIL") { "mechanical-gate" } else { "awaiting-image-review" }
    }
    $utf8 = [System.Text.UTF8Encoding]::new($false)
    [System.IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 8) + "`r`n", $utf8)
    $sheet = Write-EvidenceContactSheet -EvidenceDir $EvidenceDir
    $source = $Conditions.source_state
    $exe = $Conditions.exe
    $capture = $Conditions.capture_conditions
    $seat = $Conditions.seat_configuration
    $inputs = $Conditions.inputs
    $lines = @(
        "mode=$($Conditions.mode)",
        "judgment=$Judgment",
        "source_commit=$($source.commit)",
        "source_date=$($source.date)",
        "source_tree=$($source.tree)",
        "exe=$($exe.path)",
        "exe_sha256=$($exe.sha256)",
        "capture_frames=$($capture.frames -join ',')",
        "capture_count=$($capture.count)",
        "capture_method=$($capture.method)",
        "target_frames=$($capture.target_frames)",
        "seat_configuration=$($seat | ConvertTo-Json -Compress)",
        "inputs=$([ordered]@{ p1_file = $inputs.p1_file; p1_sha256 = $inputs.p1_sha256; p2_file = $inputs.p2_file; p2_sha256 = $inputs.p2_sha256 } | ConvertTo-Json -Compress)",
        "contact_sheet=$(if ($sheet) { Split-Path $sheet -Leaf } else { 'not_generated' })",
        "evidence_dir=$EvidenceDir"
    )
    [System.IO.File]::WriteAllText((Join-Path $EvidenceDir "summary.txt"), ($lines -join "`r`n") + "`r`n", $utf8)
    Write-Output "evidence-metadata: schema=2 judgment=$Judgment summary=$(Join-Path $EvidenceDir 'summary.txt') contact_sheet=$(if ($sheet) { Split-Path $sheet -Leaf } else { 'not_generated' })"
}
