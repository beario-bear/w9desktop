# W9 Desktop 1.1 | Programmer guide

## Platform and architecture

Windows/9000 is HP's proprietary device-file window system, not X11. Native graphics use Starbase and Font Manager. Each client owns an application model, native graphics descriptor, input descriptor and event loop. There is no toolkit dependency beyond the HP libraries. Follow src/launcher/main.c for the smallest complete window/UI pattern and src/draw/main.c for complex editable, resizable UI. Use K&R-compatible C, limit long paths and allocations, build with native cc.

## Opening a native window

Read the actual code in launcher/main.c alongside system headers <window.h> and <starbase.c.h>. The following is the lifecycle, not a standalone substitute for checking return values:

1. Use WMDIR (normally /dev/screen); wmpathmake("WMDIR","wm",wmname); open manager device O_RDWR; winit(wmfd).
2. wgetscreen obtains screen geometry, colour depth, palette size; wdfltpos allocates a default window name and positions. Form window path via wmpathmake. wcreate_graphics creates the native window at requested x/y, visible width/height, and raster width/height (maximum resize capacity). Reserve space for frame borders; do not use the exact screen edge.
3. wminquire(wmfd,"WMDRIVER",driver); gopen(path,OUTDEV,driver,0); winit(gd). Set wautodestroy(gd,1), wrecover(gd,1), mapping_mode(gd,TRUE), clip_indicator(gd,CLIP_TO_RECT). Load a font using fm_load(gd,"/usr/lib/raster/8x16/lp.8U",&font). Check failure and clean up.
4. Open same window device separately O_RDWR|O_NDELAY, winit(input), wgskbd(input,2), verify nonblocking fcntl flags. Disable unwanted echo with wsetecho as appropriate. Set label using wsetlabel; wtop(gd,TRUE) once at launch and wselect(gd,TRUE) for initial focus. Do not periodically raise a window.
5. On exit close input, fm_remove, wterminate, gclose, close manager. Handle TERM/INT/HUP by setting a flag, not rendering inside a signal handler. Use native destroy events and consider window manager shutdown: stale clients may survive Exit WS.

## Drawing and colours

Starbase device coordinates are top-left pixel-oriented in these applications. For a solid rectangle, set fill_color_index(gd,col), interior_style(gd,INT_SOLID,FALSE), dcrectangle(gd,x,y,x+w-1,y+h-1); clip explicitly to the client area. fm_colors then fm_write renders text; 8x16 font metrics are used for compact labels. make_picture_current flushes the rendered frame. Query inquire_color_table; map RGB to nearest palette index, do not reprogram the shared desktop colour table. Native palette is 256 colours on this display. Use bitmap band conversion for larger images. Browser w9fb.c stores 16-bit RGB565 internally and converts in bands. When resizing, re-read geometry via wgetcoords, update clipping and scrollbars; do not silently leave old contents in a larger frame on allocation failure.

For rubber-band feedback, draw a reversible outline (see Draw implementation) or restore and redraw only affected raster region (Paint). Do not clear the whole window on mouse motion. Starbase double buffering can split available bitplanes between buffers, reducing colours; avoid blindly enabling it. Ellipse filling uses scanlines. Paint snapshots the original RGB pixels for undo, costing 3 bytes per source pixel. Draw retains object-model geometry and only transforms display coordinates, including inverse pointer mapping for zoomed editing.

## Event handling

Use struct event_code from window.h, winput_read(input, packets, count) on the nonblocking input descriptor. Distinguish control_byte K_EVENT and data_byte; process K_DESTROY, K_REPAINT, K_ICON_EXP, K_SIZE_LR_CT, button presses/releases and keyboard control/special bits. The native Enter key is not always delivered as ASCII CR; see Draw's key handler. On resize read actual window coords, clamp dimensions and invalidate. Repaint draws model state, not cached transient contents. Handle mouse drag press/move/release and ignore out-of-bounds input. See actual event switches in Draw, Paint and Launcher for details of the driver.

Instead of short polling, use w9wait.h:

    while (alive) {
        n = winput_read(wd, ev, 25);
        /* handle packets, update timers, draw when dirty */
        if (alive) w9wait(wd, W9_IDLE, n);
    }

