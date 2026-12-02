# Progress

Updated 2026-12-02.

## Review of 0.1.0 on the first PC (2026-12-02)

The commits made on the second PC were pulled, built (0 errors, 0 warnings) and run here, a PC
with two screens, IPv4 and IPv6, and no game installed. `dashboard`, `restore`, `advanced`,
`modes`, `failopen`, `usage` and `allowlist` pass; `preset` failed only because it assumed the
game is installed, and now checks the "not found" path instead.

A review of the same commits found the faults in `BUGS.md` B9 to B12. B9, B10 and B11 are fixed
in the tree, the version is 0.2.0 (see B10 for why not 0.1.1) and the installer builds. B12 is
open.

The 0.2.0 build then passed all nine scripts here: `update` (GitHub answered over a verified
connection: "You have the newest version (0.2.0)"), `installer` (after uninstalling, the
program folder, settings folder, autostart value, elevated task and crash folder are gone),
`preset` (the not-found path), `dashboard`, `restore`, `modes`, `failopen`, `usage` and
`allowlist`. 16.5 MB private with filtering on.

0.2.0 was released on GitHub on 2026-12-02 (tag `v0.2.0`, `hotspotfw-0.2.0-setup.exe`, SHA-256
`aaf5f8a0...3255b50`, also in the release notes). After that the update path was run for real
with a throwaway build reporting 0.1.9 (`tests\update.ps1 -Download`): it offered v0.2.0,
saved the installer in Downloads, and the saved file's hash equals the published one.

Also changed in the preset: paths from the registry and from Steam's library file are used only
when they are on a local drive, the library file's size is checked before it is read, and it is
decoded as UTF-8.

## Roadmap

| # | Milestone | Status |
|---|---|---|
| 0 | Find a buildable base, build and run the original | done 2026-12-01 |
| 1 | Safety baseline: own identity and GUIDs, dynamic session, remove system-security features, recovery command | done 2026-12-01, fail-open verified |
| 2 | Network detection: SSID, interface notifications, resume | done; real connect/disconnect not exercised yet |
| 3 | Profiles: normal / gaming / custom, SSID mapping, automatic and manual switching | modes and hotspot list done and tested; custom profiles next |
| 4 | Application management: installed apps, running processes, browse, search, presets, Apex/Steam/EA/EAC detection | Apex preset done and tested; the rest todo |
| 5 | Data usage: speeds, totals, per-app, blocked attempts, limits, storage | session totals and speed built, not run yet; per-app todo |
| 6 | Interface: dashboard, application list, usage, settings, dark/light | dashboard, usage card and the advanced window done and tested; settings page todo |
| 7 | Tray menu and background operation | todo |
| 8 | Tests: filtering over IPv4/IPv6, recovery, sleep/resume, multi-adapter; benchmarks | todo |
| 9 | Packaging: portable build, installer, uninstall cleanup, BUILD, TESTING | installer done and installed on the owner PC; portable build todo |

## Done

- Base selected and verified (`DECISIONS.md` D1). Original builds: Release x64, 0 errors,
  0 warnings, about 985 KB. It runs, relaunching itself elevated.
- routine vendored; the project builds from a self-contained tree.
- Updater removed; verified absent from the binary (no `WINHTTP.dll` import, no update URL).
- `build.ps1` build script with a short summary.
- Milestone 1 code, built clean (0 errors, 0 warnings, 978 KB):
  - WFP session opened with `FWPM_SESSION_FLAG_DYNAMIC`; persistent flags removed from provider,
    sublayer, callouts and filters; boot-time filter group removed.
  - Removed: Windows Firewall on/off prompt, Windows Update "fix", WFP engine ACL rewrite,
    privilege and process-priority elevation, `-install` options.
  - `-uninstall` deletes everything under our provider after a confirmation.
  - New name, executable (`hotspotfw.exe`), version 0.1.0, provider/sublayer/tray GUIDs.

- Milestone 2 code, built clean (982 KB): `netwatch.c` reads the connected Wi-Fi name through
  WLAN notifications and shows it in the tray tooltip; re-read on resume. Nothing acts on it yet.
- `tests/failopen.ps1` and `TESTING.md`.

- Milestone 3, first part (976 KB): `netprofile.c` with automatic / gaming / normal modes and a
  hotspot list, tray menu items for both, ACL lock-down and engine option changes removed.

