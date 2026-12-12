#!/bin/sh
# Downloads Lua 5.1.5 and copies the interpreter sources (no lua.c / luac.c) to third_party/lua51/.
# Lua 5.1 is what MicroLua DS runs, so the game's scripts behave exactly as on the DS.
set -e
cd "$(dirname "$0")/.."
OUT=third_party/lua51
if [ -f "$OUT/lvm.c" ]; then echo "Lua already in $OUT"; exit 0; fi
mkdir -p "$OUT" third_party/_dl
URL=https://www.lua.org/ftp/lua-5.1.5.tar.gz
if command -v curl >/dev/null 2>&1; then curl -L -o third_party/_dl/lua.tgz "$URL"
else wget -O third_party/_dl/lua.tgz "$URL"; fi
tar -xzf third_party/_dl/lua.tgz -C third_party/_dl
cp third_party/_dl/lua-5.1.5/src/*.c third_party/_dl/lua-5.1.5/src/*.h "$OUT"/
rm -f "$OUT/lua.c" "$OUT/luac.c" "$OUT/print.c"
rm -rf third_party/_dl
echo "Lua 5.1.5 ready in $OUT"
