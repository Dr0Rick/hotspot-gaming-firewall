#Requires -RunAsAdministrator
# With filtering on, a program on the allowlist (curl.exe) must still get out over IPv4 and
# IPv6, while a program that is not on it (this powershell) must not. Internet access for
# everything else is cut for about 20 seconds.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-allowlist.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

$IDM_TRAY_MODE_GAMING = 951
$curl = (Get-Command curl.exe).Source

$hadV4 = Test-Web '-4'
$hadV6 = Test-Web '-6'
Note 'baseline: IPv4 reachable' $hadV4
$Results.Add("INFO baseline IPv6 reachable: $hadV6")

$app = Start-TestApp $Exe -allowed @($curl)

try {
	Send-Command $app $IDM_TRAY_MODE_GAMING
	Note 'filters installed' (Wait-Filters $true)
	Start-Sleep -Seconds 3

	Note 'allowed program connects over IPv4' (Test-Web '-4') "(curl exit $CurlExit)"
	if ($hadV6) { Note 'allowed program connects over IPv6' (Test-Web '-6') "(curl exit $CurlExit)" }
	else { $Results.Add('SKIP allowed program over IPv6 (no IPv6 connectivity on this network)') }

	Note 'program outside the allowlist is blocked' (-not (Test-Tcp $ProbeHost))

	# keep it on for a while: the router has to be able to find this pc again
	# once its neighbour entry goes stale
	foreach ($elapsed in 20, 40, 60) {
		Start-Sleep -Seconds 17
		Note "allowed program connects over IPv4 after $elapsed s" (Test-Web '-4') "(curl exit $CurlExit)"
		if ($hadV6) { Note "allowed program connects over IPv6 after $elapsed s" (Test-Web '-6') "(curl exit $CurlExit)" }
	}
}
finally {
	Stop-TestApp $app
}

Note 'after kill: IPv4 reachable' (Test-Web '-4')
if ($hadV6) { Note 'after kill: IPv6 reachable' (Test-Web '-6') "(curl exit $CurlExit)" }

Complete-Test $Log
