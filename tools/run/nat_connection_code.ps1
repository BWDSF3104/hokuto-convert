# nat_connection_code.ps1 - connection-code helpers for stun-mqtt NAT.
# Pure functions only: no network, no runner launch. Unit-tested by
# tools/run/tests/test_nat_connection_code.ps1.
# Connection code format: "<RoomId>:<secret-hex>". The secret is carried in
# PS2X_GGPO_ROOM_SECRET by online_seat_launch.ps1; the runtime currently
# consumes only PS2X_GGPO_ROOM, so this helper does not claim authentication.

function ConvertFrom-NatConnectionCode {
    param([string]$Code)
    $result = [pscustomobject]@{
        Valid = $false; RoomId = ""; Secret = ""; Error = ""
    }
    if ([string]::IsNullOrWhiteSpace($Code)) {
        $result.Error = "connection code is empty"
        return $result
    }
    $code = $Code.Trim()
    $sep = $code.IndexOf(':')
    if ($sep -le 0) {
        $result.Error = "connection code must be 'RoomId:secret' (missing ':' separator)"
        return $result
    }
    $room = $code.Substring(0, $sep)
    $secret = $code.Substring($sep + 1)
    if ([string]::IsNullOrWhiteSpace($room)) {
        $result.Error = "RoomId part is empty"
        return $result
    }
    if ([string]::IsNullOrWhiteSpace($secret)) {
        $result.Error = "secret part is empty"
        return $result
    }
    if ($secret.Contains(':')) {
        $result.Error = "secret part must not contain ':'"
        return $result
    }
    if ($secret -notmatch '^[0-9a-fA-F]+$') {
        $result.Error = "secret must be hex"
        return $result
    }
    if (($secret.Length % 2) -ne 0) {
        $result.Error = "secret hex length must be even"
        return $result
    }
    if ($secret.Length -lt 32) {
        $result.Error = "secret must be at least 16 bytes (32 hex characters)"
        return $result
    }
    $result.Valid = $true
    $result.RoomId = $room
    $result.Secret = $secret
    return $result
}

function New-NatConnectionCode {
    param(
        [string]$RoomId = "",
        [string]$SecretHex = ""
    )
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try {
        if ([string]::IsNullOrWhiteSpace($RoomId)) {
            $bytes = New-Object byte[] 6
            $rng.GetBytes($bytes)
            $RoomId = ([System.BitConverter]::ToString($bytes) -replace '-', '').ToLowerInvariant()
        }
        if ([string]::IsNullOrWhiteSpace($SecretHex)) {
            $bytes = New-Object byte[] 16
            $rng.GetBytes($bytes)
            $SecretHex = ([System.BitConverter]::ToString($bytes) -replace '-', '').ToLowerInvariant()
        }
        $parsed = ConvertFrom-NatConnectionCode -Code "$RoomId`:$SecretHex"
        if (-not $parsed.Valid) {
            throw "invalid generated connection code: $($parsed.Error)"
        }
        return [pscustomobject]@{
            RoomId = $parsed.RoomId
            Secret = $parsed.Secret
            Code = "$($parsed.RoomId):$($parsed.Secret)"
        }
    } finally {
        $rng.Dispose()
    }
}

function Get-NatUpnpFallbackDecision {
    param(
        [bool]$StunOk,
        [bool]$DestinationDependent,
        [bool]$UpnpEnabled
    )
    if (-not $UpnpEnabled) {
        return [pscustomobject]@{ ShouldTry = $false; Reason = "UPnP not enabled" }
    }
    if (-not $StunOk) {
        return [pscustomobject]@{ ShouldTry = $true; Reason = "STUN unreachable" }
    }
    if ($DestinationDependent) {
        return [pscustomobject]@{ ShouldTry = $true; Reason = "destination-dependent mapping suspected" }
    }
    return [pscustomobject]@{ ShouldTry = $false; Reason = "STUN ok and mapping not destination-dependent" }
}

function Get-NatConnectionState {
    param([string]$LogText)
    $state = [pscustomobject]@{
        StunOk = $false; StunFailed = $false; DestinationDependent = $false
        PeerReceived = $false; MqttWaitFailed = $false
        Connected = $false; Synchronizing = $false; Synchronized = $false
        Running = $false; Disconnected = $false; Current = "unknown"
    }
    if ([string]::IsNullOrWhiteSpace($LogText)) { return $state }
    if ($LogText -match '\[nat:stun\].*ok=1') { $state.StunOk = $true }
    if ($LogText -match '\[nat:stun\].*ok=0') { $state.StunFailed = $true }
    if ($LogText -match 'dest_dependent=1') { $state.DestinationDependent = $true }
    if ($LogText -match '\[nat:stun-mqtt\] peer announcement') { $state.PeerReceived = $true }
    if ($LogText -match '\[nat:stun-mqtt\] no peer announcement') { $state.MqttWaitFailed = $true }
    if ($LogText -match '\[ggpo:event\] code=1000') { $state.Connected = $true }
    if ($LogText -match '\[ggpo:event\] code=1001') { $state.Synchronizing = $true }
    if ($LogText -match '\[ggpo:event\] code=1002') { $state.Synchronized = $true }
    if ($LogText -match '\[ggpo:event\] code=1003') { $state.Running = $true }
    if ($LogText -match '\[ggpo:event\] code=1004') { $state.Disconnected = $true }
    if ($state.Disconnected) { $state.Current = "disconnected" }
    elseif ($state.Running) { $state.Current = "running" }
    elseif ($state.Synchronized) { $state.Current = "synchronized" }
    elseif ($state.Synchronizing) { $state.Current = "synchronizing" }
    elseif ($state.Connected) { $state.Current = "connected" }
    elseif ($state.PeerReceived) { $state.Current = "punching" }
    elseif ($state.MqttWaitFailed) { $state.Current = "mqtt_wait_failed" }
    elseif ($state.StunFailed) { $state.Current = "stun_failed" }
    elseif ($state.StunOk) { $state.Current = "mqtt_wait" }
    return $state
}
