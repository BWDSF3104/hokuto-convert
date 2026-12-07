param([string]$DumpDir = 'scratch/r013_stall_dump')
$env:PS2X_R013_STALL_DUMP = '1'
$env:PS2X_R013_STALL_SAMPLES = '20'
$env:PS2X_R013_STALL_SAMPLE_TICKS = '120'
$env:PS2X_R013_DUMP_DIR = $DumpDir
pwsh -NoProfile -File tools/analysis/r004/ninja_review_dev_noltcg.ps1 -Mode run
