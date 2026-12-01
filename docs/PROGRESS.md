# Progress

Updated 2026-12-01.

## Roadmap

| # | Milestone | Status |
|---|---|---|
| 0 | Find a buildable base, build and run the original | done 2026-12-01 |
| 1 | Safety baseline: own identity and GUIDs, dynamic session, remove system-security features, recovery command | done 2026-12-01, fail-open verified |
| 2 | Network detection: SSID, interface notifications, resume | code done, runtime check pending |
| 3 | Profiles: normal / gaming / custom, SSID mapping, automatic and manual switching | next |
| 4 | Application management: installed apps, running processes, browse, search, presets, Apex/Steam/EA/EAC detection | todo |
| 5 | Data usage: speeds, totals, per-app, blocked attempts, limits, storage | todo |
| 6 | Interface: dashboard, application list, usage, settings, dark/light | todo |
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

## Verified at runtime

2026-12-01, `tests/failopen.ps1`, elevated, Windows 11 26200, network with IPv4 and IPv6:

- filters installed (338 objects under our provider)
- `curl.exe` (not on the allowlist) blocked over IPv4 and IPv6
- after `Stop-Process -Force`: no provider objects left, IPv4 reachable again

## Pending verification (needs an elevated run)

1. An allowed program can still connect while filtering is on.
2. Tray tooltip follows Wi-Fi connect and disconnect.
3. `hotspotfw.exe -uninstall` asks, then removes the filters; exits quietly when none exist.

## Left over from milestone 1

- Settings dialog still has handlers for the removed boot-time option (`IDC_INSTALLBOOTTIMEFILTERS_CHK`
  in `main.c`); they go away with the settings rewrite in milestone 6.
- Private-range permits in `_wfp_create2filters` (`BUGS.md` B3).
- About dialog text and donation links still describe upstream; reword to credit it explicitly.
- `bin/i18n` and `bin/simplewall.lng` are upstream translations and are no longer loaded.

## Measurements

| Date | Build | Private | Working set | Idle CPU | Notes |
|---|---|---|---|---|---|
| 2026-12-01 | original simplewall d6fa5dfa | 17.6 MB | 52.3 MB | not measured | window open, filters off |
| 2026-12-01 | hotspotfw ea94a27c | 16.6 MB | 44.5 MB | not measured | window open, filters on, a few seconds after start |
