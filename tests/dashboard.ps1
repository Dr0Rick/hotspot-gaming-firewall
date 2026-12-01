#Requires -RunAsAdministrator
# Checks the dashboard window itself: it is the only window at start, it lists the allowed
# apps, Remove takes one off the list, and Advanced opens the old window. Filtering stays off.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-dashboard.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

Add-Type @'
using System;
using System.Runtime.InteropServices;

public static class DashWin
{
	delegate bool EnumProc(IntPtr hwnd, IntPtr lparam);

	[DllImport("user32.dll")] static extern bool EnumWindows(EnumProc proc, IntPtr lparam);
	[DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
	[DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
	[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string cls, string title);
	[DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);

	public static int CountVisible(uint pid)
	{
		int count = 0;
		EnumWindows(delegate (IntPtr hwnd, IntPtr lparam)
		{
			uint owner;
			GetWindowThreadProcessId(hwnd, out owner);
			if (owner == pid && IsWindowVisible(hwnd)) count++;
			return true;
		}, IntPtr.Zero);
		return count;
	}
}
'@

$LB_GETCOUNT = 0x018B
$LB_SETCURSEL = 0x0186
$IDC_DASH_REMOVE = 962
$IDC_DASH_ADVANCED = 963

$allowed = @((Get-Command curl.exe).Source, (Join-Path $env:SystemRoot 'System32\notepad.exe'))
$app = Start-TestApp $Exe -allowed $allowed

try {
	Start-Sleep -Seconds 3
	$dashboard = $app.MainWindowHandle
	$list = [DashWin]::FindWindowExW($dashboard, [IntPtr]::Zero, 'ListBox', $null)

	Note 'only the dashboard is visible at start' ([DashWin]::CountVisible($app.Id) -eq 1)
	Note 'list control found' ($list -ne [IntPtr]::Zero)
	Note 'both allowed apps are listed' ([DashWin]::SendMessageW($list, $LB_GETCOUNT, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -eq 2)

	[DashWin]::SendMessageW($list, $LB_SETCURSEL, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
	Send-Command $app $IDC_DASH_REMOVE
	Start-Sleep -Seconds 3
	Note 'Remove takes the selected app off the list' ([DashWin]::SendMessageW($list, $LB_GETCOUNT, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -eq 1)
	Note 'filtering is still off' ((Get-FilterCount) -eq 0)

	Send-Command $app $IDC_DASH_ADVANCED
	Start-Sleep -Seconds 2
	Note 'Advanced opens the old window' ([DashWin]::CountVisible($app.Id) -eq 2)
}
finally {
	Stop-TestApp $app
}

Complete-Test $Log
