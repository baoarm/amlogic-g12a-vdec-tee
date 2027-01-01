#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2027 baoarm & Claude
"""Copy the two signed vendor files this driver needs out of your own ROM into rom/.

usage: extract-rom.py SOURCE
SOURCE: a full eMMC dump, super.img, vendor.img (raw, not sparse) or a directory with the vendor files.
SOURCE is only read. Needs debugfs (e2fsprogs) for ext4, fsck.erofs (erofs-utils) for EROFS.
"""
import os, shutil, struct, subprocess, sys, tempfile

NAMES = ("video_ucode.bin", "526fc4fc-7ee6-4a12-96e3-83da9565bce8.ta")
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "rom")
MIB = 1 << 20
LP_GEOMETRY = b"gDla"		# at super + 4096
LP_HEADER = b"0PLA"		# at super + 12288


def find_super(f, size):
    """Android dynamic partitions are aligned to 1 MiB in the dump."""
    for base in range(0, size - 16384, MIB):
        f.seek(base + 4096)
        if f.read(4) == LP_GEOMETRY:
            f.seek(base + 12288)
            if f.read(4) == LP_HEADER:
                return base
    return None


def vendor_extents(f, base):
    """Yield (offset, length) of the vendor partition inside the image."""
    f.seek(base + 12288)
    header = f.read(256)
    header_size = struct.unpack_from("<I", header, 8)[0]
    (part_off, part_num, part_size, ext_off, ext_num, ext_size) = struct.unpack_from("<6I", header, 80)
    tables = base + 12288 + header_size
    for i in range(part_num):
        f.seek(tables + part_off + i * part_size)
        name, _, first, count, _ = struct.unpack("<36s4I", f.read(52))
        if name.rstrip(b"\0").decode() not in ("vendor", "vendor_a") or not count:
            continue
        for k in range(first, first + count):
            f.seek(tables + ext_off + k * ext_size)
            sectors, kind, start, _ = struct.unpack("<QIQI", f.read(24))
            yield (base + start * 512 if kind == 0 else None), sectors * 512
        return


def unpack_vendor(source, tmp):
    """Return a raw vendor image: SOURCE itself, or a copy taken out of super."""
    size = os.path.getsize(source)
    with open(source, "rb") as f:
        if f.read(4) == b"\x3a\xff\x26\xed":
            sys.exit("sparse image: convert it first with simg2img")
        base = find_super(f, size)
        if base is None:
            return source
        out = os.path.join(tmp, "vendor.img")
        with open(out, "wb") as o:
            for offset, length in vendor_extents(f, base):
                if offset is None:
                    o.seek(length, 1)
                    continue
                f.seek(offset)
                while length:
                    block = f.read(min(length, 4 * MIB))
                    if not block:
                        sys.exit("the image is shorter than its partition table says")
                    o.write(block)
                    length -= len(block)
            o.truncate()
        if not os.path.getsize(out):
            sys.exit("no vendor partition in super")
        return out


def unpack_files(image, tmp):
    out = os.path.join(tmp, "files")
    os.mkdir(out)
    with open(image, "rb") as f:
        f.seek(1024)
        block = f.read(64)
    if block[56:58] == b"\x53\xef":
        subprocess.run(["debugfs", "-R", "rdump / " + out, image], stderr=subprocess.DEVNULL, check=True)
    elif block[:4] == b"\xe2\xe1\xf5\xe0":
        subprocess.run(["fsck.erofs", "--extract=" + out, "--overwrite", image], stdout=subprocess.DEVNULL, check=True)
    else:
        sys.exit("no ext4 or EROFS vendor file system found in " + image)
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    source = sys.argv[1]
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR", "/var/tmp")) as tmp:
        tree = source if os.path.isdir(source) else unpack_files(unpack_vendor(source, tmp), tmp)
        found = {}
        for folder, _, files in os.walk(tree):
            for name in files:
                if name in NAMES:
                    found.setdefault(name, os.path.join(folder, name))
        missing = [n for n in NAMES if n not in found]
        if missing:
            sys.exit("not in this ROM: " + ", ".join(missing))
        os.makedirs(OUT, exist_ok=True)
        for name, path in found.items():
            shutil.copyfile(path, os.path.join(OUT, name))
            print("rom/%s  <-  %s" % (name, os.path.relpath(path, tree)))


main()
