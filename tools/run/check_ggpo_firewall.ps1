<#
.SYNOPSIS
    GGPO firewall preflight (read-only): verify inbound Allow rules cover the
    seat port pair before an online battle launch.
.DESCRIPTION
    User instruction 2026-12-14 (firewall hardening). Required rule for port P:
      - Inbound + Allow + Enabled
      - Private profile (rule applies on Private networks)
      - UDP (Any-proto accepted: it covers UDP; TCP does NOT count - GGPO = UDP)
      - LocalPort explicitly covers P. A bare LocalPort=Any rule is NOT an
        explicit port rule and does not qualify (it is reported as a note):
        canonical procedure = explicit port-based rule for the effective
        PortBase (user instruction 3; exe-path dialog allows recur per build
        path - measured 2026-12-14 on .104: four build paths + b114_exe each
        carry their own dialog rules).
      - RemoteAddress scoped: LocalSubnet / CIDR / peer IP. RemoteAddress=Any
        is not scoped and does not qualify (user instruction 2).
    TCP is not required for GGPO (UDP only).

    This script NEVER modifies the firewall (user rule: firewall changes only
    after explicit user approval). Missing rules -> prints the exact
    New-NetFirewallRule command for an elevated PowerShell and exits 3 so
    callers abort BEFORE launching seats.

    Network profile: non-Private interfaces are reported as a warning
    (non-blocking). Windows Firewall does not filter loopback, so local 2-seat
    runs (127.0.0.1 peers) are unaffected; remote/Tailscale traffic needs a
    Private profile. Rules are NOT widened to Public (user decision).

    Implementation: bulk enumeration + InstanceID join (rule/port-filter/
    address-filter share the same InstanceID GUID on this build) -> ~2s.
    Per-rule association cmdlets measured 160.8s on .104 (2026-12-14) - avoid.

    Exit codes: 0 = OK (warnings possible), 3 = missing rules (do not launch).
    -SelfTest: verifies pass and missing paths with synthetic rule specs
    (no firewall access, no changes) per user requirement 8.
.PARAMETER PortBase
    Effective port-pair base; must match the caller's -PortBase
    (online_battle_start.ps1 / online_seat_launch.ps1 default: 25500).
    If PortBase is changed, the check follows the effective value.
.LINK
    docs/ai/reference/online-match-runbook.md
#>
[CmdletBinding()]
param(
    [int]$PortBase = 25500,
    [switch]$SelfTest
)
$ErrorActionPreference = "Stop"

# LocalPort spec may be a single port, a range "a-b", or a comma list.
# "Any" is treated as functional coverage (diagnostics), but qualification
# requires an explicit spec (Test-SpecQualifies).
function Test-PortCovers {
    param([string]$LocalPortSpec, [int]$Port)
    if ([string]::IsNullOrWhiteSpace($LocalPortSpec)) { return $false }
    if ($LocalPortSpec -eq "Any") { return $true }
    foreach ($part in ($LocalPortSpec -split ",")) {
        $t = $part.Trim()
        if ($t -match '^(\d+)\s*-\s*(\d+)$') {
            if ($Port -ge [int]$Matches[1] -and $Port -le [int]$Matches[2]) { return $true }
        } elseif ($t -match '^\d+$') {
            if ([int]$t -eq $Port) { return $true }
        }
    }
    return $false
}

function Test-ProfileCoversPrivate {
    param([string]$Profile)
    if ($Profile -eq "Any") { return $true }
    return ($Profile -match "Private")
}

# Qualification: UDP (or Any-proto) + EXPLICIT LocalPort covering P +
# Private-covering profile + scoped RemoteAddress (not Any, not empty).
function Test-SpecQualifies {
    param($Spec, [int]$Port)
    if ($Spec.Proto -ne "UDP" -and $Spec.Proto -ne "Any") { return $false }
    if ([string]::IsNullOrWhiteSpace($Spec.LocalPort) -or $Spec.LocalPort -eq "Any") { return $false }
    if (-not (Test-PortCovers $Spec.LocalPort $Port)) { return $false }
    if (-not (Test-ProfileCoversPrivate $Spec.Profile)) { return $false }
    if ($Spec.RemoteAddr -eq "Any" -or [string]::IsNullOrWhiteSpace($Spec.RemoteAddr)) { return $false }
    return $true
}

