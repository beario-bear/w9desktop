# W9 Desktop 1.1 release

Release updated: 22 December 2026. Native HP Windows/9000 applications for HP-UX 7.0, HP 9000 Series 300 (tested on a 9000/370 in LEMU). This is not X11, Motif, or a replacement window server.

Start with the [User guide](docs/user.md), [Administrator guide](docs/admin.md), [Programmer guide](docs/program.md) and [Development handover](docs/handover.md). See also the historical [v1.1 development notes](docs/v1.1-development.md).

The src/ tree is the consolidated release source: one primary source per application, self-contained shared headers, original JPEG 6b library, Archaic networking/rendering modules, and native tests. config/ contains the tested session and browser scripts and account profile. The configured WRP endpoint is this site's setting; edit it for another installation. build.sh produces native binaries in build/ or absolute W9BUILD. install.sh defaults to /usr/w9desktop and accepts an absolute W9DEST; user-setup.sh creates a profile for an already registered user; swap-setup.sh is optional and privileged. Do not run them over an existing installation. Do not run user-setup.sh to change an existing user profile.

The HP libraries and headers are supplied by the existing HP-UX/Windows/9000 installation and are not redistributed. Original Archaic licensing is retained in src/view/Archaic.LICENS; IJG terms are in src/jpeg-6b/README. Archaic and derived GIF code have been adapted for native W9 graphics, HP-UX networking, display/event/resize handling and image viewing. Review upstream attribution and any redistribution terms before public release. No new license for original W9 code is imposed by this archive.

This release requires long-filename HFS on local storage. The 14-byte application workaround has been removed. Development variants and prior executables outside this folder are deliberately retained for rollback. The native release tree is /disk4/w9desktop-v1.1-release. The installed release is /usr/w9desktop; /usr/w9desktop-v1.0 is retained for rollback.

The accepted Word revision adds mouse selection, File/Edit/Format menus, eight-level undo/redo and Markdown import/export. The launcher displays W9 Desktop v1.1. Native builds and tests were run on HP-UX 7; the user confirmed the essential Word functionality. The source archive does not include binaries. See docs/admin.md for building and upgrading.
