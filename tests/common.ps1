# shared helpers, dot-sourced by the test scripts

$Provider = '{cae1cbbe-a5b4-4786-a599-c958f33de7a1}'
$WM_COMMAND = 0x0111
$WorkDir = Join-Path $env:TEMP 'hotspotfw-test'
$Results = [System.Collections.Generic.List[string]]::new()

Add-Type -Namespace Native -Name User32 -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
'@

function Note([string]$name, [bool]$ok, [string]$detail = '') {
	$Results.Add(('{0,-4} {1} {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $name, $detail).TrimEnd())
}

# www.microsoft.com times out now and then on one address family, which made
# results flap; this host has been steady over both
$ProbeHost = 'www.cloudflare.com'

function Test-Web([string]$family) {
	& curl.exe $family --silent --output NUL --connect-timeout 5 --max-time 8 "https://$ProbeHost/"
	$script:CurlExit = $LASTEXITCODE
	return ($LASTEXITCODE -eq 0)
}

# a connection made by this powershell process, which is never on the allowlist
function Test-Tcp([string]$name, [int]$port = 443) {
	$client = [System.Net.Sockets.TcpClient]::new()
	try { return $client.ConnectAsync($name, $port).Wait(5000) -and $client.Connected }
	catch { return $false }
	finally { $client.Dispose() }
}

function Get-FilterCount {
	$state = Join-Path $env:TEMP 'hotspotfw-wfpstate.xml'
	netsh wfp show state file="$state" | Out-Null
	$count = (Select-String -Path $state -Pattern ([regex]::Escape($Provider)) -AllMatches | ForEach-Object { $_.Matches.Count } | Measure-Object -Sum).Sum
	Remove-Item $state -ErrorAction SilentlyContinue
	return [int]$count
}

# waits until filters are present (or absent) and returns whether that happened
function Wait-Filters([bool]$present, [int]$seconds = 25) {
	$deadline = (Get-Date).AddSeconds($seconds)
	do {
		Start-Sleep -Seconds 1
		if (((Get-FilterCount) -gt 0) -eq $present) { return $true }
	} while ((Get-Date) -lt $deadline)
	return $false
}

# copies the exe to a scratch folder with an ini next to it, so settings stay in that folder
function Start-TestApp([string]$exe, [string[]]$settings = @(), [string[]]$allowed = @()) {
	Remove-Item $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
	New-Item -ItemType Directory -Force $WorkDir | Out-Null
	Copy-Item $exe $WorkDir

	if ($allowed) {
		$items = $allowed | ForEach-Object { "`t`t<item path=`"$([System.Security.SecurityElement]::Escape($_))`" is_enabled=`"true`"/>" }
		$xml = @('<?xml version="1.0" encoding="UTF-8"?>', '<root version="4" type="3" timestamp="1">', "`t<apps>") + $items + @("`t</apps>", '</root>')
		Set-Content (Join-Path $WorkDir 'profile.xml') ($xml -join "`r`n") -Encoding UTF8
	}

	$ini = @('[hotspotfw]', 'IsStartMinimized=false', 'IsNotificationsEnabled=false') + $settings
	Set-Content (Join-Path $WorkDir 'hotspotfw.ini') ($ini -join "`r`n") -Encoding Unicode

	$app = Start-Process (Join-Path $WorkDir 'hotspotfw.exe') -PassThru
	$deadline = (Get-Date).AddSeconds(20)
	while ($app.MainWindowHandle -eq [IntPtr]::Zero -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 300; $app.Refresh() }
	return $app
}

function Send-Command($app, [int]$id) {
	[Native.User32]::PostMessageW($app.MainWindowHandle, $WM_COMMAND, [IntPtr]$id, [IntPtr]::Zero) | Out-Null
}

function Get-Setting([string]$name) {
	$line = Get-Content (Join-Path $WorkDir 'hotspotfw.ini') | Where-Object { $_ -like "$name=*" } | Select-Object -First 1
	if ($line) { return $line.Substring($name.Length + 1) }
}

function Stop-TestApp($app) {
	Stop-Process -Id $app.Id -Force -ErrorAction SilentlyContinue
	$app.WaitForExit(10000) | Out-Null
	Start-Sleep -Seconds 2
}

# an unhandled exception does not end the process: routine writes a dump and shows a dialog, so
# a test that only asks whether the process is alive will not notice a crash
$CrashDir = Join-Path ([Environment]::GetFolderPath('Desktop')) 'hotspotfw_crash'

function Get-CrashCount {
	return @(Get-ChildItem $CrashDir -Filter '*.dmp' -ErrorAction SilentlyContinue).Count
}

function Note-NoCrash([string]$name, [int]$before) {
	$now = Get-CrashCount
	Note $name ($now -eq $before) $(if ($now -ne $before) { "$($now - $before) new dump(s) in $CrashDir" })
}

# message boxes the app puts up: found by window, read through ui automation
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;

public static class AppWin
{
	delegate bool EnumProc(IntPtr hwnd, IntPtr lparam);

	[DllImport("user32.dll")] static extern bool EnumWindows(EnumProc proc, IntPtr lparam);
	[DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, EnumProc proc, IntPtr lparam);
	[DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
	[DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
	[DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr hwnd, StringBuilder text, int count);
	[DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr hwnd, StringBuilder text, int count);
	[DllImport("user32.dll")] static extern IntPtr SendMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);

	static string ClassOf(IntPtr hwnd)
	{
		StringBuilder text = new StringBuilder(64);
		GetClassNameW(hwnd, text, text.Capacity);
		return text.ToString();
	}

	static string TextOf(IntPtr hwnd)
	{
		StringBuilder text = new StringBuilder(256);
		GetWindowTextW(hwnd, text, text.Capacity);
		return text.ToString();
	}

	// a visible dialog of the process that is not the given window
	public static IntPtr FindDialog(uint pid, IntPtr except)
	{
		IntPtr found = IntPtr.Zero;
		EnumWindows(delegate (IntPtr hwnd, IntPtr lparam)
		{
			uint owner;
			GetWindowThreadProcessId(hwnd, out owner);
			if (owner == pid && hwnd != except && IsWindowVisible(hwnd) && ClassOf(hwnd) == "#32770")
			{
				found = hwnd;
				return false;
			}
			return true;
		}, IntPtr.Zero);
		return found;
	}

	public static bool ClickButton(IntPtr dialog, string caption)
	{
		IntPtr button = IntPtr.Zero;
		EnumChildWindows(dialog, delegate (IntPtr hwnd, IntPtr lparam)
		{
			if (ClassOf(hwnd) == "Button" && TextOf(hwnd).Replace("&", "").StartsWith(caption, StringComparison.OrdinalIgnoreCase))
			{
				button = hwnd;
				return false;
			}
			return true;
		}, IntPtr.Zero);

		if (button == IntPtr.Zero)
			return false;

		SendMessageW(button, 0x00F5, IntPtr.Zero, IntPtr.Zero); // BM_CLICK
		return true;
	}
}
'@

function Wait-AppDialog($app, [int]$seconds = 15) {
	$deadline = (Get-Date).AddSeconds($seconds)
	do {
		$dialog = [AppWin]::FindDialog($app.Id, $app.MainWindowHandle)
		if ($dialog -ne [IntPtr]::Zero) { return $dialog }
		Start-Sleep -Milliseconds 400
	} while ((Get-Date) -lt $deadline)
	return [IntPtr]::Zero
}

function Get-DialogText([IntPtr]$dialog) {
	$element = [System.Windows.Automation.AutomationElement]::FromHandle($dialog)
	$all = $element.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
	return (@($all | ForEach-Object { $_.Current.Name }) | Where-Object { $_ }) -join ' | '
}

function Complete-Test([string]$log) {
	# anything the app wrote to its own error log is worth seeing
	Get-ChildItem $WorkDir -Filter *.log -ErrorAction SilentlyContinue | ForEach-Object {
		Get-Content $_.FullName | Select-Object -First 20 | ForEach-Object { $Results.Add("LOG  $_") }
	}

	Remove-Item $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
	$Results | Set-Content $log -Encoding utf8
	$Results
}
