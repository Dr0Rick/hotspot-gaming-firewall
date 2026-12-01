# Testing

Filter changes need administrator rights, and there is no way to test them without touching the
real network stack. The tests are written so the machine recovers by itself: filters are
temporary, and every script kills the app in a `finally` block.

## Fail-open test

Checks the two properties everything else depends on: programs outside the allowlist are
blocked while filtering is on, and nothing is left behind when the process dies.

```powershell
# elevated PowerShell, after building
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\failopen.ps1
```

It copies the exe to a temporary folder (portable mode, so your settings are not touched),
starts it, turns filtering on, then:

1. confirms WFP objects with this app's provider GUID exist
2. confirms `curl.exe` cannot connect over IPv4, and over IPv6 if the network has it
3. kills the process
4. confirms no object with the provider GUID remains and `curl.exe` connects again

Internet access is interrupted for roughly 15 seconds while it runs. Results are printed and
also written to `%TEMP%\hotspotfw-failopen.log`.

## Manual checks

- Hover the tray icon: the tooltip shows the connected Wi-Fi network name. Disconnect and
  reconnect Wi-Fi and it should follow within a second or two.
- `hotspotfw.exe -uninstall` while filtering is on asks for confirmation, then removes the
  filters.

## If something goes wrong

Close the app, or run `hotspotfw.exe -uninstall`, or restart the PC. Any of these removes the
filters. To see what is installed:

```powershell
netsh wfp show state file=state.xml   # elevated
Select-String state.xml -Pattern 'cae1cbbe-a5b4-4786-a599-c958f33de7a1'
```

## Not covered yet

Sleep and resume, several adapters at once, VPN, automatic profile switching, and resource
measurements. They are listed in `PROGRESS.md`.
