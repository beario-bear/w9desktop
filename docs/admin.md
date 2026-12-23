# W9 Desktop 1.1 | Administrator guide

## Scope and prerequisites

Tested native platform: HP 9000/370, Motorola 68030, HP-UX 7.0 Series 300, HP98550 colour Starbase graphics, 1280x1024 display under LEMU. Windows/9000 already installed and working (wmstart, wmready, wsh, wlist, wmove, wdisp, /dev/screen, Starbase, Font Manager). This archive does not contain proprietary HP headers/libraries. The system needs native cc, make, ar, ranlib, sh, tar and the standard system/graphics libraries. JPEG 6b sources and the target-generated Makefile/jconfig.h are included. No X11 dependency. WRP must run on another suitable computer for Web.

Local HFS must support long filenames (magic 0x095014); the short-name workaround was removed after conversion and verification of all three local volumes. Back up before convertfs; root conversion requires single-user mode and reboots the system. Consult the native manual.

## Build

Extract the tar archive into a fresh directory on a writable filesystem with adequate space. On modern Linux: tar xf w9desktop.tar (or tar xzf if compressed). On HP-UX 7, uncompress with gzip elsewhere if unavailable, then tar xf. Use a path without spaces.

    cd w9desktop
    sh build.sh > build.log 2>&1

Use an ordinary user who owns the extracted directory; the release rebuild was performed in a separate tree, not against installed files. Inspect build.log and exit status. The script compiles JPEG with make libjpeg.a, then all applications; uses HP native cc with -O -DNOPROTO and graphics/system libraries. Calendar, calculator and monitor share one binary selected by basename, so preserve the exact names or hard links. The tests run automatically: clockface, TextArea, Draw storage/EPS/geometry/zoom, Tiles engine, launcher fixed cells/hit detection, task-list parser, long-filename selector, scientific calculator, Word model/native save/RTF, Word undo/redo and Markdown, spline and raster font tests. The browser version check reports Archaic 0.14 for hpux9m68k, a historical build identifier; target actually is HP-UX 7. Do not confuse it with X11.

The build produces build/w9* and build/wmon-swap. Some legacy cc ambiguous-assignment warnings and an optimizer array-bounds warning in Archaic progress were observed; these are documented rather than suppressed. See build.log. Do not assume they constitute a security audit. Test on your target before deployment.

## Fresh installation

Review the scripts and freshly built binaries before invoking them as root. On a fresh system with no /usr/w9desktop:

    sh install.sh

This sets root:sys ownership and 755 permission on executables, creates etc/wrp.conf (644), and installs the session script and browser wrapper. The script refuses an existing installation. It does not edit accounts, reinstall HP software or automatically grant memory access.

Set up the optional account via vipw; choose an unused UID (203 was used here) and the verified users group (20 here). Example:
    
    w9user:*:203:20:W9 Desktop User:/users/w9user:/bin/sh

Check local group membership first. Then run sh user-setup.sh as root, set the password with /bin/passwd w9user, and log in at the console. Existing users can manually merge config/profile into their own profile; don't replace existing profiles blindly. The script assumes /users/w9user and group users. Remote login does not start Windows/9000.

## Upgrade and rollback

Close clients and Exit WS; verify ps -ef for remaining w9launcher/w9tasks and other W9 processes. Stop only confirmed orphan PIDs (normal TERM before stronger signals). HP-UX 7 may refuse replacement of a running executable with Text file busy, leaving an old binary installed. Back up /usr/w9desktop and the user profile before changing anything. For upgrades, build in a separate tree; copy each reviewed binary to a temporary name in /usr/w9desktop/bin, set root:sys and 755, then replace the old name only when its processes have stopped. Recreate the hard links for w9cal/w9calc from w9mon; do not replace the user's wrp.conf/profile blindly. Keep the old versions until the clean login/test succeeds. HP-UX 7 cp does not support -p; use cp and explicit permissions. Avoid GNU-only shell utilities/options.

For the accepted v1.1 Word update, the installed Word and launcher binaries can be replaced independently using staged same-directory files and rename, retaining the previous inode as rollback. A running Word document is not interrupted; close it normally before opening the new installed binary. The existing launcher will show its old title until restarted. No login-profile change or OS reboot is required.

## Configuration

- /usr/w9desktop/bin/w9session: executed by wmstart. Starts a recovery console iconified, moves it to 40,480 with icon at 40,920; detects concealed window1 (native t0 terminal only) and moves it to 40,160 with icon at 144,920. Starts W9 Tasks then execs launcher. Startup relies on native wlist, grep, wmove, wdisp. No continuous repositioning.
- Launcher client bounds 40,48 868x58; tasks 970,48 246x224 on 1280x1024. Keep margins from screen edge because decoration clipping was observed.
- config/profile checks tty=/dev/console and wmready before wmstart. If the default screen fails, check for surviving Starbase clients first. No WMSCRN or WMDRIVER overrides were required here.
- Browser: /usr/w9desktop/etc/wrp.conf contains 192.168.0.8:8088 for this site. Change to your own host:port. At each launch, explicit argument wins, then $HOME/.w9wrp, then system configuration, then legacy W9WRP. The preserved session/profile also set the old site's fallback; edit/remove those fallback values on other sites. No window system restart needed for the config file.
- /usr/bin/wmon-swap is optional. Native pstat calls provide RAM/CPU/load without privileges. Review src/desktop/swap.c and the system kernel symbols; the helper reads fixed swap tables from /dev/kmem, restricted to 7.0/9000/3*. Its output is SWAP total_KiB free_KiB; it describes allocated backing, not actual page-out traffic. To opt in on a compatible system, run sh swap-setup.sh as root; then verify /usr/bin/wmon-swap as an ordinary user. It is setgid sys mode 2555, not setuid root. Never relax /dev/kmem permissions. If this privilege is unacceptable omit helper; monitor displays unavailable. Restrict to a trusted vintage system.
- The historical top 3.2 was separately compiled without upstream changes using its HP-UX 6.5/7 backend. Not a W9 dependency and not included. Running as root works; setgid sys grants memory-device access and is not security-audited, so root-only use is preferred if concerned.

## Resource limits and diagnostics

A Starbase gopen error 2060 (semaphore call failed / ENOSPC) was observed with many windows. Filesystems had free blocks; semmnu=10 was the limiting undo pool, and maxuprc=16 also blocked process creation. The user reconfigured the kernel, rebooted and concurrent clients opened normally. Recommended values discussed were semmnu=64, maxuprc=50, semume=10, semaem=16384, nproc=128; confirm actual local configuration before changing anything. Kernel reconfiguration/reboot is an administrator task, not part of install. Do not tune graphics shared memory unless measurements justify it.

Use ps -ef, df, ipcs and the installed HP manuals to diagnose; WMDIR=/dev/screen wlist -l enumerates windows with flags and coordinates. Check WMon CPU busy, load, RAM and swap; 64 MiB RAM was available on this emulator. Polling previously caused load 3-4 at very low CPU; after descriptor-based waits, idle tests with ten apps saw 0.15-0.37. The precise emulator effect is unproven.

## Release verification

After a clean login verify both launcher/task list and iconified terminals; narrow launcher and scroll; launch each app; open/save a scratch document; drag and Undo in Paint/Draw, test FIG and EPS; configure WRP and resize browser; verify CPU/RAM/swap. Compare outputs against known files rather than risk real user data.

![Historical v1.0 startup layout](images/desktop.png)
