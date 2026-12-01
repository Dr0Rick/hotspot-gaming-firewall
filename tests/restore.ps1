#Requires -RunAsAdministrator
# Starts with a window position saved on another screen. Restoring it fires WM_DPICHANGED
# before the window has finished setting itself up, which used to kill the app (BUGS.md B8).
# Filtering stays off and nothing is cut.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-restore.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

Add-Type -AssemblyName System.Windows.Forms

$screens = [System.Windows.Forms.Screen]::AllScreens
$other = $screens | Where-Object { -not $_.Primary } | Select-Object -First 1

if (-not $other) {
	$Results.Add('SKIP only one screen, nothing to restore onto')
	$Results | Set-Content $Log -Encoding utf8
	return $Results
}

$crashes = Get-CrashCount

$Results.Add("INFO restoring onto $($other.DeviceName) at $($other.Bounds.X),$($other.Bounds.Y)")

# a position well inside the second screen, like the one a user leaves behind
$x = $other.Bounds.X + 60
$y = $other.Bounds.Y + 60

$app = Start-TestApp $Exe -allowed @((Get-Command curl.exe).Source)

try {
	Note 'app started' ($app.MainWindowHandle -ne [IntPtr]::Zero)
}
finally {
	Stop-TestApp $app
}

# the first run wrote the ini; put the saved position in it and start again
$ini = Join-Path $WorkDir 'hotspotfw.ini'
$lines = @(Get-Content $ini) + @('', '[hotspotfw\window]', 'IsMaximized=false', "Position=$x,$y", 'Size=850,715')
Set-Content $ini ($lines -join "`r`n") -Encoding Unicode

$app = Start-Process (Join-Path $WorkDir 'hotspotfw.exe') -PassThru
$deadline = (Get-Date).AddSeconds(20)
while ($app.MainWindowHandle -eq [IntPtr]::Zero -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 300; $app.Refresh() }

Note 'window on the second screen opened' ($app.MainWindowHandle -ne [IntPtr]::Zero)

# the old window initialises behind the dashboard; give it time to die if it is going to
Start-Sleep -Seconds 5
$app.Refresh()

Note 'still running after restoring the position' (-not $app.HasExited)
Note-NoCrash 'no crash while restoring the position' $crashes

if (-not $app.HasExited) {
	Send-Command $app 963 # IDC_DASH_ADVANCED
	Start-Sleep -Seconds 3
	$app.Refresh()

	Note 'still running with the advanced window open' (-not $app.HasExited)
	Note-NoCrash 'no crash with the advanced window open' $crashes
}

Stop-TestApp $app

Note 'no filters left behind' ((Get-FilterCount) -eq 0)

Complete-Test $Log
