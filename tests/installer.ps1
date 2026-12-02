#Requires -RunAsAdministrator
# Installs the setup program silently, lets the app leave the things it leaves in real use
# (settings, autostart value, the elevated task, a crash folder), uninstalls, and checks that
# all of it is gone. Refuses to run on a PC where the app is installed or has settings, so it
# can never delete a real configuration. Filtering stays off.
param(
	[string]$Setup = (Get-ChildItem (Join-Path $PSScriptRoot '..\dist') -Filter 'hotspotfw-*-setup.exe' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1 -ExpandProperty FullName),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-installer.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

$install = Join-Path $env:ProgramFiles 'Hotspot Gaming Firewall'
$settings = Join-Path $env:APPDATA 'Dr0Rick\Hotspot Gaming Firewall'
$crash = Join-Path ([Environment]::GetFolderPath('Desktop')) 'hotspotfw_crash'
$run_key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$run_name = 'Hotspot Gaming Firewall'
$task = 'hotspotfwTask'

function Test-Task { schtasks /query /tn $task 2>$null | Out-Null; return ($LASTEXITCODE -eq 0) }
function Test-RunValue { return [bool](Get-ItemProperty $run_key -Name $run_name -ErrorAction SilentlyContinue) }

if (-not $Setup -or -not (Test-Path $Setup)) {
	$Results.Add('SKIP no setup program in dist; build it with Inno Setup first')
	return (Complete-Test $Log)
}

if ((Test-Path $install) -or (Test-Path $settings) -or (Test-Task) -or (Test-RunValue) -or (Test-Path $crash)) {
	$Results.Add('SKIP the app is installed or has left settings on this PC; not touching them')
	return (Complete-Test $Log)
}

$Results.Add("INFO setup: $(Split-Path $Setup -Leaf)")

Start-Process $Setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait
$exe = Join-Path $install 'hotspotfw.exe'
Note 'installed into Program Files' (Test-Path $exe)

if (Test-Path $exe) {
	# a first run writes the settings folder
	Start-Process $exe
	Start-Sleep -Seconds 6
	Note 'first run wrote its settings folder' (Test-Path $settings)

	# what "start with Windows" and "skip the UAC prompt" leave, under the names the app uses
	Set-ItemProperty $run_key -Name $run_name -Value "`"$exe`" -minimized"
	schtasks /create /tn $task /tr "`"$exe`"" /sc onlogon /rl highest /f | Out-Null
	New-Item -ItemType Directory -Force $crash | Out-Null
	Set-Content (Join-Path $crash 'test.dmp') 'x'

	Note 'autostart value in place' (Test-RunValue)
	Note 'elevated task in place' (Test-Task)

	# the uninstaller has to cope with the app still running
	$uninstall = Join-Path $install 'unins000.exe'
	Start-Process $uninstall -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait

	# the uninstaller hands over to a copy of itself, so wait for the folder to go
	$deadline = (Get-Date).AddSeconds(40)
	while ((Test-Path $install) -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 1 }
	Start-Sleep -Seconds 2

	Note 'after uninstall: program is not running' (-not (Get-Process hotspotfw -ErrorAction SilentlyContinue))
	Note 'after uninstall: program folder gone' (-not (Test-Path $install))
	Note 'after uninstall: settings folder gone' (-not (Test-Path $settings))
	Note 'after uninstall: autostart value gone' (-not (Test-RunValue))
	Note 'after uninstall: elevated task gone' (-not (Test-Task))
	Note 'after uninstall: crash folder gone' (-not (Test-Path $crash))
	Note 'after uninstall: no filters left' ((Get-FilterCount) -eq 0)
}

Complete-Test $Log
