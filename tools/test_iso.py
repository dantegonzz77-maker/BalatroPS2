#!/usr/bin/env python3
"""Builds an ISO from stand-in files and reads it back with an independent parser."""
import hashlib, os, struct, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_iso

def parse(img):
    assert img[16*2048:16*2048+8] == b"\x01CD001\x01\x00", "bad PVD"
    pvd = img[16*2048:17*2048]
    assert img[17*2048] == 255, "no terminator"
    le, be = struct.unpack_from("<I", pvd, 80)[0], struct.unpack_from(">I", pvd, 84)[0]
    assert le == be == len(img)//2048, "volume size mismatch"
    assert struct.unpack_from("<H", pvd, 128)[0] == 2048
    root = pvd[156:190]
    ext = struct.unpack_from("<I", root, 2)[0]
    d = img[ext*2048:(ext+1)*2048]
    files, i = {}, 0
    while i < len(d) and d[i]:
        ln = d[i]
        e = struct.unpack_from("<I", d, i+2)[0]; s = struct.unpack_from("<I", d, i+10)[0]
        assert struct.unpack_from(">I", d, i+6)[0] == e and struct.unpack_from(">I", d, i+14)[0] == s
        nl = d[i+32]; name = d[i+33:i+33+nl]
        if name not in (b"\x00", b"\x01"):
            files[name.decode()] = img[e*2048:e*2048+s]
        i += ln
    return files

def main():
    elf = os.urandom(70001); pak = os.urandom(300000)
    with tempfile.TemporaryDirectory() as t:
        e, p = os.path.join(t, "a.elf"), os.path.join(t, "a.pak")
        open(e, "wb").write(elf); open(p, "wb").write(pak)
        assert make_iso.main.__code__ and os.system("python3 %s %s %s %s >/dev/null" % (
            os.path.join(os.path.dirname(__file__), "make_iso.py"), e, p, t)) == 0
        img = open(os.path.join(t, "SLUS_000.00.Balatro_PS2.iso"), "rb").read()
    files = parse(img)
    assert set(files) == {"SYSTEM.CNF;1", "SLUS_000.00;1", "BALATRO.PAK;1"}, files.keys()
    assert files["SLUS_000.00;1"] == elf and files["BALATRO.PAK;1"] == pak
    assert b"BOOT2 = cdrom0:\\SLUS_000.00;1" in files["SYSTEM.CNF;1"]
    assert len(img) % 2048 == 0
    print("ISO test OK: %d sectors, 3 files read back byte-identical" % (len(img)//2048))

if __name__ == "__main__":
    main()
