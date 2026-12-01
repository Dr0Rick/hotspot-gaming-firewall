#Requires -RunAsAdministrator
# Drives the three modes and the "this network is a hotspot" switch and checks that filters
# follow. Internet access is cut for about 30 seconds in total. The Wi-Fi part needs a
# connected Wi-Fi network; the network is only registered inside the scratch folder.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-modes.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

$IDM_TRAY_MODE_AUTO = 950
$IDM_TRAY_MODE_GAMING = 951
$IDM_TRAY_MODE_NORMAL = 952
$IDM_TRAY_HOTSPOT_CHK = 953

Note 'baseline: no provider objects' ((Get-FilterCount) -eq 0)

$app = Start-TestApp $Exe

try {
	Note 'app window created' ($app.MainWindowHandle -ne [IntPtr]::Zero)

	Start-Sleep -Seconds 4
	Note 'automatic, network not registered: no filters' ((Get-FilterCount) -eq 0)

	Send-Command $app $IDM_TRAY_MODE_GAMING
	Note 'gaming mode: filters on' (Wait-Filters $true)
	Note 'gaming mode: saved' ((Get-Setting 'Mode') -eq '1')

	Send-Command $app $IDM_TRAY_MODE_NORMAL
	Note 'normal mode: filters off' (Wait-Filters $false)
	Note 'normal mode: saved' ((Get-Setting 'Mode') -eq '2')
	Note 'normal mode: IPv4 reachable' (Test-Web '-4')

	Send-Command $app $IDM_TRAY_MODE_AUTO
	Start-Sleep -Seconds 3
	Note 'automatic again: still off' ((Get-FilterCount) -eq 0)

	Send-Command $app $IDM_TRAY_HOTSPOT_CHK
	Start-Sleep -Seconds 2

	if ((Get-Setting 'HotspotCount') -eq '1') {
		Note 'network name stored as hex only' ((Get-Setting 'Hotspot0') -match '^[0-9a-f]+$')
		Note 'automatic, network registered as hotspot: filters on' (Wait-Filters $true)
		Note 'automatic, hotspot: IPv4 blocked' (-not (Test-Web '-4'))

		Send-Command $app $IDM_TRAY_HOTSPOT_CHK
		Note 'automatic, network unregistered: filters off' (Wait-Filters $false)
		Note 'hotspot list empty again' ((Get-Setting 'HotspotCount') -eq '0')
	}
	else {
		$Results.Add('SKIP hotspot registration (no connected Wi-Fi network, or its name is not readable)')
	}
}
finally {
	Stop-TestApp $app
}

Note 'after kill: no provider objects' ((Get-FilterCount) -eq 0)
Note 'after kill: IPv4 reachable' (Test-Web '-4')

Complete-Test $Log
