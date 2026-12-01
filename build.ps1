# usage: .\build.ps1 [-Configuration Release|Debug] [-Platform x64|ARM64] [-Clean]
param(
	[ValidateSet('Release', 'Debug')][string]$Configuration = 'Release',
	[ValidateSet('x64', 'ARM64')][string]$Platform = 'x64',
	[switch]$Clean
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found: install Visual Studio or Build Tools with the C++ workload.' }

$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found.' }

$sln = Join-Path $root 'simplewall.sln'
$log = Join-Path $root 'x64\build.log'
New-Item -ItemType Directory -Force (Split-Path $log) | Out-Null

$common = @("-p:Configuration=$Configuration", "-p:Platform=$Platform", '-nologo')

if (-not (Test-Path (Join-Path $root 'packages'))) {
	& $msbuild $sln -t:Restore -p:RestorePackagesConfig=true @common -v:quiet | Out-Null
	if ($LASTEXITCODE -ne 0) { throw 'NuGet restore failed.' }
}

$target = if ($Clean) { '-t:Rebuild' } else { '-t:Build' }
$timer = [Diagnostics.Stopwatch]::StartNew()
$output = & $msbuild $sln $target @common -m -v:minimal
$code = $LASTEXITCODE
$output | Set-Content -Path $log -Encoding utf8

$diag = @($output | Where-Object { $_ -match ': (fatal )?(error|warning) ' } |
	ForEach-Object { ($_ -replace '\s*\[[^\]]*\]\s*$', '').Replace("$root\", '').Trim() } | Sort-Object -Unique)
$errors = @($diag | Where-Object { $_ -match ': (fatal )?error ' })
$warnings = @($diag | Where-Object { $_ -match ': warning ' })

'{0} {1}: exit={2} errors={3} warnings={4} ({5}s)' -f $Configuration, $Platform, $code, $errors.Count, $warnings.Count, [int]$timer.Elapsed.TotalSeconds
$errors | Select-Object -First 10
$warnings | Select-Object -First 5

$arch = if ($Platform -eq 'x64') { '64' } else { 'arm64' }
$exe = Get-ChildItem (Join-Path $root "bin\$arch") -Filter *.exe -ErrorAction SilentlyContinue | Select-Object -First 1
if ($code -eq 0 -and $exe) { '{0}: {1:N0} bytes' -f $exe.Name, $exe.Length }

exit $code
