#!/bin/sh
# Run in extracted w9desktop directory, as ordinary build user.
set -e
cd "`/bin/dirname "$0"`"
base=`pwd`
src=$base/src
bin=${W9BUILD-$base/build}
mkdir -p "$bin"
libs="-ldd98550 -ldd98556 -ldd98700 -ldd98720w -ldd98730 -ldd300h -ldd300l -lddbyte -lfontm -lwindow -lsb1 -lsb2 -lBSD"
flags="-O -DNOPROTO -I$src/common"
cd "$src/jpeg-6b"
make libjpeg.a
jpeg="$src/jpeg-6b/libjpeg.a"
cd "$src/clock"
cc $flags -o "$bin/w9clock" main.c clockface.c $libs
cc -O -o "$bin/test_face" test_face.c clockface.c
"$bin/test_face"
cd "$src/desktop"
cc $flags -o "$bin/w9mon" main.c $libs -lm
rm -f "$bin/w9cal" "$bin/w9calc"
ln "$bin/w9mon" "$bin/w9cal"
ln "$bin/w9mon" "$bin/w9calc"
"$bin/w9calc" -test-science
cc -O -o "$bin/wmon-swap" swap.c
cd "$src/files"
cc $flags -o "$bin/w9files" main.c $libs -lm
cd "$src/edit"
cc $flags -o "$bin/w9edit" main.c wtextarea.c textarea.c docfile.c $libs
"$bin/w9edit" -test
cd "$src/view"
cc $flags -I"$src/jpeg-6b" -o "$bin/w9view" main.c textarea.c wtextarea.c image.c gifread.c gif.c jpegread.c "$jpeg" $libs
cd "$src/paint"
cc $flags -I"$src/jpeg-6b" -o "$bin/w9paint" main.c paintops.c export.c textarea.c wtextarea.c image.c gifread.c gif.c jpegread.c "$jpeg" $libs -lm
cd "$src/draw"
cc $flags -o "$bin/w9draw" main.c $libs -lm
"$bin/w9draw" -test
"$bin/w9draw" -test-spline
cd "$src/tiles"
cc $flags -o "$bin/w9tiles" main.c $libs
"$bin/w9tiles" -test
cd "$src/web"
cc $flags -c main.c html.c http.c gif.c pic.c update.c nsock.c w9fb.c windows9000.c
cc -o "$bin/w9web.bin" main.o html.o http.o gif.o pic.o update.o nsock.o w9fb.o windows9000.o $libs
"$bin/w9web.bin" --version
cd "$src/launcher"
cc $flags -o "$bin/w9launcher" main.c $libs
"$bin/w9launcher" -test
cd "$src/tasks"
cc $flags -o "$bin/w9tasks" main.c $libs
"$bin/w9tasks" -test
cd "$src/word"
cc $flags -o "$bin/w9word" main.c $libs -lm
"$bin/w9word" -test
"$bin/w9word" -test-extra
cd "$src/common"
cc -O -o "$bin/testfont" testfont.c
"$bin/testfont"
cc -O -o "$bin/w9filtest" wf_test.c -lBSD
"$bin/w9filtest"
cp "$base/config/w9web" "$base/config/w9session" "$bin"
chmod 755 "$bin/w9web" "$bin/w9session"
echo "W9 Desktop v1.1 native build complete"
