# Two parts. The first resolves the Apex, Steam, EA app and Easy Anti-Cheat paths from the
# registry the same way src\preset.c does, and needs no build and no elevation. The second runs
# the app, picks "Apex Legends and its launchers" from Add app, and compares what ended up in
# the allowlist with that list; it needs an elevated shell and is skipped without one. Nothing
# here turns filtering on, so no connection is cut.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-preset.log')
)

. (Join-Path $PSScriptRoot 'common.ps1')

$IDM_DASH_ADD_PRESET = 965
$Found = [System.Collections.Generic.List[object]]::new()

function Get-RegString([string]$key, [string]$value) {
	$item = Get-ItemProperty $key -Name $value -ErrorAction SilentlyContinue
	if (-not $item) { return $null }
	$string = [string]$item.$value
	return $string.Trim('"', ' ').Replace('\??\', '')
}

function Add-Found([string]$path, [string]$label) {
	if (-not $path) { return }
	if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { return }
	if ($Found | Where-Object { $_.Path -eq $path }) { return }
	$Found.Add([pscustomobject]@{ Label = $label; Path = $path })
}

function Add-GameDirectory([string]$directory) {
	if (-not $directory) { return }
	Add-Found (Join-Path $directory 'r5apex_dx12.exe') 'Apex Legends'
	Add-Found (Join-Path $directory 'r5apex.exe') 'Apex Legends'
	Add-Found (Join-Path $directory 'EAAntiCheat.GameServiceLauncher.exe') 'Anti-cheat'
}

# the game, wherever the EA install put it
Add-GameDirectory (Get-RegString 'HKLM:\SOFTWARE\Respawn\Apex' 'Install Dir')

# a Steam copy of the game, in any library
$steam = Get-RegString 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam' 'InstallPath'
if (-not $steam) { $steam = Get-RegString 'HKCU:\Software\Valve\Steam' 'SteamPath' }

if ($steam) {
	$before = $Found.Count
	$libraries = @($steam)

	$vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'

	if (Test-Path -LiteralPath $vdf) {
		$libraries += [regex]::Matches((Get-Content $vdf -Raw), '"path"\s*"([^"]+)"') |
			ForEach-Object { $_.Groups[1].Value.Replace('\\', '\') }
	}

	foreach ($library in $libraries) { Add-GameDirectory (Join-Path $library 'steamapps\common\Apex Legends') }

	# Steam itself only matters when a Steam copy was found
	if ($Found.Count -ne $before) {
		Add-Found (Join-Path $steam 'steam.exe') 'Steam'
		Add-Found (Join-Path $steam 'bin\cef\cef.win64\steamwebhelper.exe') 'Steam (web helper)'
		Add-Found (Join-Path $steam 'bin\cef\cef.win7x64\steamwebhelper.exe') 'Steam (web helper)'
	}
}

# the EA app, which does the sign-in
foreach ($value in 'DesktopAppPath', 'LauncherAppPath', 'ClientPath') {
	Add-Found (Get-RegString 'HKLM:\SOFTWARE\Electronic Arts\EA Desktop' $value) 'EA app'
}

$ea = Get-RegString 'HKLM:\SOFTWARE\Electronic Arts\EA Desktop' 'InstallLocation'

if ($ea) {
	foreach ($helper in 'EABackgroundService.exe', 'EALocalHostSvc.exe', 'EALaunchHelper.exe', 'EACefSubProcess.exe') {
		Add-Found (Join-Path $ea "EA Desktop\$helper") 'EA app (helper)'
	}
}

# the anti-cheats, from the services they register; the EAAntiCheat service is a driver
foreach ($service in 'EasyAntiCheat_EOS', 'EasyAntiCheat', 'EAAntiCheatService') {
	$path = Get-RegString "HKLM:\SYSTEM\CurrentControlSet\Services\$service" 'ImagePath'
	if ($path -and $path.ToLower().EndsWith('.exe')) { Add-Found $path 'Anti-cheat' }
}

# on a PC without the game the app has to say so and add nothing
$nothing = ($Found.Count -eq 0)

if ($nothing) {
	$Results.Add('SKIP game, launcher and anti-cheat checks (none of them is installed on this PC)')
}
else {
	Note 'game found' ([bool]($Found | Where-Object { $_.Label -eq 'Apex Legends' }))
	Note 'launcher found' ([bool]($Found | Where-Object { $_.Label -like 'EA app*' -or $_.Label -like 'Steam*' }))
	Note 'anti-cheat found' ([bool]($Found | Where-Object { $_.Label -like '*Anti*' }))
}

foreach ($entry in $Found) { $Results.Add(('{0,-4} {1} - {2}' -f 'LIST', $entry.Label, $entry.Path)) }

$is_elevated = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

if (-not $is_elevated -or -not (Test-Path $Exe)) {
	$Results.Add('SKIP the app part needs an elevated shell and a build in bin\64')
	$Results | Set-Content $Log -Encoding utf8
	return $Results
}

Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;

public static class PresetWin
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

	// the task dialog the preset puts up: a visible dialog of this process that is not the dashboard
	public static IntPtr FindDialog(uint pid, IntPtr dashboard)
	{
		IntPtr found = IntPtr.Zero;
		EnumWindows(delegate (IntPtr hwnd, IntPtr lparam)
		{
			uint owner;
			GetWindowThreadProcessId(hwnd, out owner);
			if (owner == pid && hwnd != dashboard && IsWindowVisible(hwnd) && ClassOf(hwnd) == "#32770")
			{
				found = hwnd;
				return false;
			}
			return true;
		}, IntPtr.Zero);
		return found;
	}

	// clicks a button of the dialog by its text, without needing the keyboard focus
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

function Wait-Dialog($app, [int]$seconds = 15) {
	$deadline = (Get-Date).AddSeconds($seconds)
	do {
		$dialog = [PresetWin]::FindDialog($app.Id, $app.MainWindowHandle)
		if ($dialog -ne [IntPtr]::Zero) { return $dialog }
		Start-Sleep -Milliseconds 400
	} while ((Get-Date) -lt $deadline)
	return [IntPtr]::Zero
}

function Get-AllowedPaths {
	$profile_path = Join-Path $WorkDir 'profile.xml'
	if (-not (Test-Path $profile_path)) { return @() }
	return ([xml](Get-Content $profile_path -Raw)).root.apps.item | ForEach-Object { $_.path }
}

$app = Start-TestApp $Exe
$ok = $app.MainWindowHandle -ne [IntPtr]::Zero
Note 'app started' $ok

if ($ok) {
	Send-Command $app $IDM_DASH_ADD_PRESET

	$dialog = Wait-Dialog $app

	if ($nothing) {
		$before = @(Get-AllowedPaths).Count

		Note 'says the game was not found' ($dialog -ne [IntPtr]::Zero)

		if ($dialog -ne [IntPtr]::Zero) { [PresetWin]::ClickButton($dialog, 'OK') | Out-Null }

		Start-Sleep -Seconds 1
		Note 'asks nothing after that' ((Wait-Dialog $app 3) -eq [IntPtr]::Zero)
		Note 'adds nothing to the allowlist' (@(Get-AllowedPaths).Count -eq $before)

		$dialog = [IntPtr]::Zero
	}
	else {
		Note 'preset asks first' ($dialog -ne [IntPtr]::Zero)
	}

	if ($dialog -ne [IntPtr]::Zero) {
		Note 'confirmation accepted' ([PresetWin]::ClickButton($dialog, 'OK'))

		Start-Sleep -Seconds 3

		$allowed = @(Get-AllowedPaths)

		# the rest of the list is what the app itself puts there on a first run (its own path,
		# the system entries and the services of the internal rules), so only the folders the
		# preset reads are compared
		$directories = @($Found | ForEach-Object { Split-Path $_.Path -Parent } | Sort-Object -Unique)

		$missing = @($Found | Where-Object { $allowed -notcontains $_.Path })
		$extra = @($allowed | Where-Object { $path = $_; $Found.Path -notcontains $path -and ($directories | Where-Object { $path -like "$_\*" }) })

		Note 'every found file is allowed' ($missing.Count -eq 0) ($missing.Path -join '; ')
		Note 'nothing extra from those folders' ($extra.Count -eq 0) ($extra -join '; ')

		# a second run has nothing left to add
		Send-Command $app $IDM_DASH_ADD_PRESET

		$dialog = Wait-Dialog $app

		if ($dialog -ne [IntPtr]::Zero) {
			[PresetWin]::ClickButton($dialog, 'OK') | Out-Null

			$dialog = Wait-Dialog $app 8
			Note 'second run adds nothing' ($dialog -ne [IntPtr]::Zero)

			if ($dialog -ne [IntPtr]::Zero) { [PresetWin]::ClickButton($dialog, 'OK') | Out-Null }
		}
		else {
			Note 'second run adds nothing' $false 'no confirmation appeared'
		}
	}
}

Stop-TestApp $app

Note 'filtering stayed off' ((Get-FilterCount) -eq 0)

Complete-Test $Log
