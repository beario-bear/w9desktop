# W9 Desktop 1.1 | User guide

Native graphical desktop applications for HP Windows/9000, HP-UX 7.0.

## First login

Log in on the physical console as w9user. Windows/9000 starts using the native wmstart command from the login profile. Remote logins retain a normal shell. No X server is required.

![W9 Desktop at startup, v1.0 reference layout, 1280x1024 display](images/desktop.png)

The W9 Desktop launcher is at upper left; W9 Tasks is at upper right. The console and default terminal are initially iconified at bottom left. Click a desktop icon or task entry to recover a terminal. Native window borders provide moving, sizing and iconification. Exit WS is the window system's exit menu; save files and close applications before exiting. On return to a console shell, use exit to log out. An administrator may have to clean up surviving graphical processes if the desktop was shut down while clients were open.

## Launching and switching applications

The launcher has thirteen fixed-size icons. Click an icon once to start its program. The launcher can be narrowed without shrinking the graphics: use the horizontal scrollbar or left/right arrows to scroll the row. A new terminal opens using Windows/9000's native wsh; it is not a W9 terminal emulator.

W9 Tasks lists actual windows, refreshed approximately every two seconds. Click to iconify or restore the indicated window; Shift-click restores and raises/selects it. The list follows normal window stacking, not always-on-top. W9 applications register friendly titles; third-party clients without registration may appear by native ID. The launcher publishes W9 Desktop v1.1 (with application status appended when launching). Tasks uses a native vertical scrollbar. Third-party windows and terminals remain accessible.

## Applications

| Icon | Command | Use |
|---|---|---|
| Files | w9files | Browse directories and manage files |
| Edit | w9edit [file] | Plain text editor |
| Word | w9word [file] | Fixed-cell rich text editor, native documents and Markdown |
| View | w9view [image] | Read-only image viewer |
| Paint | w9paint [image] | Bitmap editor |
| Draw | w9draw [drawing] | Vector editor |
| Clock | w9clock | Analogue time display |
| Calendar | w9cal | Desktop calendar |
| Calc | w9calc | Calculator |
| Monitor | w9mon | Load, RAM, CPU, swap and filesystem usage |
| Web | w9web [host:port] | Archaic browser via WRP |
| Tiles | w9tiles | Power Tiles puzzle |
| Terminal | wsh | Native HP terminal |

These commands are in /usr/w9desktop/bin and are added to PATH by the profile. If using a shell not created by Windows/9000, set WMDIR=/dev/screen before launching a graphical app. They run as the normal user.

### Files

The list sorts directories first, followed by files. Select a row; double-click a folder to enter it. Up, Home, Reload and Hidden control navigation. Path accepts an absolute directory. Open selects an associated application for recognised text, pictures and W9 drawings; Edit and View explicitly select a tool. Copy creates a regular-file copy within the same directory; Rename changes the basename; New folder creates a directory. Delete requires typing YES and only removes an empty directory or selected file, not an entire tree. Existing destinations are not intentionally overwritten. The list has a 320-entry cap and is not a bulk/multi-selection file manager.

### Edit and shared file selector

W9 Edit provides a native plain-text editor with a reusable text-area component. Use Open to select a file and Save/Save As to write your work. Save often and heed unsaved-change confirmations. This is not a word processor; text files are not rich documents.

![Earlier native text-editor development screenshot; current branding and selector differ](images/edit.png)

In Edit, Word, Paint and Draw the shared Open/Save dialog shows separate directory and file lists, a filter (e.g. *.txt or *.fig), filename entry and action buttons. Select a directory to navigate; use .. for parent; type a name or select a file. A fully qualified path is accepted. Open/Save confirms, Cancel returns to your document. The selector limits names/paths to less than 256 bytes and lists to 512 entries each. The application handles file-specific validation and overwrite prompts.

### Word

W9 Word is a compact rich-text editor for up to 16,384 ASCII characters.
Use the File, Edit and Format menus, matching the W9 Edit interface.
Drag the mouse over text to select it, or use Shift+arrows or Ctrl+A.
Cut (Ctrl+X), Copy (Ctrl+C) and Paste (Ctrl+V) retain character formatting
within Word's private clipboard. Ctrl+Z undoes and Ctrl+Y redoes; the
Edit menu contains both commands. History is bounded to eight snapshots
in each direction. Consecutive typing at the same caret position within
two seconds is grouped; moving the caret or making a distinct edit ends
the group. Undo/Redo restore content, selection, caret and formatting.
A new document or successful Open clears history. Undo/Redo may mark
a document modified even if it matches the last save.

Format offers Bold, Italic, Underline, Smaller font and Larger font.
The six installed raster sizes are 6x8, 7x10, 8x16, 10x20, 12x20 and 18x30.
Select text before applying formatting; otherwise it applies to future typing.
Current size/style is shown below the menus. Ctrl+B toggles bold.
File offers New, Open, Save As, Export RTF, Export Markdown and Quit.
Ctrl+O opens; Ctrl+S invokes the native save selector; Ctrl+Q requests Quit.
Save before quitting. Unsaved New/Open/Quit requests prompt for discard
(Enter) or cancellation (Esc). Save As writes the native format; use .w9w.
It does not infer output format from a typed extension.

