#!/usr/bin/env python3
"""
make_iso.py - builds an ISO9660 image that Open PS2 Loader (OPL) can boot:

    SYSTEM.CNF       BOOT2 = cdrom0:\\SLUS_000.00;1
    SLUS_000.00      the game ELF (BALATRO.ELF)
    BALATRO.PAK      scripts + sprites + music (tools/pack_assets.py)

Pure Python, no mkisofs needed.  Usage:
    python3 tools/make_iso.py BALATRO.ELF build/BALATRO.PAK dist [VOLUME_NAME]
Output: dist/SLUS_000.00.Balatro_PS2.iso   (copy it to the CD/ folder of your OPL drive)
"""
import datetime
import os
import struct
import sys

SECTOR = 2048
BOOT_NAME = "SLUS_000.00"


def b16(v):
    return struct.pack("<H", v) + struct.pack(">H", v)


def b32(v):
    return struct.pack("<I", v) + struct.pack(">I", v)


def pad_to(data, n):
    return data + b"\0" * ((-len(data)) % n)


def sectors(n):
    return (n + SECTOR - 1) // SECTOR


def dir_record(name, extent, size, is_dir, now):
    nl = len(name)
    ln = 33 + nl + (1 if nl % 2 == 0 else 0)
    date = bytes([now.year - 1900, now.month, now.day, now.hour, now.minute, now.second, 0])
    rec = struct.pack("<BB", ln, 0) + b32(extent) + b32(size) + date
    rec += struct.pack("<BBB", 2 if is_dir else 0, 0, 0) + b16(1) + struct.pack("<B", nl) + name
    return pad_to(rec, ln)


def text_date(now):
    return now.strftime("%Y%m%d%H%M%S").encode() + b"00" + b"\0"


def sp(s, n):
    return s.encode("ascii").ljust(n, b" ")[:n]


def build_iso(files, volume="BALATRO_PS2"):
    """files: list of (iso_name like 'SLUS_000.00;1', bytes). Returns the image bytes."""
    now = datetime.datetime.now(datetime.timezone.utc)
    files = sorted(files, key=lambda f: f[0])
    # layout: 16 system sectors, PVD(16), terminator(17), path tables(18,19), root dir(20), files...
    root_sector, first_file = 20, 21
    extents, cur = [], first_file
    for _, data in files:
        extents.append(cur)
        cur += max(1, sectors(len(data)))
    total = cur

    root = dir_record(b"\x00", root_sector, SECTOR, True, now) + dir_record(b"\x01", root_sector, SECTOR, True, now)
    for (name, data), ext in zip(files, extents):
        root += dir_record(name.encode("ascii"), ext, len(data), False, now)
    if len(root) > SECTOR:
        raise SystemExit("too many files for a single directory sector")
    root = pad_to(root, SECTOR)

    ptl = struct.pack("<BBIH", 1, 0, root_sector, 1) + b"\x00" + b"\x00"
    ptm = struct.pack(">BBIH", 1, 0, root_sector, 1) + b"\x00" + b"\x00"
    pt_size = 10

    pvd = bytearray(SECTOR)
    pvd[0:8] = b"\x01CD001\x01\x00"
    pvd[8:40] = sp("PLAYSTATION", 32)
    pvd[40:72] = sp(volume.upper(), 32)
    pvd[80:88] = b32(total)
    pvd[120:124] = b16(1)
    pvd[124:128] = b16(1)
    pvd[128:132] = b16(SECTOR)
    pvd[132:140] = b32(pt_size)
    pvd[140:144] = struct.pack("<I", 18)
    pvd[148:152] = struct.pack(">I", 19)
    pvd[156:190] = dir_record(b"\x00", root_sector, SECTOR, True, now)[:34]
    pvd[190:318] = sp("", 128)
    pvd[318:446] = sp("", 128)
    pvd[446:574] = sp("BALATRO PS2 PORT TOOLS", 128)
    pvd[574:702] = sp("PLAYSTATION", 128)
    pvd[702:739] = sp("", 37)
    pvd[739:776] = sp("", 37)
    pvd[776:813] = sp("", 37)
    pvd[813:830] = text_date(now)
    pvd[830:847] = text_date(now)
    pvd[847:864] = b"0000000000000000\0"
    pvd[864:881] = text_date(now)
    pvd[881] = 1

    term = bytearray(SECTOR)
    term[0:8] = b"\xffCD001\x01\x00"

    out = bytearray(16 * SECTOR)
    out += pvd + term + pad_to(ptl, SECTOR) + pad_to(ptm, SECTOR) + root
    for _, data in files:
        out += pad_to(data, SECTOR) if data else b"\0" * SECTOR
    assert len(out) == total * SECTOR, (len(out), total)
    return bytes(out)


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    elf, pak, outdir = sys.argv[1:4]
    volume = sys.argv[4] if len(sys.argv) > 4 else "BALATRO_PS2"
    for p in (elf, pak):
        if not os.path.isfile(p):
            print("missing file:", p)
            return 1
    cnf = ("BOOT2 = cdrom0:\\%s;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n" % BOOT_NAME).encode()
    files = [("SYSTEM.CNF;1", cnf),
             (BOOT_NAME + ";1", open(elf, "rb").read()),
             ("BALATRO.PAK;1", open(pak, "rb").read())]
    os.makedirs(outdir, exist_ok=True)
    out = os.path.join(outdir, "%s.Balatro_PS2.iso" % BOOT_NAME)
    with open(out, "wb") as fh:
        fh.write(build_iso(files, volume))
    print("wrote %s (%.2f MB)" % (out, os.path.getsize(out) / 1048576.0))
    return 0


if __name__ == "__main__":
    sys.exit(main())
