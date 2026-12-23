#!/bin/sh
# Fresh installation only. Read docs/admin.md first.
set -e
umask 022
PATH=/bin:/usr/bin:/etc
export PATH
cd "`/bin/dirname "$0"`"
base=`pwd`
dest=${W9DEST-/usr/w9desktop}
bin=${W9BUILD-$base/build}
case "$dest" in /*) ;; *) echo "Use an absolute W9DEST"; exit 1;; esac
test "`id | cut -c1-6`" = 'uid=0(' || { echo "Must be root"; exit 1; }
test ! -d "$dest" && test ! -f "$dest" || { echo "Existing installation; see upgrade procedure"; exit 1; }
apps="w9launcher w9tasks w9clock w9mon w9files w9edit w9view w9paint w9draw w9word w9tiles w9web w9web.bin w9session"
for a in $apps; do test -f "$bin/$a" || exit 1; done
test -f "$base/config/wrp.conf"
mkdir "$dest" "$dest/bin" "$dest/etc"
for a in $apps; do
 cp "$bin/$a" "$dest/bin/$a"
 chown root "$dest/bin/$a"
 chgrp sys "$dest/bin/$a"
 chmod 755 "$dest/bin/$a"
done
ln "$dest/bin/w9mon" "$dest/bin/w9cal"
ln "$dest/bin/w9mon" "$dest/bin/w9calc"
cp "$base/config/wrp.conf" "$dest/etc/wrp.conf"
chown root "$dest/etc/wrp.conf"
chgrp sys "$dest/etc/wrp.conf"
chmod 644 "$dest/etc/wrp.conf"
echo "W9 Desktop 1.1 installed at $dest. Existing startup profile unchanged."
echo "Swap statistics optional: review and run swap-setup.sh separately."
