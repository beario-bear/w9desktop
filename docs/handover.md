# W9 Desktop 1.1 | Development handover

## Verified baseline

21 December 2026. HP-UX 7.0 Series 300, HP9000/370 Motorola 68030 under LEMU, native Windows/9000 with HP98550 colour driver, 1280x1024. 64 MiB RAM. User considers v1.0. Original developer account chatgpt; desktop account w9user. Installed /usr/w9desktop/bin and etc/wrp.conf, optional /usr/bin/wmon-swap. Do not assume development versions are installed.

The release archive is consolidated from working versions: launcher v4, tasks v3, Draw v7, Edit/Paint selector builds, event-wait versions of Clock/Calendar/Calc/Monitor/Files/View/Tiles, Archaic framebuffer/resize fix 2, installed session layout v7 and WRP wrapper. Expanded title registration candidate binaries were NOT promoted except launcher. Actual user tested launcher scrolling, task list iconify/restore/focus and normal stacking; confirmed Archaic resize and WRP connection. Most editing tools were tested on actual display, with remaining comprehensive interactive dialog/zoom/key tests pending. The release build is a fresh native compile from copied source, with regression results in build.log; not every rebuilt executable has been launched or installed.

## Connection and safety

Use Ubuntu Terminal MCP list_sessions, read_terminal then tracked build commands and durable logs. port = Telnet HP-UX; monitor = SSH to Ubuntu emulator host emu7020; srv = Ubuntu service session. Verify current prompt/host and session availability. For root commands, user must explicitly authorize and personally enable root-port opt-in for the pane. Only privileged_port command with confirmed_root after confirmation. Never create the opt-in yourself. Ordinary build commands require confirmed non-root prompt. Shell commands run in separate sh -c; cwd and variables do not persist. Port has a 255-byte wrapped command limit (short raw lines). Put multiline scripts on /nfs/vintage-services/tests via authorized create_local_text_file, then run one short command. Never overwrite an existing script name using that tool. Poll jobs; do not overlap two in one pane. If stale logging, operator closes tmux pipe-pane and confirms idle before recover_build_job. Consult project Ubuntu-Terminal-Connector-Handover.md.

LEMU screenshot route on monitor: cd ~/arc7-test; python3 m.py with JSON actions, e.g. [["screenshot",{"vm":"HP-UX 7.0 68k HP9000/370"}]]. Writes screen.png. Existing /nfs/vintage-services/wdesktop-crop.py takes x1,y1,x2,y2 and optionally JSON actions, returns B64START...B64END. Existing arc7-ui.py supports click helpers, but coordinate drift has occurred: inspect screenshots and calibrate before interaction. Do not make destructive clicks based on guessed coords. Keep operator desktop undisturbed unless explicitly requested.

## Historical source map

Before release, working development trees were /users/chatgpt/{waclock,wdesktop,wfiles,wedit,wview,wpaint,powertiles,arc7,w9stage}. They contain previous variants, pollbak rollback directories and build objects. Preserve those unless operator approves deletion. /nfs/vintage-services/tests contains numbered scripts and source snapshots (w9suite-build-selector-v4, w9launcher-build-v4, w9tasks-build-v3, wr-build-v2, w9session-layout-v7). The new release source tree is authoritative for future work, not those experiments. src/web includes original Archaic modules + windows9000.c (wrfix2.c) + w9fb.[ch]. JPEG 6b is bundled from the installed working library source. Published source not dependent on /users/chatgpt or NFS build paths.

## Major lessons

- Starbase gopen semaphore ENOSPC: not disk exhaustion. semmnu=10 and maxuprc=16 were observed prior to tuning; user updated kernel and rebooted. See admin guide. Don't modify kernel automatically.
- Event polling raised load to 3-4 despite low CPU. w9wait select readiness works with native input descriptors; retain timeouts only as watchdog or legitimate timers.
- Large Archaic resizes failed because framebuffer memory allocation failed. RGB565 + capacity reuse + band conversion fixed specific 480x360 -> 1000x680 -> 620x440 -> 1100x800 sequence, and 1210x900 with actual WRP page; don't revert to 32-bit buffers.
- Windows/9000 Exit WS may leave GUI processes alive; screen opens can fail until surviving clients exit. Do not overwrite running binaries: HP-UX Text file busy. Earlier launcher installation left .new due to this. Check actual binary and ps before declaring installed.
- HP-UX 7 cp lacks -p; native awk rejected certain modern expressions; use simple Bourne syntax and tested grep. Filenames historically 14-character risks; keep paths portable.
- Window list wlist -l returns native window names/state/geometry, not titles. wiconic, wtop, wselect work. Don't periodically raise Tasks; one initial wtop is necessary. Native decoration clipping near screen edges; use margins. Title wrapper is opt-in.

## Next tasks

1. Confirm the second terminal auto-iconifies at next clean login (startup script was corrected after prior login, both terminals visually positioned live).
2. Systematically test Draw/Edit/Paint file selection dialogs, physical Enter, zoom/resize and rubber-band on live UI; test actual exports, overwrite/cancel and large directories in scratch. Verify WFiles launch associations and dialogs.
3. Verify title-reporting across current W9 apps independently before enabling full suite; unmodified apps show window IDs. Evaluate stale registry cleanup and manager shutdown handling.
4. Consider richer vector editing (splines, group, zoom extensions, FIG compatibility); current FIG paths approximate splines and 512-object limit. Review warning in Archaic progress, input validation, memory caps and network error handling. Regression tests are not a security audit.
5. If desired research original SunView Fig and Gremlin source separately. Do not reinvent native APIs without checking installed docs. Keep third-party attribution/license provenance.
6. Ship only tested releases. Use versioned release archives, preserve preceding installed binaries, do not set privileges except reviewed optional helper. Keep WRP site endpoint configurable.

Original top 3.2 is at /users/chatgpt/top32; known working HP-UX 7 backend with no patches. Not included in W9 Desktop as separate OS utility. The W9 desktop's existing installation was not replaced during packaging.

![Current desktop release baseline](images/desktop.png)

## Release build comparison

The native fresh-build executables w9clock, w9mon/w9cal/w9calc, w9files, w9edit, w9view, w9paint, w9draw, w9tiles, w9launcher and w9tasks matched the corresponding installed files byte-for-byte using cmp. w9web and w9session scripts matched too. Archaic w9web.bin had the same size and version but differed in bytes (one core object, update.o, also differs in size when rebuilt); the rebuilt browser was started as w9user, connected to the configured WRP and showed its initial page. The test process was terminated afterwards. Full browsing and resize regression of the rebuilt binary remain to be performed. Original live system binaries not replaced.

![Rebuilt browser, connected to WRP](images/web.png)

## Current release state (22 December 2026)

The preceding v1.0 notes are historical where superseded. Authoritative
source: /nfs/w9desktop-v1.1-release; native tree /disk4/w9desktop-v1.1-release.
Installed /usr/w9desktop, v1.0 rollback /usr/w9desktop-v1.0. All local HFS
volumes converted to long names and verified after reboot. Word's revised
menu/selection/history/Markdown candidate was accepted by the user;
launcher title includes v1.1. Source package /nfs/w9desktop-v1.1-source.tar.gz.
See user.md, admin.md, program.md for current usage and known limitations.
