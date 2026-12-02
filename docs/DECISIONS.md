# Decisions

Newest last. Each entry: decision, reason, rejected alternatives.

## D1. Base on simplewall d6fa5dfa with routine ff8f811b (2026-12-01)

simplewall needs the routine library, whose public repository stopped receiving code on
2025-01-07. Every simplewall release after that (3.8.6 to 3.9.2.1) fails to compile against it
(224 to 327 errors: changed `_r_config_*` signatures, missing `PCR_STRINGREF`). d6fa5dfa
(2025-02-08, version 3.8.5 plus crash and index fixes) is the newest commit that builds: 0 errors,
0 warnings. The next commit, 9641e5b4, already fails.

Rejected: v.3.9.2.1 (cannot be built from public sources); patching routine forward (two years of
unknown semantic changes); v.3.8.5 tag (older, misses fixes).

## D2. Vendor routine in `routine/` (2026-12-01)

Upstream expects routine as a sibling directory `../routine`, outside the repository. Copying
`src/` and `LICENSE` at the pinned commit makes the tree self-contained and lets us patch it.

Rejected: git submodule (needs network to build, and pulls unrelated upstream files).

## D3. Remove the updater instead of hardening it (2026-12-01)

The routine updater downloads an installer and runs it elevated without a signature check. The
product must make no network requests, so the code is compiled out (`APP_HAVE_UPDATES` removed).
Verified: no `WINHTTP.dll` import, no update URL in the binary.

## D4. Fail open: dynamic WFP session, no persistent or boot-time filters (2026-12-01)

Requirement: never lock the user out; survive crashes, sleep and restarts safely. Filters created
in a session opened with `FWPM_SESSION_FLAG_DYNAMIC` are deleted by the Base Filtering Engine
when the process ends for any reason. Cost: if the app crashes on a hotspot, data is unprotected
until it restarts (autostart plus restart registration reduce the window).

Rejected: upstream default of persistent and boot-time filters (a crash or broken config leaves
the machine offline until manual cleanup).

## D5. A registered hotspot on any adapter selects its profile machine-wide (2026-12-01)

Filters carry no interface condition, so Ethernet, VPN and virtual adapters cannot be used to
bypass a block. When a hotspot and another network are connected together, restriction wins,
because unintended mobile data use is the failure this product exists to prevent.

## D6. Separate identity from simplewall (2026-12-01)

New application name, provider, sublayer and tray GUIDs, mutex, config directory and scheduled
task name, so this app never touches the filters or settings of an installed simplewall.

## D7. Remove upstream features that change system security (2026-12-01)

The install prompt that can disable Windows Firewall (`INetFwPolicy2`), the Windows Update "fix"
that rewrites service image paths and copies `svchost.exe`, and the enabling of debug/backup/
take-ownership privileges with high process priority are removed. None is needed for
allowlist filtering, and the specification forbids touching unrelated security settings.

## D8. `-uninstall` is the recovery command (2026-12-01)

With a dynamic session there is nothing to install ahead of time, so `-install` and its options
are gone. `hotspotfw.exe -uninstall` deletes every filter, the sublayer and the provider. It does
not read the profile, so it works even when the configuration is broken.

It always asks for confirmation and has no silent switch. With the skip-UAC autostart task
enabled the app can be started elevated without a prompt, so a silent `-uninstall` would let any
unprivileged program switch the restrictions off. The question is shown by the elevated process,
which lower-privilege programs cannot click.

## D9. Wi-Fi name comes from the WLAN API, event-driven (2026-12-01)

`netwatch.c` registers `WlanRegisterNotification` and posts `WM_NETWORKCHANGED` to the main
window on connect, disconnect and adapter removal; the name is read with
`WlanQueryInterface (wlan_intf_opcode_current_connection)`. No polling. Resume from sleep
triggers the same message.

