#!/usr/bin/env python3
"""Read-only XDVDFS (Original Xbox XISO) extractor for Marvel Nemesis NX.
Never modifies the source ISO. Extracts game files to switch/MarvelNemesisNX/game/
and copies default.xbe to port/assets/default.xbe.
"""
import hashlib
import os
import shutil
import struct
import sys
import time

ISO_PATH = r"D:\Projetos Dev\heronemesis-nx\iso\Marvel Nemesis - Rise of the Imperfects (USA).iso"
GAME_OUT = r"D:\Projetos Dev\heronemesis-nx\switch\MarvelNemesisNX\game"
ASSETS_OUT = r"D:\Projetos Dev\heronemesis-nx\port\assets"
EXPECTED_SHA1 = "66481feb81d9a00a63f0d2f0a203a297b712cfb5"
SKIP_TOP_FILES = {"dashupdate.xbe", "update.xbe"}


def extract():
    t0 = time.time()
    os.makedirs(GAME_OUT, exist_ok=True)
    os.makedirs(ASSETS_OUT, exist_ok=True)
    files = []
    with open(ISO_PATH, "rb") as f:
        f.seek(0x10000)
        sig = f.read(20)
        if sig != b"MICROSOFT*XBOX*MEDIA":
            raise RuntimeError("Invalid XDVDFS header")
        root_sec, root_sz = struct.unpack("<II", f.read(8))

        def walk(sec, sz, prefix=""):
            if sec == 0 or sz == 0:
                return
            f.seek(sec * 2048)
            data = f.read(sz)

            def visit(off):
                if off == 0xFFFF or off * 4 >= len(data):
                    return
                pos = off * 4
                left, right, f_sec, f_sz, attr, name_len = struct.unpack_from("<HHIIBB", data, pos)
                name = data[pos + 14 : pos + 14 + name_len].decode("latin1")
                if left:
                    visit(left)
                rel = os.path.join(prefix, name) if prefix else name
                if attr & 0x10:
                    walk(f_sec, f_sz, rel)
                else:
                    if not prefix and name.lower() in SKIP_TOP_FILES:
                        pass
                    else:
                        files.append((rel, f_sec, f_sz))
                if right:
                    visit(right)

            visit(0)

        walk(root_sec, root_sz)
        print(f"Extracting {len(files)} files (skipping Xbox Live updater XBEs)...")
        total_bytes = 0
        for idx, (rel, sec, sz) in enumerate(files):
            dst = os.path.join(GAME_OUT, rel)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            if os.path.exists(dst) and os.path.getsize(dst) == sz:
                total_bytes += sz
                continue
            f.seek(sec * 2048)
            remaining = sz
            with open(dst, "wb") as out:
                while remaining > 0:
                    chunk = f.read(min(remaining, 1024 * 1024))
                    if not chunk:
                        break
                    out.write(chunk)
                    remaining -= len(chunk)
            total_bytes += sz
            if (idx + 1) % 2000 == 0:
                print(f"  {idx + 1}/{len(files)} files ({total_bytes / (1024*1024):.1f} MB)...")

    xbe_src = os.path.join(GAME_OUT, "default.xbe")
    xbe_dst = os.path.join(ASSETS_OUT, "default.xbe")
    shutil.copy2(xbe_src, xbe_dst)
    h1 = hashlib.sha1(open(xbe_dst, "rb").read()).hexdigest()
    h256 = hashlib.sha256(open(xbe_dst, "rb").read()).hexdigest()
    print(f"Done in {time.time() - t0:.1f}s: {len(files)} files, {total_bytes / (1024*1024):.2f} MB")
    print(f"default.xbe SHA-1:   {h1} (match={h1 == EXPECTED_SHA1})")
    print(f"default.xbe SHA-256: {h256}")
    if h1 != EXPECTED_SHA1:
        sys.exit(1)


if __name__ == "__main__":
    extract()
