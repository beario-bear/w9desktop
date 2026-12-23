#!/bin/sh
# Install console startup profile in a pre-created, empty w9user home.
set -e
umask 022
PATH=/bin:/usr/bin:/etc
export PATH
cd "`/bin/dirname "$0"`"
test "`id | cut -c1-6`" = 'uid=0(' || exit 1
grep '^w9user:[^:]*:[0-9]*:[0-9]*:[^:]*:/users/w9user:/bin/sh$' /etc/passwd >/dev/null || { echo "Create w9user with vipw first"; exit 1; }
test ! -d /users/w9user || { echo "Home already exists; install profile manually"; exit 1; }
mkdir /users/w9user
chmod 700 /users/w9user
cp config/profile /users/w9user/.profile
chown w9user /users/w9user /users/w9user/.profile
chgrp users /users/w9user /users/w9user/.profile
chmod 644 /users/w9user/.profile
echo "Set a password with /bin/passwd w9user; log in at console."
