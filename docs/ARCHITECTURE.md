# Architecture

Describes the code as inherited from simplewall d6fa5dfa, then the planned changes. References
are `file: function` because line numbers move. Status of each planned item is in `PROGRESS.md`.

Already changed from the inherited description below: the WFP session is dynamic and nothing is
persistent or boot-time, the updater and the Windows Firewall / Windows Update / privilege code
are gone, `security.c` no longer rewrites ACLs on WFP objects, engine options are only read,
`-install` no longer exists, and the app has its own name and GUIDs. `netwatch.c` and
`netprofile.c` exist: a WLAN notification posts `WM_NETWORKCHANGED`, the handler in `main.c`
refreshes the name and calls `_app_netprofile_apply`, which compares the wanted state (mode and
hotspot list) with the installed one and calls `_app_changefilters`.

## Inherited structure

### Process and lifecycle

- `main.c: wWinMain` calls `_r_app_initialize (&_app_parseargs)`, then `_r_app_createwindow`
  with dialog `IDD_MAIN` and `DlgProc`, then the message loop.
- `rapp.c: _r_app_initialize` order: mitigations, common controls, COM, elevation check, profile
  directory, command-line flags, single-instance mutex (named after `APP_NAME_SHORT`).
- Elevation: `APP_NO_GUEST` (vcxproj define) makes a non-elevated start call `_r_app_runasadmin`,
  which tries the skip-UAC scheduled task (`_r_skipuac_run`) and otherwise relaunches with a UAC
  prompt. The manifest itself is `asInvoker`.
- `DlgProc` `WM_INITDIALOG`: `_app_initialize`, toolbar/tabs, `_app_profile_load`, reapply filters
  if already installed, settings pages, `_app_network_initialize`. `RM_INITIALIZE` creates the
  tray icon (`messages.c: _app_message_initialize`).
- Handled system events: `WM_POWERBROADCAST` (unsubscribe/resubscribe net events),
  `WM_DEVICECHANGE` (reapply when a volume arrives), `RM_TASKBARCREATED`, `WM_DPICHANGED`,
  `WM_THEMECHANGED`. No session-change or network-change handling exists.
- Command line: `-install` (`-temp`, `-silent`), `-uninstall`, `-clean`, `-help`, `-portable`,
  `-minimized`; app flags handled in `main.c: _app_parseargs`.

### WFP engine (`wfp.c`, `wfp.h`, `security.c`)

- `_wfp_getenginehandle`: `FwpmEngineOpen0` with a cached handle, random `sessionKey`,
  `txnWaitTimeoutInMSec = 9000`. Upstream session is **not dynamic**.
- `_wfp_initialize`: provider and sublayer (GUIDs in `wfp.h`), `PERSISTENT` unless
  `config.is_filterstemporary`; sublayer weight `0xFFFF`.
- Apply: `main.c: _app_changefilters` queues `_wfp_applythread`, which calls `_wfp_initialize`
  then `_wfp_installfilters`: delete our old filters, `_wfp_create3filters` (apps),
  `_wfp_create4filters` (rules), `_wfp_create2filters` (defaults), commit, re-secure.
- Remove: `_wfp_destroyfilters` then `_wfp_uninitialize (h, TRUE)`.
- Layers: `ALE_AUTH_CONNECT_V4/V6`, `ALE_AUTH_RECV_ACCEPT_V4/V6` for apps, rules and defaults
  (`_wfp_createrulefilter`). Stealth and boot-time groups use ICMP-error, inbound-transport
  discard and IP-forward layers.
- Weights (`wfp.h`): `0x0F` highest ... `0x0A` system rule, `0x09` app, `0x08` default block.
  Block filters and `0x0F` filters set `CLEAR_ACTION_RIGHT`.
- App identity: path apps use `FWPM_CONDITION_ALE_APP_ID` built by `_FwpmGetAppIdFromFileName1`
  (lower-cased NT path); services use `ALE_USER_ID` with the service security descriptor; UWP
  uses `ALE_PACKAGE_ID`. No interface conditions anywhere.
