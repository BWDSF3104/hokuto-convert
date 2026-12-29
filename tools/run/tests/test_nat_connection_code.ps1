# tools/run/tests/test_nat_connection_code.ps1 - dry-run unit checks for
# NAT connection-code handling (no network, no runner launch).
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
. (Join-Path $root "tools\run\nat_connection_code.ps1")

function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { Write-Output "FAIL: $Message"; exit 1 }
}
function Assert-Equal($Actual, $Expected, [string]$Message) {
    if ($Actual -ne $Expected) {
        Write-Output "FAIL: $Message (got '$Actual', expected '$Expected')"
        exit 1
    }
}

# Host creates a code; guest parses it back (round-trip).
$generated = New-NatConnectionCode
Assert-True ($generated.Code -match '^[^:]+:[0-9a-f]{32}$') "generated code format: $($generated.Code)"
$parsed = ConvertFrom-NatConnectionCode -Code $generated.Code
Assert-True $parsed.Valid "generated code parses"
Assert-Equal $parsed.RoomId $generated.RoomId "round-trip RoomId"
Assert-Equal $parsed.Secret $generated.Secret "round-trip secret"

# Explicit valid code.
$valid = ConvertFrom-NatConnectionCode -Code "room1:0123456789abcdef0123456789abcdef"
Assert-True $valid.Valid "explicit valid code parses"
Assert-Equal $valid.RoomId "room1" "explicit RoomId"
Assert-Equal $valid.Secret "0123456789abcdef0123456789abcdef" "explicit secret"

# Invalid codes produce guidance instead of silently launching.
foreach ($bad in @("", "room1", ":0123456789abcdef0123456789abcdef", "room1:", "room1:short", "room1:zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz", "room1:abcd:efgh", "room1:0123456789abcdef0123456789abcde")) {
    $badParsed = ConvertFrom-NatConnectionCode -Code $bad
    Assert-True (-not $badParsed.Valid) "invalid code rejected: '$bad'"
    Assert-True (-not [string]::IsNullOrWhiteSpace($badParsed.Error)) "invalid code has guidance: '$bad'"
}

# UPnP fallback only when enabled and STUN is unreachable or destination-dependent.
Assert-True (-not (Get-NatUpnpFallbackDecision -StunOk $true -DestinationDependent $false -UpnpEnabled $true).ShouldTry) "UPnP not tried on healthy STUN"
Assert-True (Get-NatUpnpFallbackDecision -StunOk $true -DestinationDependent $true -UpnpEnabled $true).ShouldTry "UPnP tried on destination-dependent mapping"
Assert-True (Get-NatUpnpFallbackDecision -StunOk $false -DestinationDependent $false -UpnpEnabled $true).ShouldTry "UPnP tried when STUN unreachable"
Assert-True (-not (Get-NatUpnpFallbackDecision -StunOk $false -DestinationDependent $false -UpnpEnabled $false).ShouldTry) "UPnP not tried when disabled"

# Connection-state display from log lines only.
$happy = Get-NatConnectionState -LogText @"
[nat:stun] ok=1 dest_dependent=0 server=stun.l.google.com:19302
[nat:stun-mqtt] peer announcement seat=2 -> 192.168.2.114:25501
[ggpo:event] code=1000
[ggpo:event] code=1001 progress=1/5
[ggpo:event] code=1002
[ggpo:event] code=1003 (peer synchronized)
"@
Assert-Equal $happy.Current "running" "happy-path state reaches running"
Assert-True ($happy.StunOk -and $happy.PeerReceived -and $happy.Running) "happy-path flags"
Assert-Equal (Get-NatConnectionState -LogText "[nat:stun] ok=0 dest_dependent=0").Current "stun_failed" "STUN failure state"
Assert-Equal (Get-NatConnectionState -LogText "[nat:stun] ok=1`n[nat:stun-mqtt] no peer announcement; keeping manual peer").Current "mqtt_wait_failed" "MQTT wait failure state"
Assert-Equal (Get-NatConnectionState -LogText "[ggpo:event] code=1004").Current "disconnected" "disconnect state"

# Launcher uses the shared parser (no duplicate inline parsing).
$launcherText = [System.IO.File]::ReadAllText((Join-Path $root "tools\run\online_seat_launch.ps1"))
Assert-True ($launcherText.Contains("nat_connection_code.ps1")) "launcher dot-sources helper"
Assert-True ($launcherText.Contains("ConvertFrom-NatConnectionCode")) "launcher uses shared parser"
Assert-True (-not $launcherText.Contains('$NatRoomCode.IndexOf')) "launcher no longer parses inline"

Write-Output "PASS: NAT connection-code generation/parsing, invalid guidance, UPnP conditions, and state display"
