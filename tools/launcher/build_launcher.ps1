<#
.SYNOPSIS
    Compile tools/launcher/Launcher.cs into the distribution launcher exe
    (HokutoLauncher.exe) with the .NET Framework csc.
.DESCRIPTION
    Single-file C# compile (C# 5 syntax; .NET Framework 4.x built into
    Windows - no extra runtime on the target machine, user decision
    2026-12-16: the release package includes a launcher). References:
    System.Core (HashSet), System.Drawing, System.Windows.Forms. Output:
    scratch/launcher/HokutoLauncher.exe (repo-untracked scratch; the dist
    packaging step tools/dist/package_online.ps1 copies it into the package).
    Called directly or from package_online.ps1.
.PARAMETER Source
    Launcher source file (default tools/launcher/Launcher.cs).
.PARAMETER OutDir
    Output directory under the repo root (default scratch/launcher).
.PARAMETER ExeName
    Output exe name (default HokutoLauncher.exe).
.LINK
    docs/ai/reference/dist-packaging.md
#>
[CmdletBinding()]
param(
    [string]$Source = "tools/launcher/Launcher.cs",
    [string]$OutDir = "scratch/launcher",
    [string]$ExeName = "HokutoLauncher.exe"
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location $root
# Resolve to an absolute, backslash-normalized path: the legacy csc.exe did
# not accept the relative slash path reliably (CS1504 with the directory part
# dropped), so pass an absolute path explicitly.
$srcFull = [System.IO.Path]::GetFullPath((Join-Path $root $Source))
if (-not (Test-Path -LiteralPath $srcFull)) {
    Write-Output "launcher build: source missing: $srcFull"
    exit 2
}
$csc = Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if (-not (Test-Path -LiteralPath $csc)) {
    $csc = Join-Path $env:WINDIR "Microsoft.NET\Framework\v4.0.30319\csc.exe"
}
if (-not (Test-Path -LiteralPath $csc)) {
    Write-Output "launcher build: .NET Framework csc not found (Framework64/Framework v4.0.30319)"
    exit 2
}
$outDirFull = Join-Path $root $OutDir
New-Item -ItemType Directory -Path $outDirFull -Force | Out-Null
$outExe = Join-Path $outDirFull $ExeName
Write-Output "launcher build: csc=$csc src=$srcFull out=$outExe"
& $csc /nologo /target:winexe /optimize+ "/out:$outExe" /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll "$srcFull"
if ($LASTEXITCODE -ne 0) {
    Write-Output "launcher build: COMPILE FAILED (exit $LASTEXITCODE)"
    exit $LASTEXITCODE
}
$item = Get-Item -LiteralPath $outExe
Write-Output ("launcher build: OK -> {0} ({1} KB)" -f $outExe, [math]::Round($item.Length / 1KB))
exit 0