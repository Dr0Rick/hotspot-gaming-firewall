#Requires -RunAsAdministrator
# Opens the advanced window and saves a picture of it in light and dark, so layout changes can
# be looked at. Not a test: nothing is asserted and filtering stays off.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Out = (Join-Path $env:TEMP 'hotspotfw-shots'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-advanced.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;

public static class AdvWin
{
	[StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }

	delegate bool EnumProc(IntPtr hwnd, IntPtr lparam);

	[DllImport("user32.dll")] static extern bool EnumWindows(EnumProc proc, IntPtr lparam);
	[DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
	[DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
	[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
	[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
	[DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hwnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
	[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT rect);
	[DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr hwnd, int attr, out RECT rect, int size);

	// the window that is not the dashboard
	public static IntPtr FindOther(uint pid, IntPtr dashboard)
	{
		IntPtr found = IntPtr.Zero;

		EnumWindows(delegate (IntPtr hwnd, IntPtr lparam)
		{
			uint owner;
			GetWindowThreadProcessId(hwnd, out owner);

			if (owner == pid && hwnd != dashboard && IsWindowVisible(hwnd))
			{
				found = hwnd;
				return false;
			}

			return true;
		}, IntPtr.Zero);

		return found;
	}
}
'@

[AdvWin]::SetProcessDPIAware() | Out-Null
New-Item -ItemType Directory -Force $Out | Out-Null

$IDC_DASH_ADVANCED = 963

function Get-OtherWindow($app) {
	return [AdvWin]::FindOther($app.Id, $app.MainWindowHandle)
}

function Save-Window([IntPtr]$hwnd, [string]$name) {
	[AdvWin]::SetForegroundWindow($hwnd) | Out-Null
	Start-Sleep -Milliseconds 800

	$r = New-Object AdvWin+RECT
	[AdvWin]::DwmGetWindowAttribute($hwnd, 9, [ref]$r, 16) | Out-Null

	$bitmap = New-Object System.Drawing.Bitmap ($r.Right - $r.Left), ($r.Bottom - $r.Top)
	$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
	$graphics.CopyFromScreen($r.Left, $r.Top, 0, 0, $bitmap.Size)
	$bitmap.Save((Join-Path $Out "$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
	$graphics.Dispose()
	$bitmap.Dispose()

	$Results.Add("SHOT $name $($r.Right - $r.Left)x$($r.Bottom - $r.Top)")
}

$allowed = @((Get-Command curl.exe).Source, (Join-Path $env:SystemRoot 'System32\notepad.exe')) | Where-Object { Test-Path $_ }

foreach ($theme in 'dark', 'light') {
	$app = Start-TestApp $Exe -settings @("IsDarkThemeEnabled=$(if ($theme -eq 'dark') { 'true' } else { 'false' })") -allowed $allowed

	try {
		Start-Sleep -Seconds 2

		Send-Command $app $IDC_DASH_ADVANCED
		Start-Sleep -Seconds 2

		$advanced = Get-OtherWindow $app

		if ($advanced -eq [IntPtr]::Zero) {
			$Results.Add("FAIL advanced window did not open ($theme)")
		}
		else {
			Save-Window $advanced "advanced-$theme"

			# moving the window to a screen with another scaling sends WM_DPICHANGED, which
			# crashed the app once (BUGS.md B8); do it only on the first pass
			if ($theme -eq 'dark') {
				Add-Type -AssemblyName System.Windows.Forms

				$screens = [System.Windows.Forms.Screen]::AllScreens

				if ($screens.Count -lt 2) {
					$Results.Add('SKIP screen move (only one screen)')
				}
				else {
					$rc = New-Object AdvWin+RECT
					[AdvWin]::GetWindowRect($advanced, [ref]$rc) | Out-Null

					$here = [System.Windows.Forms.Screen]::FromHandle($advanced)
					$there = $screens | Where-Object { $_.DeviceName -ne $here.DeviceName } | Select-Object -First 1

					foreach ($target in @($there, $here)) {
						[AdvWin]::SetWindowPos($advanced, [IntPtr]::Zero, $target.Bounds.X + 40, $target.Bounds.Y + 40, 0, 0, 0x0005) | Out-Null
						Start-Sleep -Seconds 2
						$app.Refresh()
					}

					Note 'survives a move between screens' (-not $app.HasExited)
				}
			}
		}
	}
	finally {
		Stop-TestApp $app
	}
}

Complete-Test $Log
