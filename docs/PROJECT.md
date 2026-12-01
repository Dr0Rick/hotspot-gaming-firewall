# Project

## Objective

A free, lightweight Windows 10/11 application that prevents unnecessary mobile data use: when the
PC joins a registered mobile hotspot, only explicitly allowed applications (for example Apex
Legends and what it needs) can reach the internet. On any other network it does nothing.

## Scope

1. **Network profiles.** Detect the connected Wi-Fi network and apply its profile automatically.
   - Normal: no filtering, Windows Firewall untouched.
   - Hotspot gaming: block everything by default; allow whitelisted apps and essential services
     (DNS, DHCP); IPv4 and IPv6; blocks Windows Update, Store, OneDrive, browsers, telemetry.
   - Custom: user-defined allowlists, assignable per Wi-Fi network.
2. **Application management.** Installed apps, running processes, browse for an exe, per-app
   Allow/Block, search, game presets, detection of Steam, EA App, Apex Legends and anti-cheat,
   tolerance of path changes after updates.
3. **Apex Legends preset.** `r5apex.exe` / `r5apex_dx12.exe`, Steam or EA authentication,
   Easy Anti-Cheat, DNS and DHCP. Downloads and updates are blocked only where they can be told
   apart from gameplay; otherwise the UI warns instead of claiming a block.
4. **Data usage.** Download/upload speed; session, daily and monthly totals; per-app usage;
   blocked connection attempts; monthly allowance, warning threshold, optional restriction at the
   limit, reset day. Stored locally.
5. **Interface.** Native Win32 dashboard with dark and light themes; tray icon with mode
   switching (gaming, normal, automatic), usage view, dashboard, exit.
6. **Settings.** Start with Windows, start minimized, automatic switching, registered hotspots,
   default profile, data limit, theme, import/export, reset rules, emergency recovery.
7. **Distribution.** Source, portable executable, installer, build script, README, BUILD,
   ARCHITECTURE, TESTING, license and attribution files.

## Targets (must be measured, not assumed)

Idle private memory under 20 MB, idle CPU under 0.5%, small install size, no extra background
processes, no added gaming latency beyond per-connection filter classification.

## Non-goals

- No kernel driver, callout driver, service, proxy or packet inspection.
- No Electron, WebView or other embedded browser.
- No updater, telemetry, accounts, cloud, ads or subscription.
- No disabling or reconfiguring of Windows Defender Firewall.
- No code injection into games and no interaction with anti-cheat beyond allowing its traffic.
- Windows 7/8 support is not a goal.

## Constraints

- Derived from simplewall and routine, both GPLv3: this project is GPLv3 and keeps their notices.
- The newest simplewall that builds from public sources is commit d6fa5dfa (version 3.8.5 plus
  fixes); see `DECISIONS.md` D1.
- WFP management needs administrator rights.
