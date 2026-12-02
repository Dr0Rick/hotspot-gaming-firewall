# Testing

Filter changes need administrator rights, and there is no way to test them without touching the
real network stack. The tests are written so the machine recovers by itself: filters are
temporary, and every script kills the app in a `finally` block.

Run them from an elevated PowerShell after building:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\failopen.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\modes.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\allowlist.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\dashboard.ps1
```

Each one copies the exe to a temporary folder and runs it in portable mode, so your own
settings and hotspot list are not touched. Results are printed as PASS / FAIL / SKIP lines and
written to `%TEMP%\hotspotfw-<name>.log`. Anything the app wrote to its own error log is
appended as `LOG` lines.

Internet access is interrupted while filtering is on: about 15 seconds for `failopen`,
30 for `modes`, 75 for `allowlist`.

| Script | Checks |
|---|---|
| `failopen.ps1` | a program outside the allowlist is blocked; after the process is killed no WFP object with our provider GUID is left and connectivity is back |
| `modes.ps1` | automatic, gaming and normal mode switch filtering as expected; marking the connected Wi-Fi network as a hotspot turns filtering on in automatic mode and unmarking turns it off; the network name is stored hex-encoded |
| `allowlist.ps1` | with filtering on for a minute, an allowed program keeps connecting over IPv4 and IPv6 while one outside the allowlist cannot |

| `dashboard.ps1` | the dashboard is the only window at start; allowed apps are listed; Remove takes one off the list; Advanced opens the old window. Filtering stays off, so nothing is interrupted |
| `restore.ps1` | starts once to write settings, saves a window position on a second screen, starts again and checks no crash dump appeared (`BUGS.md` B8). Skipped with one screen. Filtering stays off |
| `advanced.ps1` | opens the advanced window in dark and light, saves pictures of it, and moves it between screens to check it survives a scaling change (`BUGS.md` B8). Filtering stays off |
| `usage.ps1` | turns filtering on, pulls a known amount with an allowed program (`-DownloadMegabytes`, 10 by default; use 3 on a slow hotspot), compares the Windows adapter counters with what the app shows, and saves pictures of the Data used card before, during and after. Filtering is on for about 40 s |
| `preset.ps1` | resolves the Apex, Steam, EA app and Easy Anti-Cheat paths from the registry the same way `preset.c` does, then runs the app, picks the Apex preset from Add app and checks that exactly those files ended up on the allowlist and that a second run has nothing left to add. Cuts nothing: the preset does not turn filtering on. Without an elevated shell it prints the list and skips the app part |

| `update.ps1` | presses "Check for updates" and reads the answer: GitHub was reached over a verified connection and the answer names a version. Needs a connection; an offer to download is declined. Filtering stays off |
| `installer.ps1` | installs the newest setup program from `dist` silently, lets a first run write its settings, adds the autostart value, the elevated task and a crash folder under the names the app uses, uninstalls, and checks all of it is gone. Refuses to run where the app is installed or has settings, so it cannot delete a real configuration |

On a PC without the game `preset.ps1` checks the other half: the app says nothing was found,
asks nothing more and adds nothing.

`screenshot.ps1` is not a test: it saves pictures of the dashboard (light and dark, filtering
off and on, empty list) to `%TEMP%\hotspotfw-shots` so a change can be looked at. The pictures
contain the name of your Wi-Fi network.

`modes.ps1` skips the hotspot part when no Wi-Fi network is connected. The IPv6 checks are
skipped when the network has no IPv6.

## Manual checks

- Hover the tray icon: the tooltip shows the connected Wi-Fi network name.
- Turn the Hotspot switch on, leave the mode on Automatic, then disconnect and reconnect Wi-Fi:
  filtering should go off and come back.
- Add app: pick a program, check it appears in the list, and that it can connect while
  filtering is on.
- Add app - Apex Legends and its launchers: the list in the confirmation matches what
  `tests/preset.ps1` prints, the entries appear on the dashboard afterwards, and a second run
  says everything is already allowed. Then, on a hotspot with filtering on, the game signs in
  and a match can be played.
- Use the window with the keyboard only: Tab through every control, Space or Enter to press,
  Esc to close.
- `hotspotfw.exe -uninstall` while filtering is on asks for confirmation, then removes the
  filters.

## When a test says the app is still running

An unhandled exception does not end the process: routine writes a minidump to
`Desktophotspotfw_crash` and shows a dialog, so the process is alive and a check for that
alone passes. Use `Note-NoCrash` from `common.ps1`, which counts the dumps before and after.
To read a dump without a debugger: parse its exception record for the module RVA, build once
with `GenerateMapFile` to name the function, and check the module checksum in the dump to be
sure which build crashed (`BUGS.md` B8).

## If something goes wrong

Close the app, or run `hotspotfw.exe -uninstall`, or restart the PC. Any of these removes the
filters. To see what is installed:

```powershell
netsh wfp show state file=state.xml   # elevated
Select-String state.xml -Pattern 'cae1cbbe-a5b4-4786-a599-c958f33de7a1'
```

If a mode change seems to do nothing, look at `hotspotfw_debug.log` next to the ini file.

## Not covered yet

Real Wi-Fi connect and disconnect, sleep and resume, several adapters at once, VPN, and
resource measurements. They are listed in `PROGRESS.md`.
