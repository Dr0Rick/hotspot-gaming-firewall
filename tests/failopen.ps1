#Requires -RunAsAdministrator
# Turns filtering on, checks that a program outside the allowlist is blocked, kills the app
# and checks that everything is gone again. Internet access is cut for about 15 seconds.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-failopen.log')
)

$provider = '{cae1cbbe-a5b4-4786-a599-c958f33de7a1}'
$IDM_TRAY_START = 305
$WM_COMMAND = 0x0111

Add-Type -Namespace Native -Name User32 -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);
'@

$results = [System.Collections.Generic.List[string]]::new()
function Note([string]$name, [bool]$ok, [string]$detail = '') {
	$results.Add(('{0,-4} {1} {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $name, $detail).TrimEnd())
}

function Test-Web([string]$family) {
	& curl.exe $family --silent --output NUL --max-time 6 https://www.microsoft.com/
	return ($LASTEXITCODE -eq 0)
}

function Get-FilterCount {
	$state = Join-Path $env:TEMP 'hotspotfw-wfpstate.xml'
	netsh wfp show state file="$state" | Out-Null
	$count = (Select-String -Path $state -Pattern ([regex]::Escape($provider)) -AllMatches | ForEach-Object { $_.Matches.Count } | Measure-Object -Sum).Sum
	Remove-Item $state -ErrorAction SilentlyContinue
	return [int]$count
}

$work = Join-Path $env:TEMP 'hotspotfw-test'
Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $work | Out-Null
Copy-Item $Exe $work

# an ini next to the exe keeps all settings inside the test folder
Set-Content (Join-Path $work 'hotspotfw.ini') "[hotspotfw]`r`nIsStartMinimized=false`r`nIsNotificationsEnabled=false" -Encoding Unicode

$hadV4 = Test-Web '-4'
$hadV6 = Test-Web '-6'
Note 'baseline: no provider objects' ((Get-FilterCount) -eq 0)
Note 'baseline: IPv4 reachable' $hadV4

$app = Start-Process (Join-Path $work 'hotspotfw.exe') -PassThru

try {
	$deadline = (Get-Date).AddSeconds(20)
	while ($app.MainWindowHandle -eq [IntPtr]::Zero -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 300; $app.Refresh() }
	Note 'app window created' ($app.MainWindowHandle -ne [IntPtr]::Zero)

	[Native.User32]::PostMessageW($app.MainWindowHandle, $WM_COMMAND, [IntPtr]$IDM_TRAY_START, [IntPtr]::Zero) | Out-Null

	$deadline = (Get-Date).AddSeconds(20)
	do { Start-Sleep -Seconds 1; $objects = Get-FilterCount } while ($objects -eq 0 -and (Get-Date) -lt $deadline)
	Note 'filters installed' ($objects -gt 0) "($objects references)"

	Start-Sleep -Seconds 2
	Note 'IPv4 blocked for a program outside the allowlist' (-not (Test-Web '-4'))
	if ($hadV6) { Note 'IPv6 blocked for a program outside the allowlist' (-not (Test-Web '-6')) }
	else { $results.Add('SKIP IPv6 block (no IPv6 connectivity on this network)') }

	$app.Refresh()
	$results.Add(('INFO private {0:N1} MB, working set {1:N1} MB, handles {2}' -f ($app.PrivateMemorySize64 / 1MB), ($app.WorkingSet64 / 1MB), $app.HandleCount))
}
finally {
	Stop-Process -Id $app.Id -Force -ErrorAction SilentlyContinue
	$app.WaitForExit(10000) | Out-Null
}

Start-Sleep -Seconds 2
Note 'after kill: no provider objects' ((Get-FilterCount) -eq 0)
Note 'after kill: IPv4 reachable' (Test-Web '-4')

Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
$results | Set-Content $Log -Encoding utf8
$results