routine defined `__WINDOT11_H__` to keep `windot11.h` out of the build ("fix windot11.h
errors"), which also hid the types `wlanapi.h` needs. With SDK 10.0.26100 the header compiles
cleanly, so that workaround was removed from `routine/src/routine.h`. An older SDK may need it
back.

On Windows 11 24H2 and later the query returns `ERROR_ACCESS_DENIED` when Location access is
off. That is logged and the network is treated as unknown; a fallback is still to be written.

## D10. No ACL lock-down on our WFP objects (2026-12-01)

Upstream rewrites the security descriptors of its provider, sublayer and filters so that other
programs cannot delete them, and undoes that before every change. Undoing it needs the
take-ownership and security privileges. Those were removed under D7, after which filters could
be installed but never removed while the app was running (`BUGS.md` B5). Instead of taking the
privileges back, the lock-down is gone: it does not stop any other elevated program, and it was
the only way to end up with filters that cannot be deleted.

## D11. WFP engine options are read, never written (2026-12-01)

Packet queuing, net-event keywords, IPsec monitoring and net-event collection are system-wide
engine options. Changing them is outside what this app should touch, and `FwpmEngineSetOption0`
fails with `FWP_E_DYNAMIC_SESSION_IN_PROGRESS` in a dynamic session anyway. The app checks
whether net events are being collected (the default on current Windows) and subscribes if so.

## D12. Modes and hotspots (2026-12-01)

Three modes stored as `Mode`: 0 automatic, 1 gaming, 2 normal. Automatic turns filtering on when
a connected Wi-Fi network is in the hotspot list. The list is `HotspotCount` plus `Hotspot<n>`
keys holding the name hex-encoded: a network name is chosen by whoever runs the access point, so
writing it as text would let a name with line breaks add settings to the ini.

Requests that arrive while filters are being applied are not dropped: `netprofile.c` marks them
pending and the filters thread posts a re-evaluation when it finishes.

## D13. New dashboard beside the old window, not instead of it (2026-12-01)

The dashboard (`dashboard.c`, drawing helpers in `ui.c`) is a second top-level dialog and the
only window users normally see. simplewall's window stays as the hidden main window: it owns the
tray icon, the message handlers and the application list code, and opens only through
"Advanced". Decided with the owner; replacing it outright would mean rewriting `main.c`,
`messages.c` and `controls.c` at once.

- The main window refuses to be shown unless Advanced asked for it: `WM_WINDOWPOSCHANGING`
  clears `SWP_SHOWWINDOW` and opens the dashboard instead. That covers start-up, the tray icon
  and a second instance without touching each caller.
- The dashboard's mode buttons and hotspot switch reuse the tray command ids and forward them
  to the main window, so there is one implementation of each action.
- routine's message loop only called `IsDialogMessage` for the main window; it now tries the
  active dialog first so Tab, Enter and Esc work in the dashboard.
- Drawn with GDI. Small shapes are rendered four times larger and scaled down for smooth
  edges; no GDI+ or Direct2D, to keep the footprint (16.7 MB private with the window open).
- Colours are a fixed light and dark set with a fixed accent pair so contrast is known; high
  contrast mode uses system colours.

## D14. The Apex preset reads the registry and trusts only the disk (2026-12-01)

`preset.c` resolves install locations from the values the installers actually write, then keeps
only the paths that exist as files right now. Nothing is hardcoded to `C:\Program Files` and
nothing is added that is not on disk, so a wrong guess shows up as a missing entry instead of a
filter for a file that was never there.

- Apex: `HKLM\SOFTWARE\Respawn\Apex` value `Install Dir`.
- Steam: `HKLM\SOFTWARE\WOW6432Node\Valve\Steam` value `InstallPath`, else
  `HKCU\Software\Valve\Steam` value `SteamPath`; other libraries from the `"path"` values of
  `steamapps\libraryfolders.vdf`, which escapes its backslashes.
- EA app: `HKLM\SOFTWARE\Electronic Arts\EA Desktop` values `DesktopAppPath`,
  `LauncherAppPath`, `ClientPath` and `InstallLocation`.
- Easy Anti-Cheat: the `ImagePath` of the `EasyAntiCheat_EOS` service, and of the older
  `EasyAntiCheat` service; the value is quoted and may start with `\??\`.

What was found on the first PC that has the game (2026-12-01): the EA install ships only
`r5apex_dx12.exe`, not the `r5apex.exe` of older builds, and the anti-cheat is the EOS one,
`EasyAntiCheat_EOS`, plus `EAAntiCheat.GameServiceLauncher.exe` inside the game folder. Both
old names are still looked for, since an older install or another PC may have them.

Steam itself is only allowed when a Steam copy of the game was found. The EA app is allowed
whenever it is installed, because both copies of Apex sign in through it.

The preset cannot promise that updates stay off the hotspot: the launcher signs in and
downloads over the same connection, and telling them apart would need packet inspection, which
this app does not do. The confirmation says so in plain words instead.

## D15. A manual update check, against the earlier no-network rule (2026-12-01)

The project started with "the app makes no network requests of its own", and the inherited
updater was removed and verified gone. The owner asked for an in-app update feature through
GitHub and, when told it reverses that rule and puts network code back in the binary, chose it
anyway. So:

- `update.c` asks `api.github.com` for the latest release of this repository, compares the tag
  with the built version and, if the user agrees, downloads the release file into the Downloads
  folder and shows it in Explorer. A release without a file opens its page in the browser.
- Only on the "Check for updates" button. No check at start-up, no timer, nothing in the
  background, nothing sent about the machine beyond what an HTTPS request carries.
- It does not replace the running program: a firewall that overwrites its own executable while
  filters are up is a worse idea than copying a file by hand.
- `WINHTTP.dll` is in the import table again (`dumpbin /imports`). The README says so.
- The donation links that came with the upstream About dialog are gone (`APP_ABOUT_DONATE` in
  `routine/src/rconfig.h` is empty, the expanded section in `_r_show_aboutmessage` is removed,
  and the PayPal toolbar button and image are deleted). This fork asks for no money.

Tightened on 2026-12-02 after a review (`BUGS.md` B9). The feature stays, under these rules:

- The request helper never retries with certificate checks relaxed.
- An address taken from the answer is used only when it starts with
  `https://github.com/Dr0Rick/hotspot-gaming-firewall/` (the release page) or with that plus
  `releases/download/` (the file), and contains only plain printable characters with no `..`,
  `%`, `?`, `#`, backslash or quote. Anything else is dropped as if the release had none.
- The saved file's name is the last part of that address and must consist of letters, digits,
  `.`, `-` and `_`, not starting with a dot.
- Both checks run where the answer is parsed and again where the address is acted on.
- The download runs on a worker thread and reports back with `WM_UPDATE_DOWNLOADED`.
- The file is still only shown in Explorer. It is not verified beyond the HTTPS connection to
  GitHub; signing the release, or publishing its hash, would be the next step.

## D16. Data used comes from the adapter counters (2026-12-01)

`usage.c` reads `GetIfEntry2` for the connected Wi-Fi interface and keeps the difference since
filtering started. The dashboard shows it as "Data used since filtering started".

- The totals need no polling: the counters are absolute, so one reading at the end would do.
  The one-second timer in the dashboard exists only for the live speed and stops with the
  window hidden or minimized.
- A session is one stretch of filtering. Reapplying the filters, which happens whenever the
  allowlist changes, continues the same session; the numbers stay on screen after filtering
  stops so they can be read.
- Changing network mid-session rebases the counters and keeps the running total.
- These are adapter figures, not per-app ones: they include everything the PC moved over that
  adapter. Per-app figures need the ETW kernel network provider, whose cost is still unmeasured
  (see "Open questions").

## D17. The Advanced window keeps simplewall's machinery but not its face (2026-12-01)

The owner asked for the second window to look like part of this program rather than like the
project it came from. Rewriting it would mean `main.c`, `messages.c`, `controls.c` and
`listview.c` at once (D13), so instead the parts that carry upstream's identity were changed
and the code underneath was left alone:

- Tabs: the blocklist, system rules and user rules tabs are not created. This fork's policy is
  the allowlist, and those three belong to upstream's rule model. Apps, Services, UWP apps,
  Connections and Packets log remain.
- Menus: the Blocklist menu and everything under it are gone from the resource and from the
  localization pass.
- Toolbar: labels on every button, the important ones first (Enable filters, Allow app,
  Refresh, Settings), the rest after a separator so a narrow window pushes them into the
  overflow menu instead of the useful ones. The rules-editor and session-log buttons are gone.
- Rows: upstream paints signed, system, special, pico, undeletable and connected rows in bright
  colours. Only "the file is missing" stays on by default, so the list follows the window theme
  like the dashboard does. The settings still expose every colour for anyone who wants them.
- Wording: the status bar says "Filtering is on" and "Filtering is off", matching the
  dashboard, instead of "Filters are enabled." and "Filters are disabled!".
- The default window is 440x240 dialog units instead of 348x196, which is what the labelled
  toolbar needs.

## Open questions

- Private-range permits: upstream allows all traffic to RFC 1918, link-local and multicast ranges
  at top weight. Decide which of these the hotspot profile keeps (loopback and what DHCP/ND need)
  after reading `_wfp_create2filters`.
- Per-app byte counting: ETW `Microsoft-Windows-Kernel-Network` versus TCP EStats. Needs a
  measured CPU cost before choosing.
- Bandwidth limit for launchers whose downloads cannot be told apart from gameplay: policy-based
  QoS throttle is the only driver-free option; unverified on Windows 11 Home.
- SSID access: readable on the development machine (Location access on). Fallback when it is
  denied: Network List Manager profile name, or ask the user to enable Location access.
