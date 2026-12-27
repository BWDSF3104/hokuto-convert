# extracted major-file hash validation for evidence launches.
# Fails fast when the extracted tree is incomplete or a major file hash
# differs from the known-good values. This blocks launches whose CD
# registry / module / data files would produce invalid_run evidence.
function Assert-ExtractedHashes {
    param([Parameter(Mandatory = $true)][string]$ExtractedDir)
    $expected = [ordered]@{
        "SLPM_666.60" = "322544C84A62DFB442683AE841688E33042C5AF8FED1C1284E0C9E1932FAAD9A"
        "modules\module.pak" = "8F00069E4532B962C85B6AA3C075424C5F49DFFF218C71C9CDD858C37E80E8FF"
        "modules\ioprp310.img" = "1CF5475F533F04D161BBB4B08179DF156AFEB7B400F207C88DCF1E39466679B6"
        "data\hk_i.idx" = "198B06CCBF417DB5F5FBCDF42683574F911C1B6D955A4EBD67AC64E77466A736"
        "data\hk_b.bin" = "6167862D716226934B72DFA8DB8D59EC31864DFFAB8E45192861D41A5B9183CD"
    }
    foreach ($rel in $expected.Keys) {
        $path = Join-Path $ExtractedDir $rel
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "extracted hash check failed: missing $rel in $ExtractedDir"
        }
        $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
        if ($hash -ne $expected[$rel]) {
            throw "extracted hash check failed: $rel hash $hash != expected $($expected[$rel])"
        }
    }
    Write-Output "extracted-hash-check: PASS ($($expected.Count) major files in $ExtractedDir)"
}