# Evaluate both ports of the pair; keeps near-miss stages for diagnostics.
# NOTE explicit parens: "@($PortBase, $PortBase + 1)" parses as (a,b)+1 =
# array append -> (N, N, N+1); measured 2026-12-14 (duplicate port + "port 1").
function Invoke-FirewallEvaluation {
    param($Specs, [int]$PortBase)
    $results = @()
    foreach ($p in @($PortBase, ($PortBase + 1))) {
        $protoPortHit = @($Specs | Where-Object { ($_.Proto -eq "UDP" -or $_.Proto -eq "Any") -and (Test-PortCovers $_.LocalPort $p) })
        $explicitHit  = @($protoPortHit | Where-Object { -not [string]::IsNullOrWhiteSpace($_.LocalPort) -and $_.LocalPort -ne "Any" })
        $anyPortNames = @($protoPortHit | Where-Object { $_.LocalPort -eq "Any" } | ForEach-Object { $_.DisplayName })
        $profileHit   = @($explicitHit | Where-Object { Test-ProfileCoversPrivate $_.Profile })
        # Qualified = single source of truth (Test-SpecQualifies), not re-derived here.
        $scopedHit    = @($Specs | Where-Object { Test-SpecQualifies $_ $p })
        $results += [pscustomobject]@{ Port = $p; Qualified = $scopedHit; ExplicitHit = $explicitHit; ProfileHit = $profileHit; AnyPortNames = $anyPortNames }
    }
    return $results
}

# Live specs via bulk enumeration + InstanceID join (~2s total). Rule objects'
# adapter properties (Enabled/DisplayName/Profile) resolve at runtime even
# though Get-Member lists only the CIM base properties (measured 2026-12-14).
function Get-LiveRuleSpecs {
    $ruleMap = @{}
    foreach ($r in (Get-NetFirewallRule -Direction Inbound -Action Allow)) {
        if ([string]$r.Enabled -ne "True") { continue }
        $prof = $r.Profile; if (-not $prof) { $prof = $r.Profiles }
        $ruleMap[[string]$r.InstanceID] = [pscustomobject]@{ DisplayName = [string]$r.DisplayName; Profile = [string]$prof }
    }
    $afMap = @{}
    foreach ($a in (Get-NetFirewallAddressFilter)) { $afMap[[string]$a.InstanceID] = [string]$a.RemoteAddress }
    $specs = @()
    foreach ($pf in (Get-NetFirewallPortFilter)) {
        if ($pf.Protocol -ne "UDP" -and $pf.Protocol -ne "Any") { continue }
        $iid = [string]$pf.InstanceID
        if (-not $ruleMap.ContainsKey($iid)) { continue }
        $r = $ruleMap[$iid]
        # No address filter on record = Windows default RemoteAddress Any (conservative).
        $ra = "Any"; if ($afMap.ContainsKey($iid)) { $ra = $afMap[$iid] }
        $specs += [pscustomobject]@{ DisplayName = $r.DisplayName; Profile = $r.Profile; Proto = [string]$pf.Protocol; LocalPort = [string]$pf.LocalPort; RemoteAddr = $ra }
    }
    return $specs
}

if ($SelfTest) {
    # Synthetic verification (user requirement 8): pass + missing paths, no
    # firewall access, no changes. Same spec shape as Get-LiveRuleSpecs.
    $cases = @(
        @{ Name = "pass: range rule covers both ports (scoped subnet)"; PortBase = 25500; Expect = $true;
           Specs = @([pscustomobject]@{ DisplayName = "synthetic-range"; Profile = "Private"; Proto = "UDP"; LocalPort = "25500-25501"; RemoteAddr = "192.168.2.0/255.255.255.0" }) },
        @{ Name = "pass: two single-port rules (subnet + peer ip)"; PortBase = 26600; Expect = $true;
           Specs = @(
               [pscustomobject]@{ DisplayName = "synthetic-p1"; Profile = "Private"; Proto = "UDP"; LocalPort = "26600"; RemoteAddr = "LocalSubnet" },
               [pscustomobject]@{ DisplayName = "synthetic-p2"; Profile = "Private"; Proto = "UDP"; LocalPort = "26601"; RemoteAddr = "100.64.1.2" }) },
        @{ Name = "missing: no explicit rule for overridden PortBase"; PortBase = 26600; Expect = $false;
           Specs = @([pscustomobject]@{ DisplayName = "synthetic-range"; Profile = "Private"; Proto = "UDP"; LocalPort = "25500-25501"; RemoteAddr = "192.168.2.0/255.255.255.0" }) },
        @{ Name = "missing: RemoteAddress=Any (not scoped)"; PortBase = 26600; Expect = $false;
           Specs = @([pscustomobject]@{ DisplayName = "synthetic-broad"; Profile = "Private"; Proto = "UDP"; LocalPort = "26600-26601"; RemoteAddr = "Any" }) },
        @{ Name = "missing: Public profile only"; PortBase = 26600; Expect = $false;
           Specs = @([pscustomobject]@{ DisplayName = "synthetic-public"; Profile = "Public"; Proto = "UDP"; LocalPort = "26600-26601"; RemoteAddr = "LocalSubnet" }) },
        @{ Name = "missing: TCP rule does not count (GGPO = UDP)"; PortBase = 26600; Expect = $false;
           Specs = @([pscustomobject]@{ DisplayName = "synthetic-tcp"; Profile = "Private"; Proto = "TCP"; LocalPort = "26600-26601"; RemoteAddr = "LocalSubnet" }) },
        @{ Name = "missing: LocalPort=Any is not an explicit port rule"; PortBase = 26600; Expect = $false;
           Specs = @([pscustomobject]@{ DisplayName = "synthetic-anyport"; Profile = "Private"; Proto = "UDP"; LocalPort = "Any"; RemoteAddr = "LocalSubnet" }) }
    )
    $ok = $true
    foreach ($c in $cases) {
        $res  = Invoke-FirewallEvaluation -Specs $c.Specs -PortBase $c.PortBase
        $pass = (@($res).Count -eq 2) -and (@($res | Where-Object { $_.Qualified.Count -gt 0 }).Count -eq 2)
        if ($pass -eq $c.Expect) {
            Write-Output ("SELFTEST [OK] {0} -> expected={1} got={2}" -f $c.Name, $c.Expect, $pass)
        } else {
            $ok = $false
            Write-Output ("SELFTEST [BROKEN] {0} -> expected={1} got={2}" -f $c.Name, $c.Expect, $pass)
        }
    }
    if ($ok) { Write-Output "check_ggpo_firewall: SELFTEST PASS (7/7)"; exit 0 }
    Write-Output "check_ggpo_firewall: SELFTEST FAIL"; exit 1
}

