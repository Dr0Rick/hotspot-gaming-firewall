#Requires -RunAsAdministrator
# Turns filtering on, pulls a known amount of data with an allowed program, and compares what
# the app shows with the Windows adapter counters for the same stretch of time. Saves a picture
# of the dashboard so the card itself can be looked at. Filtering is on for about 40 s.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-usage.log'),
	[string]$Out = (Join-Path $env:TEMP 'hotspotfw-shots'),
	[int]$DownloadMegabytes = 10
)

. (Join-Path $PSScriptRoot 'common.ps1')

Add-Type -AssemblyName System.Drawing
Add-Type -Namespace Usage -Name Shot -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
[DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr hwnd, int attr, out RECT rect, int size);
'@

[Usage.Shot]::SetProcessDPIAware() | Out-Null
New-Item -ItemType Directory -Force $Out | Out-Null

$IDM_TRAY_MODE_GAMING = 951
$IDM_TRAY_MODE_NORMAL = 952

function Save-Window($app, [string]$name) {
	[Usage.Shot]::SetForegroundWindow($app.MainWindowHandle) | Out-Null
	Start-Sleep -Milliseconds 700

	$r = New-Object Usage.Shot+RECT
	[Usage.Shot]::DwmGetWindowAttribute($app.MainWindowHandle, 9, [ref]$r, 16) | Out-Null

	$bitmap = New-Object System.Drawing.Bitmap ($r.Right - $r.Left), ($r.Bottom - $r.Top)
	$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
	$graphics.CopyFromScreen($r.Left, $r.Top, 0, 0, $bitmap.Size)
	$bitmap.Save((Join-Path $Out "$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
	$graphics.Dispose()
	$bitmap.Dispose()

	$Results.Add("SHOT $name")
}

# the same counters the app reads, for the connected wi-fi adapter
function Get-WifiBytes {
	$adapter = Get-NetAdapter -Physical -ErrorAction SilentlyContinue |
		Where-Object { $_.Status -eq 'Up' -and $_.InterfaceType -eq 71 } | Select-Object -First 1

	if (-not $adapter) { return $null }

	$s = Get-NetAdapterStatistics -Name $adapter.Name -ErrorAction SilentlyContinue
	if (-not $s) { return $null }

	return [pscustomobject]@{ Received = [uint64]$s.ReceivedBytes; Sent = [uint64]$s.SentBytes }
}

$curl = (Get-Command curl.exe).Source
$before = Get-WifiBytes

Note 'wi-fi adapter found' ($null -ne $before)

if (-not $before) {
	$Results | Set-Content $Log -Encoding utf8
	return $Results
}

$app = Start-TestApp $Exe -allowed @($curl)

try {
	Send-Command $app $IDM_TRAY_MODE_GAMING
	Note 'filters installed' (Wait-Filters $true)

	Start-Sleep -Seconds 2
	Save-Window $app 'usage-start'

	# an allowed program pulls a known amount over the hotspot
	$url = "https://speed.cloudflare.com/__down?bytes=$($DownloadMegabytes * 1024 * 1024)"
	& $curl --silent --output NUL --max-time 60 $url
	Note 'download finished' ($LASTEXITCODE -eq 0) "(curl exit $LASTEXITCODE)"

	Start-Sleep -Seconds 3
	Save-Window $app 'usage-after'

	$after = Get-WifiBytes
	$received = $after.Received - $before.Received
	$sent = $after.Sent - $before.Sent

	$Results.Add(('INFO adapter counters moved {0:N1} MB down, {1:N1} MB up' -f ($received / 1MB), ($sent / 1MB)))

	# the download has to be visible in the adapter figures the app reads from
	Note 'adapter saw the download' ($received -ge ($DownloadMegabytes * 1MB * 0.8))
}
finally {
	Send-Command $app $IDM_TRAY_MODE_NORMAL
	Wait-Filters $false | Out-Null

	Start-Sleep -Seconds 2
	Save-Window $app 'usage-stopped'

	Stop-TestApp $app
}

Note 'after the session: filters gone' ((Get-FilterCount) -eq 0)

Complete-Test $Log
