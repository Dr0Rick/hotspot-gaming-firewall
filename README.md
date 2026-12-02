# Hotspot Gaming Firewall

A small Windows 10/11 firewall for playing games over a phone hotspot without burning through
mobile data.

When the PC is connected to a hotspot you have registered, only the programs you allow (for
example Apex Legends and what it needs to log in) can use the connection. Windows Update, the
Store, OneDrive, browsers and background launchers are blocked. On any other network the app
does nothing and your normal Windows Firewall setup is left alone.

This is a fork of [simplewall](https://github.com/henrypp/simplewall) by Henry++. The filtering
engine, the application model and most of the code are his work. See [Credits](#credits).

## Status

Early development, but the core works: mark a Wi-Fi network as a hotspot and, in automatic
mode, filtering switches on while that network is connected and off otherwise. Data usage
figures and the installer are not there yet.

Done:

- A new main window: whether filtering is on and why, the mode, the connected Wi-Fi network with
  a hotspot switch, how much data has gone over the adapter while filtering, and the list of
  allowed apps with Add and Remove. Light, dark and high-contrast, scales with the display.
- The detailed window behind Advanced was trimmed to what this fork uses: no blocklist or rule
  tabs, a labelled toolbar, and a list that follows the window theme instead of upstream's
  colour coding.
- Three modes: Automatic, Always on, Off. Also in the tray menu.
- A list of Wi-Fi networks registered as hotspots; automatic mode follows it. Covered by
  `tests/modes.ps1`. Switching on a real Wi-Fi connect or disconnect has not been exercised yet.
- Allowed programs keep working over IPv4 and IPv6 while everything else is blocked
  (`tests/allowlist.ps1`).
- Add app offers an Apex Legends preset: it finds the game, the EA app, Steam if the game came
  from there, and Easy Anti-Cheat, shows what it found and allows those files. It says plainly
  that the launcher downloads updates over the same connection, so those downloads cannot be
  kept off the hotspot. Covered by `tests/preset.ps1`; playing a match on a hotspot has not
  been tried yet.

- Builds from this repository alone (simplewall's `routine` library is included in `routine/`).
- Filters are temporary. They live in a dynamic WFP session, so they are removed when the app
  exits, crashes or the PC restarts. Nothing is persistent and nothing is installed at boot.
  Checked by `tests/failopen.ps1`: blocked while on, nothing left after the process is killed.
- The app no longer touches other security settings: the prompt that could turn Windows
  Firewall off, the Windows Update service "fix", the extra process privileges, the ACL
  rewriting of WFP objects and the changes to system-wide WFP engine options are removed.
- One network request, and only when you ask for it: "Check for updates" asks GitHub for the
  latest release and, if you say yes, downloads it to your Downloads folder. Nothing is checked
  in the background, nothing is sent anywhere, and there is no telemetry. The download is taken
  only from this repository's release address over a verified HTTPS connection, and it is never
  started for you. Version 0.1.0 was less careful here; use 0.2.0 or later.
- Data used: while filtering is on, the dashboard shows how much the Wi-Fi adapter sent and
  received since it started, and the current speed. The figures are the adapter's own counters,
  so they cover everything the PC moved over that adapter, not only the allowed apps.
- Own name, executable and WFP provider, so it does not interfere with an installed simplewall.
- Reads the name of the connected Wi-Fi network through WLAN notifications, without polling,
  and shows it in the tray tooltip.

Planned, roughly in this order:

1. Custom profiles: more than one allowlist, assigned per network
2. Handle the case where Windows refuses to give out the Wi-Fi name (Location access off)
3. Application picker: installed apps and running processes to choose from, instead of only a
   file dialog
4. Data usage: speed, session/day/month totals, per-app usage, monthly allowance and warning
5. Settings page, own icon
6. Portable build and installer

Progress is tracked in [docs/PROGRESS.md](docs/PROGRESS.md).

## How it works

Filtering uses the Windows Filtering Platform from user mode. There is no driver, no service
and no packet inspection, so nothing sits in the path of game traffic once a connection is
allowed.

- Allowed programs get a permit rule matched on the executable path, for IPv4 and IPv6.
- Everything else hits a default block rule in the same sublayer.
- DNS, DHCP and the IPv6 neighbour discovery messages the adapter needs stay allowed.
- Rules are not tied to an adapter, so a blocked program cannot get out through Ethernet, a VPN
  or a virtual adapter either.
- A block in this app's sublayer wins over a permit elsewhere, and a program allowed here is
  still subject to your Windows Firewall rules.

One limit worth knowing: if a game and its downloader are the same executable, a firewall like
this cannot tell gameplay from a patch download. The app will say so instead of pretending to
block it.

More detail in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), the reasoning behind the main
choices in [docs/DECISIONS.md](docs/DECISIONS.md), and how to test in
[docs/TESTING.md](docs/TESTING.md).

## Building

Requirements: Visual Studio 2022 or newer (or Build Tools) with the C++ desktop workload, and a
Windows 10/11 SDK.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

The first run restores one NuGet package (C++/WinRT). Output is `bin\64\hotspotfw.exe`.
You can also open `simplewall.sln` in Visual Studio and build Release | x64.

## Using it

1. Start `hotspotfw.exe` and accept the administrator prompt. It needs those rights because
   changing WFP filters requires them.
2. Under **Allowed apps**, add the programs that should stay online. For a game that usually
   means the game itself, its launcher (to log in) and its anti-cheat.
3. Connect to your phone's hotspot and turn the **Hotspot** switch on for that network.
4. Leave the mode on **Automatic**. From now on filtering starts when you join that network and
   stops when you leave it. **Always on** filters on every network, **Off** never filters.

While filtering is on, everything except the allowed apps is blocked from the internet. A few
Windows services the connection itself depends on stay allowed (DNS lookups, DHCP, time sync,
the connectivity check), and so does traffic to devices on the local network.

Closing the window keeps the app running in the tray.

If you ever need to get rid of its filters by hand:

```
hotspotfw.exe -uninstall
```

After you confirm, that removes every filter, the sublayer and the provider. Closing the app or
restarting the PC has the same effect.

Because filters are temporary, the app fails open: if it crashes while you are on a hotspot,
nothing is blocked until it is running again.

## Differences from simplewall

- Based on simplewall commit `d6fa5dfa` (February 2025, version 3.8.5 plus fixes). Newer
  simplewall releases need a version of `routine` that has not been published, so they cannot
  be built from public sources.
- Temporary filters only; no persistent or boot-time filters.
- Removed: updater, Windows Firewall toggle, Windows Update fix, extra privileges, ACL
  lock-down of WFP objects, WFP engine option changes, the `-install` command line.
- Added: Wi-Fi network detection, modes, registered hotspots, a new main window, test scripts.
- Renamed, with its own GUIDs and settings folder.

If you want a general-purpose firewall, use simplewall itself. This fork is being narrowed to
one job.

## Credits

- **[simplewall](https://github.com/henrypp/simplewall)** by Henry++, the project this is forked
  from. Copyright (c) 2016-2025 Henry++.
- **[routine](https://github.com/henrypp/routine)** by Henry++, the support library in
  `routine/`, included at commit `ff8f811b`.

The original copyright notices are kept in every source file. Changes made in this fork are in
the git history after commit `d6fa5dfa`.

## License

GNU General Public License v3.0, the same as simplewall and routine. See [LICENSE](LICENSE).