- Milestone 6, first part (997 KB): `dashboard.c` and `ui.c`. Status card, mode segments,
  Wi-Fi card with hotspot switch, allowed apps list with Add and Remove, Advanced, Restore
  network access; light, dark and high-contrast colours; per-monitor DPI. The old window opens
  only through Advanced.

- Milestone 4, first part (1,006,592 bytes): `preset.c` and `preset.h`, the Apex Legends
  preset. It reads the install locations out of the registry (`DECISIONS.md` D14), keeps only
  the files that are on disk, and adds them to the allowlist enabled. "Add app" on the
  dashboard is now a two-item menu, "Apex Legends and its launchers" and "Choose a program"
  (`IDM_DASH_ADD_PRESET`, `IDM_DASH_ADD_BROWSE`); both are plain window commands, so a test
  can post them without the menu. Before adding anything it lists what it found and says that
  the launcher downloads game updates over the same connection, so those downloads cannot be
  kept off the hotspot.

- Milestone 5, first part, and milestone 4, second pass (1,021,440 bytes):
  - `usage.c` and the "Data used" card (`DECISIONS.md` D16).
  - The Apex preset also takes the rest of the EA client, `EALocalHostSvc.exe`,
    `EALaunchHelper.exe` and `EACefSubProcess.exe`, and the EA anti-cheat service
    (`EAAntiCheatService`, `C:\Program Files\EA\AC\...`) from its service entry. Image paths
    that are not `.exe` are skipped, which keeps the `EAAntiCheat` driver out. Found by
    comparing the preset against the processes that showed up while the game ran.
  - `update.c` and the "Check for updates" button (`DECISIONS.md` D15). `WINHTTP.dll` is in
    the import table again, as that decision requires.
  - Donations removed: the PayPal toolbar button and image, the `IDM_DONATE` command, the
    About dialog's donate section, and the README line pointing at upstream's donate page.

## Verified at runtime

2026-12-01, elevated, Windows 11 26200, Wi-Fi network with IPv4 and IPv6. All four scripts pass
against the build with the dashboard.

- `tests/dashboard.ps1`: only the dashboard is visible at start; allowed apps are listed; Remove
  takes one off; Advanced opens the old window.
- Dashboard looked at in light and dark, filtering on and off, and with an empty list
  (`tests/screenshot.ps1`), at 125 percent scaling.

- `tests/failopen.ps1`: filters installed (338 objects under our provider); a program outside
  the allowlist is blocked; after `Stop-Process -Force` no provider objects are left and
  connectivity is back.
- `tests/modes.ps1`: automatic with an unregistered network leaves filters off; gaming turns
  them on; normal removes them; marking the connected network as a hotspot turns them on in
  automatic mode and unmarking removes them; the name is stored as hex.
- `tests/allowlist.ps1`: with filtering on for 60 s an allowed program connects over IPv4 and
  IPv6 the whole time (so DNS works too) and a program outside the allowlist cannot connect.

Second PC, 2026-12-01, elevated, Windows 11 26300, Wi-Fi with IPv4 only (no IPv6, so those
checks are skipped). This one has Apex Legends installed through the EA app. Build is
1,006,592 bytes, 0 errors, 0 warnings. All five scripts pass.

- `tests/preset.ps1`: the six paths the registry gives (listed under "Pending verification")
  are all on the allowlist after picking the preset, nothing else from those folders is, a
  second run reports there was nothing left to add, and filtering stays off throughout.
- `dashboard`, `failopen` (338 provider objects, gone after the kill), `modes` and `allowlist`
  pass here as well. On the first `allowlist` run the first request after the filters went on
  timed out and so did the one right after the kill; both passed on a rerun with no change in
  between, so the network was the cause, not the filters.
- `tests/usage.ps1`: filtering on, 3 MB pulled by an allowed program, and the card read
  "3.13 MB down, 156 KB up" against 3.1 MB down and 0.2 MB up from `Get-NetAdapterStatistics`
  over the same stretch. The caption counts the elapsed time and says "now stopped" once
  filtering ends, with the figures still on screen. Pictures in `%TEMP%\hotspotfw-shots`.
- The preset now puts ten entries on the list (the four EA helpers and the EA anti-cheat
  service included) and still adds nothing else from those folders.