Open accepts native .w9w, ASCII plain text and Markdown (.md or .markdown).
Export Markdown writes a subset with paragraphs/newlines, simple paired
asterisk/underscore emphasis, ATX headings (# to ######), and textual
list markers. Heading levels map to three larger raster sizes. Uniform
larger lines may export as headings. Underline, mixed/arbitrary font sizes,
complex nested emphasis, links, code blocks, tables and images are not
faithfully round-tripped; this is not a full CommonMark parser. RTF export
uses Courier and preserves basic style/size; RTF import is not implemented.
Keep a native .w9w master for lossless formatting; exports are interchange
copies and do not replace the native document save.

### View and Paint

View displays GIF, JPEG and XBM images without modification. It supports fitting an image to the viewport and viewing actual size with scrolling.

![Earlier native image viewer with palette conversion](images/view.png)

Paint has a graphical tool palette: select freehand, line, outlined or filled rectangle, ellipse or circle, or text; choose a colour and draw with the mouse. Hold the button while moving, release to commit. The rubber-band preview preserves existing pixels. Undo restores one preceding operation; Ctrl-Z is the shortcut. Save As exports GIF, JPEG, PPM or XBM. Export creates a raster image; selecting JPEG may introduce compression loss. Large images require additional RAM for undo, and the program may refuse a drawing operation if that allocation fails. Fit mode may hide or break single-pixel lines through downsampling; actual-size viewing shows the original pixels.

### Draw

Draw creates editable vector objects with a 640x400 logical page. Pick the shape and colour, drag to place it. Outline and filled rectangles, ellipses and circles, lines and text are supported. Choose the selection tool, then drag the object's interior to move it or a corner handle to resize. Duplication, deletion, single-level Undo and Quit are available. Save native .w9d to preserve object geometry; EPS export produces a printable vector representation. Open can import FIG 3.1 drawings; imported objects remain movable and resizable. Native W9DRAW 4 retains editable spline knots; click knots, Enter finishes open, C closes, Backspace removes the last knot, Esc cancels. Select and drag a knot to edit it. FIG 3.2 X-spline shape factors are retained but rendering is approximate; individual tangent handles are not directly editable. Some line styles, fonts and colours are simplified. Embedded pictures are represented by bounds, and drawings exceeding 512 objects are rejected. 45 of 47 bundled Xfig 3.1 examples imported in testing.

Resize the window to change available area, use + and - to zoom, Fit or F to show the page, 1 for 100%, and arrow keys or scrollbars to pan. The actual document coordinates and EPS output do not change with display zoom.

### Clock, Calendar, Calculator and Monitor

The clock shows analogue time and can be resized. Calendar displays a month calendar; use its navigation controls to switch month. Calculator supports precedence-aware arithmetic, powers, roots, logs, trigonometry, DEG/RAD/GRAD, scientific notation, memory and one-variable statistics; Enter evaluates. Monitor shows CPU busy percentage, 1/5/15-minute load, run/wait statistics, RAM (non-free versus free), swap backing allocation, and filesystem usage. A missing swap helper produces unavailable rather than an invented reading.

![Earlier native analogue clock development screenshot](images/clock.png)

Load average is not CPU percentage. The original frequent event polling was replaced with event-wait; monitor samples native statistics every five seconds, swap at 30 seconds, filesystems at 60 seconds. Idle load is normally low. A high load with low CPU utilization may reflect scheduling or I/O rather than CPU saturation.

### Web (Archaic)

The browser uses a separate Web Rendering Proxy (WRP) to render web pages as images and translate input into browser actions. It is not a modern local TLS/HTML/JavaScript engine. Start from the launcher, enter a URL in its interface, follow links and navigate using its browser controls. If the connection fails, check the WRP server address and network connectivity. Resize the window normally; page display is memory-optimized for the 256-colour desktop. For a different proxy, put host:port (no http:// prefix) in $HOME/.w9wrp or ask the administrator to edit /usr/w9desktop/etc/wrp.conf.

### Power Tiles

A graphical number-tile puzzle: combine matching tiles by moving them with the direction keys, using the game's on-screen controls as applicable. New games can be started from their reset control.

![Earlier native Power Tiles development screenshot](images/tiles.png)

## Recovery and limitations

Only one application action at a time is needed. Large colour images can use considerable memory. If windows cannot open with a semaphore or process limit error, close unneeded windows and inform the administrator. If an application becomes unresponsive, save other work and use the console or task list to recover; do not kill the window manager indiscriminately. The application suite is compact historical software, not a modern secured multi-user desktop. Keep the HP system and WRP on a trusted network.

![Rebuilt version of Archaic connected to WRP during release verification](images/web.png)