W9_IDLE is 5000 ms; w9wait uses select on fd_set with a long watchdog, returns immediately if packets already drained, throttles spurious readiness by up to 20ms, and handles invalid descriptors/errors. w9until(deadline) computes ms until a time_t deadline, clamped to the watchdog. Clock uses one-second deadlines, Monitor 5s, Calendar 60s; Archaic retains short timing only when browser logic requests it. This reduced load materially; do not reintroduce needless wakeups.

## Reusable components

| Source | Usage |
|---|---|
| common/w9wait.h | event-driven select wait, w9until and watchdog |
| common/w9files.h | W9Files state, directory scans, wildcards, native file chooser |
| common/w9reg.h | optional title registration wrapper |
| edit/textarea.[ch] | editable text model |
| edit/wtextarea.[ch] | native text area widget, coordinates, input and repaint |
| edit/docfile.[ch] | document I/O |
| view/image.[ch], gifread.c, jpegread.c | bitmap loading, palette conversion helpers |
| paint/paintops.[ch], export.c | bitmap operations and file encoders |
| draw/glyphs.h | compact text glyphs |
| web/w9fb.[ch] | RGB565 rendering backend for Archaic |
| clock/clockface.[ch] | clock hand geometry |

File chooser: include after window.h. Declare static W9Files (large two-list state, avoid stack); call wf_start(&state, saveFlag, initialPath, wildcard, pathLimit). Render via the chooser drawing routine in the header, delegate click/key events using the application integration pattern in Draw/Edit/Paint. Return conventions: 0 continue, 1 accept, -1 cancel. On accept copy the path out; application owns dirty/overwrite checks, export format and error reporting. It does not change cwd. The Paint-specific choice field selects format. Tests in common/wf_test.c exercise scan/join/wildcard/validation.

Title registration: include w9reg.h after window.h and all usual headers. It wraps subsequent wsetlabel calls, preserving normal native title. It writes a 0600 record in $HOME/.w9tasks (0700, verified owner), recording PID and window inode/rdev plus sanitized label; task list validates records before using them. Native device inventory remains authoritative, not the title files. Only launcher opts in in this release; wider title-reporting builds remain unverified. Do not assume arbitrary native window labels are retrievable.

## Add an application

Create src/myapp/main.c, reuse wait and a minimal native window model; use existing drawing, palette, font, resize and close logic. Add a CLI -test switch for model tests before creating a window, then a dedicated native build line in build.sh:
    
    cc -O -DNOPROTO -I../common -o ../../build/w9myapp main.c \
      -ldd98550 -ldd98556 -ldd98700 -ldd98720w -ldd98730 \
      -ldd300h -ldd300l -lddbyte -lfontm -lwindow -lsb1 -lsb2 -lBSD -lm

Paths assume cwd src/myapp. Test launch under ordinary user and WMDIR=/dev/screen. Add synchronized entries to launcher names[] and apps[] and an original icon drawing branch; N derives from array size. Keep icon cell 72 px; CONTENT and scrolling adapt. Add command to install.sh list. Add file associations to files/main.c if useful (direct execv, do not interpolate filenames into shell commands). Add documentation, test on actual display, check that idle load remains low, verify native close and resize. Keep development builds separate from /usr/w9desktop.

## Native API sources

Installed HP headers and man pages are primary references; use grep and man on target. Relevant HP documentation: Windows/9000 User's Manual 97069-90000 (Dec 1985), HP-UX 7.0 Reference Vol 2 Sections 2 and 3 (Sep 1989), Starbase graphics manual pages and installed samples. Historical copies: https://bitsavers.org/pdf/hp/9000_hpux/ ; https://mail.typewritten.org/Manual/HP/HP-UX/6.20/man3w/ . Recheck against the HP-UX 7 headers when porting, as release signatures can differ.

![Native startup layout; launcher and task list are independent native windows](images/desktop.png)

## Word and desktop version

Word's Char records store ASCII byte, raster size index and style bits.
The native format remains W9WORD 1 (count and triples). The eight-entry
undo and redo stacks allocate only the current document snapshot size
(approximately 384 KiB maximum across eight full snapshots, plus transient
allocation). New edits clear redo; allocation failure rejects the edit.
The saved/modified flag is conservative after history restoration.
Mouse selection follows Edit's native K_TRACK press/move/release pattern;
clear tracking on unselect/overflow. Menu overlays invalidate the cached
scanline canvas on dismissal. Markdown is a deliberately limited ASCII
import/export subset, not a general parser. See user.md for format limits.
Run w9word -test and -test-extra; both are part of build.sh. The launcher
uses common/w9version.h for the versioned title including launch status.