2026-12-01, same PC, after the advanced window rework (`DECISIONS.md` D17), build 1,018,368
bytes: `failopen`, `modes`, `allowlist`, `preset` and `dashboard` all pass, so dropping the
three rule tabs and the Blocklist menu broke nothing the tests cover. The window was looked at
in dark and light with `tests/advanced.ps1`.

Three things were wrong in the first build of the Data used card and are fixed: an em dash
written as a literal character came out as mojibake (source files stay ASCII with `\uXXXX`
escapes, `BUGS.md` B1), the line was too long for the card and ended in an ellipsis, and the
three footer buttons overlapped at 125 percent scaling. The footer now splits the width in
three with a fixed gap.

## Pending verification

1. A real Wi-Fi change: connect to and leave a registered network, sleep and resume.
2. `hotspotfw.exe -uninstall` asks, then removes the filters; exits quietly when none exist.
3. Idle CPU over 60 s, and memory when minimized to the tray.
4. Dashboard: Add app through the file dialog, keyboard-only use, moving between monitors with
   different scaling, 100 and 200 percent, high contrast.
5. The Apex preset against a real game session. What it finds on the PC that has the game
   (2026-12-01) and puts on the allowlist:

   ```
   C:\Program Files\EA Games\Apex\r5apex_dx12.exe
   C:\Program Files\EA Games\Apex\EAAntiCheat.GameServiceLauncher.exe
   C:\Program Files\Electronic Arts\EA Desktop\EA Desktop\EADesktop.exe
   C:\Program Files\Electronic Arts\EA Desktop\EA Desktop\EALauncher.exe
   C:\Program Files\Electronic Arts\EA Desktop\EA Desktop\EABackgroundService.exe
   C:\Program Files (x86)\EasyAntiCheat_EOS\EasyAntiCheat_EOS.exe
   ```

   Still unseen: a Steam copy of the game and the `libraryfolders.vdf` walk (Steam is
   installed here but holds no games), and whether Apex actually plays with only these
   allowed.

## Left over from milestone 1

- Settings dialog still has handlers for the removed boot-time option (`IDC_INSTALLBOOTTIMEFILTERS_CHK`
  in `main.c`); they go away with the settings rewrite in milestone 6.
- Private-range permits in `_wfp_create2filters` (`BUGS.md` B3).
- The app still adds itself to the allowlist on first run (`_app_profile_load_fallback`); it
  makes no connections, so that entry should go.

## Milestone 3, remaining

- Custom profiles: more than one allowlist, assignable per network. `ITEM_APP` already has an
  unused `profile` field that is saved to `profile.xml`; look at that first.
- Default behaviour for networks that are not registered (currently always normal).
- List and remove registered hotspots in settings (needs the names decoded from hex).
- Fallback when Windows will not give out the Wi-Fi name.
- About dialog text and donation links still describe upstream; reword to credit it explicitly.
- `bin/i18n` and `bin/simplewall.lng` are upstream translations and are no longer loaded.

## Installer

`installer\hotspotfw.iss` builds a normal Windows installer with Inno Setup 6:

```powershell
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer\hotspotfw.iss
```

The result is `dist\hotspotfw-<version>-setup.exe`, about 2.5 MB. It installs for all users into
Program Files, which needs administrator rights, and offers a desktop shortcut. Only the
executable ships: the internal rules are a resource inside it and settings go to
`%APPDATA%\Dr0Rick\Hotspot Gaming Firewall`. Uninstalling closes the program first; the filters
are in a dynamic session, so they go with the process and nothing is left behind.

Silent install, the way it was tested here:

```powershell
dist\hotspotfw-0.1.0-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /TASKS=desktopicon
```

The program is single instance: starting a second copy hands over to the one already running
and exits, so close it before testing another build.
## Measurements

| Date | Build | Private | Working set | Idle CPU | Notes |
|---|---|---|---|---|---|
| 2026-12-01 | original simplewall d6fa5dfa | 17.6 MB | 52.3 MB | not measured | window open, filters off |
| 2026-12-01 | hotspotfw ea94a27c | 16.6 MB | 44.5 MB | not measured | window open, filters on, a few seconds after start |
| 2026-12-01 | hotspotfw with dashboard | 16.7 MB | 44.9 MB | not measured | dashboard open, filters on |
