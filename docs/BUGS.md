# Bugs and pitfalls

## Fixed

### B1. Upstream head does not compile from public sources (2026-12-01)

- Symptom: 327 errors building simplewall v.3.9.2.1; `C2197` too many arguments for
  `_r_config_*`, undefined `PCR_STRINGREF`.
- Root cause: henrypp/routine has had no public code change since 2025-01-07, while simplewall
  kept moving against an unpublished routine.
- Fix: base on the newest buildable pair (`DECISIONS.md` D1).
- Failed approach: pairing by date using routine's commit date. Its head commit is dated
  2026-11-13 but only changes documentation; compare by content, not date.

### B2. Updater runs a downloaded installer elevated without verification (2026-12-01)

- Location: `routine/src/rapp.c: _r_update_install` and the download thread.
- Fix: feature compiled out (`DECISIONS.md` D3). Verified in the binary.

### B5. Filters could be installed but not removed while running (2026-12-01)

- Symptom: switching to normal mode left filters in place; only killing the process removed
  them. App log: `FwpmFilterSetSecurityInfoByKey0` and the provider/sublayer equivalents
  returning `0x5` (access denied).
- Root cause: the upstream ACL lock-down needs take-ownership and security privileges to undo,
  and those privileges had been removed. A regression introduced by this fork.
- Fix: lock-down removed (`DECISIONS.md` D10). Verified by `tests/modes.ps1`.
- Why the first test missed it: `failopen.ps1` only removed filters by killing the process,
  which works regardless of ACLs. Every removal path needs its own test.

### B6. Wi-Fi name could be freed while the tray tooltip read it (2026-12-01)

The tooltip is refreshed from the filters thread as well as the UI thread. Fixed with a lock and
a referenced string in `netwatch.c`.

### B7. Literal unicode in a source file came out as mojibake (2026-12-01)

The Data used card showed `â€"` where an em dash belonged. The character had been typed into
`dashboard.c` instead of written as `\u2014`, and the compiler read the UTF-8 bytes as the
system code page. Source files stay ASCII; non-ASCII goes in as `\uXXXX`. Check with
`[IO.File]::ReadAllBytes(path) | Where-Object { $_ -gt 127 }` before building.

### B8. Starting with the window saved on a second screen crashed the app (2026-12-01)

Two faults in `WM_DPICHANGED` handling, both access violations reading `0x0`, and both only
visible on a PC with two screens at different scaling:

1. `_app_message_dpichanged` ended with `_r_obj_dereference (localized_string)`. Rewriting the
   toolbar labels (`DECISIONS.md` D17) removed every assignment to that variable, so it was
   still NULL. The variable and the dereference are gone.
2. The real one: `WM_INITDIALOG` calls `_r_window_restoreposition` before `_app_tabs_init`, so
   a position saved on a screen with other scaling brings `WM_DPICHANGED` while the tab control
   is still empty. `_app_listview_getcontext` returned the NULL lparam and a dozen call sites
   read `->listview_id` from it without checking. It now returns a static fallback context
   (the apps page) instead of NULL, which covers every one of those call sites.

The ini on this machine had `Position=-1699,253`, a window left on the external screen, so the
app died a second or two after every start.

How it was found, since there is no debugger on this machine: routine writes a minidump to
`Desktop\hotspotfw_crash`. Its exception record gave `0xC0000005` at module RVA `0x7B6A6`, a
build with `GenerateMapFile` named the function, and `dumpbin /disasm` showed the faulting
instruction was a read right after `_r_tab_getitemlparam`. The module checksum in the dump
tells which build each one came from, which is worth checking before blaming the wrong fix.

`tests/restore.ps1` reproduces it: it saves a position on the second screen and starts again.
`tests/advanced.ps1` moves the window between screens. Both fail without the fallback and pass
with it.

Note for every test from now on: an unhandled exception does **not** end the process. Routine
catches it, writes the dump and shows a dialog, so a check for "is it still running" passes
through a crash. `common.ps1` has `Note-NoCrash`, which compares the number of dumps before and
after; use it in any test that drives the interface.

### B9. The update check trusted whatever answered it (2026-12-02)

Found by reviewing the update feature after it shipped in 0.1.0. Three faults that chain:

