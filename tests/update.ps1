#Requires -RunAsAdministrator
# Presses "Check for updates" and reads the answer. It talks to github.com, so it needs a
# connection; filtering stays off. Nothing is downloaded: an offer to download is declined.
param(
	[string]$Exe = (Join-Path $PSScriptRoot '..\bin\64\hotspotfw.exe'),
	[string]$Log = (Join-Path $env:TEMP 'hotspotfw-update.log')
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

		if ($text -match 'is out') { [AppWin]::ClickButton($dialog, 'Cancel') | Out-Null }
		else { [AppWin]::ClickButton($dialog, 'OK') | Out-Null }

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
