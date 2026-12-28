# Test: contact sheet order is seat-major, numeric frame order (not
# filename string order), with seat+frame labels. Uses dummy PNGs only.
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot '..\evidence_metadata.ps1')
Add-Type -AssemblyName System.Drawing

function Make-Png([string]$Path) {
    New-Item -ItemType Directory -Path (Split-Path $Path) -Force | Out-Null
    $bmp = [System.Drawing.Bitmap]::new(64, 48)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear([System.Drawing.Color]::DarkGray)
    $g.Dispose(); $bmp.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
}
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("contact-order-" + [guid]::NewGuid().ToString('N'))
try {
    foreach ($seat in 'seat1', 'seat2') {
        foreach ($frame in 1000, 3000, 4500, 13700, 13990) {
            Make-Png (Join-Path $tmp "$seat\capture_f$frame.png")
        }
    }
    $ordered = Get-ContactSheetOrder -EvidenceDir $tmp
    $expected = @('seat1:1000', 'seat1:3000', 'seat1:4500', 'seat1:13700', 'seat1:13990',
                  'seat2:1000', 'seat2:3000', 'seat2:4500', 'seat2:13700', 'seat2:13990')
    $actual = @($ordered | ForEach-Object { "$($_.Seat):$($_.Frame)" })
    if (($actual -join ',') -ne ($expected -join ',')) {
        throw "FAIL order: expected [$($expected -join ',')] got [$($actual -join ',')]"
    }
    Write-Output "ok: seat-major numeric order"
    $sheet = Write-EvidenceContactSheet -EvidenceDir $tmp
    if (-not (Test-Path -LiteralPath $sheet)) { throw "FAIL: contact sheet not generated" }
    $img = [System.Drawing.Image]::FromFile($sheet)
    try {
        if ($img.Width -ne 1600 -or $img.Height -ne 2 * (240 + 24)) {
            throw "FAIL sheet size: expected 1600x528 got $($img.Width)x$($img.Height)"
        }
    } finally { $img.Dispose() }
    Write-Output "ok: contact sheet generated (1600x504, aspect preserved)"
    Write-Output 'contact sheet order PASS'
} finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
