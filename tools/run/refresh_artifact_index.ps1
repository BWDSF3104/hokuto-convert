[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$EvidenceDir = "",
    [string]$EvidenceSlug = "",
    [string]$IndexScript = "",
    [switch]$Help
)

if ($Help) { Get-Help $PSCommandPath; exit 0 }
$ErrorActionPreference = "Stop"
$defaultRoot = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
$root = if ($Root) {
    if ([System.IO.Path]::IsPathRooted($Root)) { $Root } else { Join-Path (Get-Location).Path $Root }
} else { $defaultRoot }
if (-not (Test-Path -LiteralPath $root -PathType Container)) {
    Write-Output "artifact-index-refresh: root missing: $root"
    exit 2
}
$root = (Resolve-Path -LiteralPath $root).Path
$indexFull = if ($IndexScript) {
    if ([System.IO.Path]::IsPathRooted($IndexScript)) { $IndexScript } else { Join-Path $root $IndexScript }
} else { Join-Path $root "tools\analysis\artifact_index.py" }
if (-not (Test-Path -LiteralPath $indexFull -PathType Leaf)) {
    Write-Output "artifact-index-refresh: index script missing: $indexFull"
    exit 2
}

try {
    $source = ""
    $slug = $EvidenceSlug
    if ($EvidenceDir) {
        $source = if ([System.IO.Path]::IsPathRooted($EvidenceDir)) { $EvidenceDir } else { Join-Path $root $EvidenceDir }
        if (-not $slug) { $slug = Split-Path -Leaf $source }
    } elseif ($slug) {
        $source = Join-Path $root (Join-Path "evidence" $slug)
    }

    if ($source) {
        if (-not (Test-Path -LiteralPath $source -PathType Container)) {
            Write-Output "artifact-index-refresh: evidence source missing: $source"
            exit 2
        }
        $source = [System.IO.Path]::GetFullPath($source)
        if (-not $slug) { $slug = Split-Path -Leaf $source }
        $destination = Join-Path $root "evidence" $slug
        $sourceFull = [System.IO.Path]::GetFullPath($source)
        $destinationFull = [System.IO.Path]::GetFullPath($destination)
        if (-not $sourceFull.Equals($destinationFull, [System.StringComparison]::OrdinalIgnoreCase)) {
            if (Test-Path -LiteralPath $destination) {
                Write-Output "artifact-index-refresh: destination exists; refusing overwrite: $destination"
                exit 3
            }
            $parent = Split-Path -Parent $destination
            if (-not (Test-Path -LiteralPath $parent)) {
                New-Item -ItemType Directory -Path $parent -Force | Out-Null
            }
            & robocopy $source $destination /E /COPY:DAT /R:1 /W:1 /NP /NFL /NDL
            $copyExit = $LASTEXITCODE
            if ($copyExit -ge 8) {
                Write-Output "artifact-index-refresh: robocopy failed exit=$copyExit source=$source destination=$destination"
                exit $copyExit
            }
            if (-not (Test-Path -LiteralPath $destination -PathType Container)) {
                Write-Output "artifact-index-refresh: copy did not create destination: $destination"
                exit 4
            }
            Write-Output "artifact-index-refresh: copied source=$source destination=$destination"
        }
    }

    & python $indexFull --root $root
    $indexExit = $LASTEXITCODE
    if ($indexExit -ne 0) {
        Write-Output "artifact-index-refresh: index failed exit=$indexExit root=$root"
        exit $indexExit
    }
    Write-Output "artifact-index-refresh: OK root=$root evidence=$slug"
    exit 0
} catch {
    Write-Output "artifact-index-refresh: FAIL $($_.Exception.Message)"
    exit 1
}