1. `routine.c: _r_inet_openurl` answered a certificate failure by switching certificate checks
   off (`SECURITY_FLAG_IGNORE_UNKNOWN_CA`) and trying again. Anyone on the same network could
   pose as `api.github.com`. This app is meant for networks you do not control.
2. `dashboard.c` passed the release page address from the answer straight to `ShellExecuteW`.
   The process is elevated, so an answer naming a local program or a network share would have
   started it as administrator after one click on "Download it now?".
3. `update.c` took the file name from the end of the download address, where an escaped
   backslash becomes a real one, and wrote it under Downloads with overwrite. A name with `..\`
   reached any file the administrator can write. The address itself was not checked either.

Fixed: a certificate that does not validate is a failure; an address from the answer is used
only if it starts with this repository's GitHub address and holds nothing but plain characters;
the file name must be letters, digits, `.`, `-` and `_`; the same checks run again at the two
places that act on the address. The download also moved off the interface thread, where a
stalled connection froze the window that switches modes.

Lesson: code that reads from the network in an elevated process gets reviewed before it is
released, and "it uses HTTPS" has to be checked in the helper that makes the request.

### B10. The version comparison could not see a change in the last number (2026-12-02)

`_app_update_isnewer` re-read the remaining text after `_r_str_splitatchar` reported "no
separator", but that call has already put the whole rest in the part and emptied the
remainder, so the last number was always read as 0. 0.1.1 looked the same as 0.1.0.

Fixed by not second-guessing the split. Because 0.1.0 is published with this bug, a fixed
build has to differ from it before the last number or 0.1.0 will never offer it: the next
release is 0.2.0, not 0.1.1.

### B11. Uninstalling left an elevated task behind (2026-12-02)

The uninstaller removed the program folder only. Left on the PC: the `hotspotfwTask` scheduled
task, which starts the program with the highest privileges and no prompt and now pointed at a
path that no longer existed, the autostart value, the settings folder and the crash folder.
With an install folder that ordinary users can write to, anything put at the old path would
have been started elevated. The script now deletes all four.

## Open

### B12. A saved window position can run the scaling code before the window is built

The fix for B8 makes `_app_listview_getcontext` return a fallback instead of NULL. The cause is
earlier: `WM_INITDIALOG` restores the window position before the toolbar and tabs exist, so a
position on a screen with other scaling delivers `WM_DPICHANGED` to a half-built window. The
fallback covers the crash that was seen and `tests/restore.ps1` passes, but the same early
message still runs the toolbar and image list code with nothing created yet, and the fallback
would hide a future ordering mistake. Better: restore the position after `_app_tabs_init`, or
ignore the message until initialisation has finished.

### B3. Upstream permits all private-range traffic at top weight

`wfp.c: _wfp_create2filters` allows 10/8, 172.16/12, 192.168/16, link-local and multicast for
every application when `AllowLoopbackConnections` is on. Harmless for mobile data in most cases
but wider than the hotspot profile should be. Resolve in milestone 1.

### B4. Blocked-packet handling writes the profile at event rate

`log.c: _app_logthread` adds every unknown blocked application to `apps_table` and saves
`profile.xml` each time. Replace with an in-memory counter and batched saves (milestone 5).

## Pitfalls

- An elevated process cannot be closed, inspected or killed from a non-elevated shell. Test
  scripts must make the app exit on its own.
- `netsh wfp show state` returns nothing useful without elevation; an empty result is not
  evidence that filters are absent.
- MSBuild at the base commit uses toolset v143; forcing v145 also works and changes the size by
  about 20 KB.
- Console output on this machine is code page 932: avoid non-ASCII characters in script output.
- Do not probe connectivity with `www.microsoft.com`: it times out now and then on one address
  family with no firewall involved, which looked like an IPv6 bug for a while. Its connect-test
  host has no valid HTTPS certificate either. The tests use `www.cloudflare.com`.
- Keep source files ASCII. The compiler code page here is 932, so a raw character such as an
  ellipsis or an icon-font code point fails with C4819 and "newline in constant". Write
  `…` style escapes instead.
- The app writes its own errors to `hotspotfw_debug.log` next to the ini; the test scripts print
  it. Read it first when a filter change silently does nothing.
