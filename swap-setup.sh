#!/bin/sh
# Optional, on the verified Series 300 HP-UX 7.0 kernel only.
set -e
umask 022
PATH=/bin:/usr/bin:/etc
export PATH
cd "`/bin/dirname "$0"`"
test "`id | cut -c1-6`" = 'uid=0(' || exit 1
test ! -f /usr/bin/wmon-swap || { echo "Existing helper; refusing overwrite"; exit 1; }
test -f build/wmon-swap
# Root must inspect source and trust the locally compiled executable first.
build/wmon-swap
cp build/wmon-swap /usr/bin/wmon-swap
chown root /usr/bin/wmon-swap
chgrp sys /usr/bin/wmon-swap
chmod 2555 /usr/bin/wmon-swap
echo "Installed read-only setgid sys helper; test as ordinary user."
