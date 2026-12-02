#Requires -RunAsAdministrator
# Presses "Check for updates" and reads the answer. It talks to github.com, so it needs a
# connection; filtering stays off. Nothing is downloaded: an offer to download is declined.
# With -Download and a build older than the latest release, the offer is accepted instead: the
# file has to arrive in the Downloads folder, and is deleted again afterwards.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-update.log'),
	[switch]$Download
)

. (Join-Path $PSScriptRoot 'common.ps1')

$IDC_DASH_UPDATE = 967

$crashes = Get-CrashCount
$app = Start-TestApp $Exe

try {
	Start-Sleep -Seconds 2
	Send-Command $app $IDC_DASH_UPDATE

	$dialog = Wait-AppDialog $app 40
	Note 'the check answered' ($dialog -ne [IntPtr]::Zero)

	if ($dialog -ne [IntPtr]::Zero) {
		$text = Get-DialogText $dialog
		$Results.Add("INFO answer: $text")

		# a certificate that does not validate, or no connection, ends in the "could not reach" box
		Note 'github was reached over a verified connection' ($text -notmatch 'Could not reach')
		Note 'the answer names a version' ($text -match 'newest version|is out')

		$downloads = (New-Object -ComObject Shell.Application).NameSpace('shell:Downloads').Self.Path
		$existing = @(Get-ChildItem $downloads -Filter 'hotspotfw-*-setup.exe' -ErrorAction SilentlyContinue)

		if ($text -notmatch 'is out') {
			[AppWin]::ClickButton($dialog, 'OK') | Out-Null
			if ($Download) { $Results.Add('SKIP download (this build is not older than the latest release)') }
		}
		elseif (-not $Download) {
			[AppWin]::ClickButton($dialog, 'Cancel') | Out-Null
		}
		elseif ($existing.Count) {
			# never overwrite or delete a setup file the user downloaded
			[AppWin]::ClickButton($dialog, 'Cancel') | Out-Null
			$Results.Add("SKIP download ($($existing[0].Name) is already in Downloads)")
		}
		else {
			[AppWin]::ClickButton($dialog, 'OK') | Out-Null

			# wait for the file to be there and no longer held open by the app
			$file = $null
			$deadline = (Get-Date).AddSeconds(120)

			while ((Get-Date) -lt $deadline) {
				Start-Sleep -Seconds 1
				$file = Get-ChildItem $downloads -Filter 'hotspotfw-*-setup.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
				if (-not $file) { if (Wait-AppDialog $app 1) { break } else { continue } }
				try { $stream = [IO.File]::Open($file.FullName, 'Open', 'Read', 'None'); $stream.Close(); if ($file.Length -gt 0) { break } } catch { }
			}

			$file = Get-ChildItem $downloads -Filter 'hotspotfw-*-setup.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
			Note 'the release file arrived in Downloads' ([bool]$file -and $file.Length -gt 100KB)

			if ($file) {
				$Results.Add("INFO downloaded $($file.Name), $($file.Length) bytes, sha256 $((Get-FileHash $file.FullName -Algorithm SHA256).Hash.ToLower())")
				Remove-Item $file.FullName -Force
			}

			$failed = Wait-AppDialog $app 2
			if ($failed -ne [IntPtr]::Zero) {
				$Results.Add("INFO app said: $(Get-DialogText $failed)")
				[AppWin]::ClickButton($failed, 'OK') | Out-Null
			}
		}

		Start-Sleep -Seconds 1
		Note 'nothing further is asked' ((Wait-AppDialog $app 3) -eq [IntPtr]::Zero)
	}

	Note-NoCrash 'no crash' $crashes
	Note 'filtering stayed off' ((Get-FilterCount) -eq 0)
}
finally {
	Stop-TestApp $app
}

Complete-Test $Log
