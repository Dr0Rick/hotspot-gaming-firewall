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

function Complete-Test([string]$log) {
	# anything the app wrote to its own error log is worth seeing
	Get-ChildItem $WorkDir -Filter *.log -ErrorAction SilentlyContinue | ForEach-Object {
		Get-Content $_.FullName | Select-Object -First 20 | ForEach-Object { $Results.Add("LOG  $_") }
	}

	Remove-Item $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
	$Results | Set-Content $log -Encoding utf8
	$Results
}
