# Progress

Updated 2026-12-01.

## Roadmap

| # | Milestone | Status |
|---|---|---|
| 0 | Find a buildable base, build and run the original | done 2026-12-01 |
| 1 | Safety baseline: own identity and GUIDs, dynamic session, remove system-security features, recovery command | done 2026-12-01, fail-open verified |
| 2 | Network detection: SSID, interface notifications, resume | done; real connect/disconnect not exercised yet |
| 3 | Profiles: normal / gaming / custom, SSID mapping, automatic and manual switching | modes and hotspot list done and tested; custom profiles next |
| 4 | Application management: installed apps, running processes, browse, search, presets, Apex/Steam/EA/EAC detection | todo |
| 5 | Data usage: speeds, totals, per-app, blocked attempts, limits, storage | todo |
| 6 | Interface: dashboard, application list, usage, settings, dark/light | dashboard done and tested; usage and settings pages todo |
| 7 | Tray menu and background operation | todo |
| 8 | Tests: filtering over IPv4/IPv6, recovery, sleep/resume, multi-adapter; benchmarks | todo |
| 9 | Packaging: portable build, installer, uninstall cleanup, BUILD, TESTING | todo |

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

## Pending verification

1. A real Wi-Fi change: connect to and leave a registered network, sleep and resume.
2. `hotspotfw.exe -uninstall` asks, then removes the filters; exits quietly when none exist.
3. Idle CPU over 60 s, and memory when minimized to the tray.
4. Dashboard: Add app through the file dialog, keyboard-only use, moving between monitors with
   different scaling, 100 and 200 percent, high contrast.
5. Game presets on a PC that has Steam or EA App, Apex Legends and Easy Anti-Cheat installed
   (none of them is on the development machine).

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

## Measurements

| Date | Build | Private | Working set | Idle CPU | Notes |
|---|---|---|---|---|---|
| 2026-12-01 | original simplewall d6fa5dfa | 17.6 MB | 52.3 MB | not measured | window open, filters off |
| 2026-12-01 | hotspotfw ea94a27c | 16.6 MB | 44.5 MB | not measured | window open, filters on, a few seconds after start |
| 2026-12-01 | hotspotfw with dashboard | 16.7 MB | 44.9 MB | not measured | dashboard open, filters on |
