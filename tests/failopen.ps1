#Requires -RunAsAdministrator
# Turns filtering on, checks that a program outside the allowlist is blocked, kills the app
# and checks that everything is gone again. Internet access is cut for about 15 seconds.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-failopen.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

$IDM_TRAY_MODE_GAMING = 951

$hadV6 = Test-Web '-6'
Note 'baseline: no provider objects' ((Get-FilterCount) -eq 0)
Note 'baseline: IPv4 reachable' (Test-Web '-4')

$app = Start-TestApp $Exe

try {
	Note 'app window created' ($app.MainWindowHandle -ne [IntPtr]::Zero)

	Send-Command $app $IDM_TRAY_MODE_GAMING
	Note 'filters installed' (Wait-Filters $true) "($(Get-FilterCount) references)"

	Start-Sleep -Seconds 2
	Note 'IPv4 blocked for a program outside the allowlist' (-not (Test-Web '-4'))
	if ($hadV6) { Note 'IPv6 blocked for a program outside the allowlist' (-not (Test-Web '-6')) }
	else { $Results.Add('SKIP IPv6 block (no IPv6 connectivity on this network)') }

	$app.Refresh()
	$Results.Add(('INFO private {0:N1} MB, working set {1:N1} MB, handles {2}' -f ($app.PrivateMemorySize64 / 1MB), ($app.WorkingSet64 / 1MB), $app.HandleCount))
}
finally {
	Stop-TestApp $app
}

Note 'after kill: no provider objects' ((Get-FilterCount) -eq 0)
Note 'after kill: IPv4 reachable' (Test-Web '-4')

Complete-Test $Log