$specs   = @(Get-LiveRuleSpecs)
$results = Invoke-FirewallEvaluation -Specs $specs -PortBase $PortBase
$ok = $true
Write-Output "GGPO firewall preflight: PortBase=$PortBase (ports $($PortBase) and $($PortBase + 1)); udp/any specs=$($specs.Count)"
foreach ($r in $results) {
    if ($r.Qualified.Count -gt 0) {
        Write-Output ("  port {0}: OK (rule(s): {1})" -f $r.Port, ($r.Qualified.DisplayName -join "; "))
    } else {
        $ok = $false
        Write-Output "  port $($r.Port): MISSING (required: Inbound/Allow/Enabled/Private/UDP/explicit LocalPort/scoped RemoteAddress)"
        if ($r.ExplicitHit.Count -eq 0 -and $r.AnyPortNames.Count -gt 0) {
            Write-Output "    - no explicit port rule; LocalPort=Any rule(s) functionally cover but are not canonical (first 6): $(($r.AnyPortNames | Select-Object -First 6) -join '; ')"
        } elseif ($r.ExplicitHit.Count -eq 0) {
            Write-Output "    - no UDP (or Any-proto) rule covering port $($r.Port)"
        } elseif ($r.ProfileHit.Count -eq 0) {
            Write-Output "    - explicit rule(s) exist but Profile excludes Private: $($r.ExplicitHit.DisplayName -join '; ')"
        } else {
            Write-Output "    - explicit rule(s) cover port+profile but RemoteAddress is not scoped (Any): $($r.ProfileHit.DisplayName -join '; ')"
        }
    }
}
$nonPrivate = @(Get-NetConnectionProfile | Where-Object { $_.NetworkCategory -ne "Private" })
if ($nonPrivate.Count -gt 0) {
    Write-Output ("  note: non-Private network profile(s): {0}" -f (($nonPrivate | ForEach-Object { "$($_.InterfaceAlias)=$($_.NetworkCategory)" }) -join ", "))
    Write-Output "    Private-profile rules do not apply on those interfaces. Loopback (local 2-seat, 127.0.0.1) traffic is NOT filtered by Windows Firewall, so loopback runs are unaffected; remote/Tailscale traffic needs a Private profile. Do NOT widen rules to Public (user decision required)."
}
if (-not $ok) {
    Write-Output "GGPO firewall preflight: FAILED - seats must NOT launch until resolved."
    Write-Output "Create the missing rule(s) in an ELEVATED PowerShell (only after explicit user approval; the wrapper never modifies the firewall):"
    Write-Output "  New-NetFirewallRule -DisplayName `"GGPO Runner UDP $PortBase-$($PortBase + 1) Inbound`" -Direction Inbound -Action Allow -Protocol UDP -LocalPort $PortBase-$($PortBase + 1) -Profile Private -RemoteAddress LocalSubnet"
    Write-Output "  Note: LocalSubnet covers the Ethernet subnet only (192.168.2.0/24 on .104). For Tailscale peers use -RemoteAddress LocalSubnet,<peer-tailscale-ip> (100.64.0.0/10 is NOT covered by LocalSubnet)."
    exit 3
}
Write-Output "GGPO firewall preflight: OK"
exit 0