- `_wfp_create2filters`: default block on connect and recv-accept, plus permits at `0x0F` for
  loopback **and private/link-local ranges** (`AllowLoopbackConnections`) and ICMPv6 133-136.
- `security.c`: ACLs on engine, provider, sublayer and filters. Teardown must unprotect first;
  `_wfp_destroyfilters_array` already does.

### Apps, rules and storage (`profile.c`, `db.c`, `packages.c`)

- `ITEM_APP` and `ITEM_RULE` in `main.h`. `apps_table` (hash of path -> app, `lock_apps`),
  `rules_list`, `rules_config` in `global.h`.
- `profile.c: _app_addapplication` adds by path (type inferred: regular, service, UWP, device).
  `messages.c: _app_command_checkbox` toggles `is_enabled` and recreates only that app's filters.
- Persistence: `profile.xml` (+ `.bak`) via `_app_profile_load` / `_app_profile_save`.
- Built-in rules: `bin/profile_internal.xml`, compiled into the exe as `profile_internal.sp`.
  Enabled by default: DHCP, DNS, NCSI, NTP, Cryptographic service, mDNS, LLMNR, NetBIOS, SSDP,
  UPnP, WS-Discovery, IGMP, KMS, Security policy. Windows Update is off by default.
- Service-named rules (`Dhcp`, `Dnscache`, `NlaSvc`, `CryptSvc`) resolve only because
  `packages.c: _app_package_getserviceslist` registers services as apps. Do not drop it.

### Blocked-connection events (`log.c`)

`_wfp_logsubscribe` -> `FwpmNetEventSubscribe0..4` -> `_wfp_logcallback` -> `log_queue` ->
`_app_logthread`, which auto-adds unknown apps, writes the CSV log, fills the log tab and raises
popups (`notifications.c`). Each event has app path, addresses, ports, protocol, direction.

### UI and config

- `IDD_MAIN`: rebar (toolbar + search), tab control with eight listviews (apps, services, UWP,
  three rule lists, network connections, log), status bar, menu `IDM_MAIN`, tray menu `IDM_TRAY`.
- Theme `_r_theme_*`, DPI per-monitor v2 with `_r_dc_getwindowdpi`.
- Config: INI through `_r_config_*`. Portable when `<name>.ini` or `portable.dat` sits beside the
  exe; otherwise `%APPDATA%\<author>\<name>\`.
- Identity constants: `src/app.h`, GUIDs in `wfp.h` and `main.h`, `rconfig.h` (task name, about).

## Planned structure

```
Wi-Fi / interface events --> netwatch.c --> netprofile.c --> _app_changefilters (wfp.c)
                                                 ^                    |
                              tray / dashboard --+                    v
usage.c (adapter counters, per-app bytes, blocked count) <-- log.c net events
dashboard.c (main window) <-- netprofile, usage, apps_table
```

| Module | Responsibility |
|---|---|
| `wfp.c` (changed) | dynamic session, non-persistent filters, no boot-time group, strict local permits |
| `netwatch.c` (new) | current SSID per Wi-Fi adapter, interface change notifications, resume handling |
| `netprofile.c` (new) | profiles (normal, gaming, custom), SSID to profile map, automatic/manual mode, apply |
| `preset.c` (new) | locate Apex Legends, Steam, the EA app and Easy Anti-Cheat from the registry; add them to the allowlist |
| `usage.c` (new) | adapter counters for the filtering session: totals and live speed |
| `update.c` (new) | the manual GitHub update check and the download it offers (`DECISIONS.md` D15) |
| `dashboard.c` (new) | dashboard, application list, usage and settings pages |

`preset.c` has three entry points: `_app_preset_scanapex` returns a list of `ITEM_PRESET`
(path plus a static label) for what is installed, or `NULL`; `_app_preset_format` turns that
list into the text shown in the confirmation; `_app_preset_add` calls `_app_addapplication`
for each entry, enables it, refreshes the old listview and applies the filters once at the end.
The dashboard calls all three from `_dash_command_preset`.

Removed or disabled: updater (done), Windows Firewall toggle, Windows Update "fix", boot-time and
persistent filters, privilege and priority elevation, popups for every blocked packet, rules
editor and blocklist UI, reverse DNS lookups.
