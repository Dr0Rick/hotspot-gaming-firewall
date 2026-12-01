#Requires -RunAsAdministrator
# Captures the dashboard in light and dark themes, with filtering off and on, as png files.
# Filtering is switched on briefly for two of the pictures.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Out = (Join-Path $env:TEMP 'hotspotfw-shots')
)

. (Join-Path $PSScriptRoot 'common.ps1')

Add-Type -AssemblyName System.Drawing
Add-Type -Namespace Native -Name Shot -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
[DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hwnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
[DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr hwnd, int attr, out RECT rect, int size);
'@

[Native.Shot]::SetProcessDPIAware() | Out-Null
New-Item -ItemType Directory -Force $Out | Out-Null

$IDM_TRAY_MODE_GAMING = 951
$IDM_TRAY_MODE_NORMAL = 952

function Save-Window($app, [string]$name) {
	$topmost = [IntPtr](-1)
	[Native.Shot]::SetWindowPos($app.MainWindowHandle, $topmost, 0, 0, 0, 0, 0x0003) | Out-Null   # nomove | nosize
	[Native.Shot]::SetForegroundWindow($app.MainWindowHandle) | Out-Null
	Start-Sleep -Milliseconds 700

	$r = New-Object Native.Shot+RECT
	[Native.Shot]::DwmGetWindowAttribute($app.MainWindowHandle, 9, [ref]$r, 16) | Out-Null   # extended frame bounds

	$bitmap = New-Object System.Drawing.Bitmap ($r.Right - $r.Left), ($r.Bottom - $r.Top)
	$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
	$graphics.CopyFromScreen($r.Left, $r.Top, 0, 0, $bitmap.Size)
	$bitmap.Save((Join-Path $Out "$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
	$graphics.Dispose()
	$bitmap.Dispose()

	$Results.Add("SHOT $name $($r.Right - $r.Left)x$($r.Bottom - $r.Top)")
}

$allowed = @(
	(Get-Command curl.exe).Source,
	(Join-Path $env:SystemRoot 'System32\notepad.exe'),
	(Join-Path $env:SystemRoot 'System32\mspaint.exe')
) | Where-Object { Test-Path $_ }

foreach ($theme in 'light', 'dark') {
	$app = Start-TestApp $Exe -settings @("IsDarkThemeEnabled=$(if ($theme -eq 'dark') { 'true' } else { 'false' })") -allowed $allowed

	try {
		Start-Sleep -Seconds 3
		Save-Window $app "$theme-off"

		Send-Command $app $IDM_TRAY_MODE_GAMING
		Wait-Filters $true | Out-Null
		Start-Sleep -Seconds 2
		Save-Window $app "$theme-on"

		Send-Command $app $IDM_TRAY_MODE_NORMAL
		Wait-Filters $false | Out-Null
	}
	finally {
		Stop-TestApp $app
	}
}

# nothing allowed yet
$app = Start-TestApp $Exe -settings @('IsDarkThemeEnabled=true')
try { Start-Sleep -Seconds 3; Save-Window $app 'dark-empty' } finally { Stop-TestApp $app }

Complete-Test (Join-Path $Out 'shots.log')
