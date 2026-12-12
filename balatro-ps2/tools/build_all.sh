#!/bin/sh
# Build completo en tu PC (Linux/WSL/Mac con Docker):  sh tools/build_all.sh /ruta/Balatro-DS-Port-main
set -e
cd "$(dirname "$0")/.."
DS="${1:?uso: sh tools/build_all.sh /ruta/al/Balatro-DS-Port-main}"
python3 tools/pack_assets.py "$DS" build/BALATRO.PAK
sh tools/fetch_lua.sh
docker run --rm -v "$PWD":/src -w /src ps2dev/ps2dev:latest make
python3 tools/make_iso.py BALATRO.ELF build/BALATRO.PAK dist
echo "Listo: BALATRO.ELF y dist/*.iso"
