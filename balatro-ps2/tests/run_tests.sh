#!/bin/sh
# Pruebas en PC (el juego REAL pasando por bind.c con un renderer por software).
# Uso: sh tests/run_tests.sh /ruta/Balatro-DS-Port-main
set -e
cd "$(dirname "$0")/.."
DS="${1:?uso: sh tests/run_tests.sh /ruta/al/Balatro-DS-Port-main}"
export ASAN_OPTIONS=detect_leaks=0
python3 tools/pack_assets.py "$DS" build/BALATRO.PAK
make -f Makefile.host
H="./hostrun --pak build/BALATRO.PAK --compat host/compat54.lua --compat host/memprobe.lua"
fail=0
for seed in 1 2 3 4 5; do
  out=$($H --frames 4000 --fuzz $seed 2>&1)
  if echo "$out" | grep -q "drawTextBox\|LUA ERROR\|AddressSanitizer\|runtime error"; then
    echo "FAIL fuzz seed $seed"; echo "$out" | grep -m3 "drawTextBox\|LUA ERROR\|Sanitizer\|runtime error"; fail=1
  else echo "ok   fuzz seed $seed (4000 frames, sin errores)"; fi
done
$H --frames 700 --press 50:A --press 70:A --press 90:A --press 110:A \
   --press 150:Up --press 158:Right --press 170:Up --press 178:Right --press 190:Up --press 260:A \
   --shot 250:build/t_select.ppm --shot 330:build/t_scored.ppm --wav build/t_music.wav >/dev/null 2>&1
python3 - <<'PY'
import wave, struct, sys
w = wave.open("build/t_music.wav"); n = w.getnframes(); d = w.readframes(n)
s = struct.unpack("<%dh" % n, d); peak = max(abs(x) for x in s); rms = (sum(x*x for x in s)/n) ** 0.5
assert w.getframerate() == 22050 and w.getnchannels() == 1
assert rms > 300, "audio is silent"; assert peak < 32767, "audio clips"
print("ok   audio: %.1f s, peak %d, rms %.0f" % (n/22050.0, peak, rms))
PY
python3 tools/test_iso.py
[ $fail = 0 ] && echo "TODO OK" || { echo "HAY FALLAS"; exit 1; }
