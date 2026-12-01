# Progress

Updated 2026-12-01.

## Roadmap

| # | Milestone | Status |
|---|---|---|
| 0 | Find a buildable base, build and run the original | done 2026-12-01 |
| 1 | Safety baseline: own identity and GUIDs, dynamic session, remove system-security features, recovery command | code done, runtime check pending |
| 2 | Network detection: SSID, interface notifications, resume | next |
| 3 | Profiles: normal / gaming / custom, SSID mapping, automatic and manual switching | todo |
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

## Pending verification (needs an elevated run)

1. Enable filters, confirm a non-listed program cannot connect and an allowed one can, over
   IPv4 and IPv6.
2. Kill the process while filters are on; confirm connectivity returns and
   `netsh wfp show state` has no object with our provider GUID.
3. `hotspotfw.exe -uninstall` on a clean system exits without error.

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
