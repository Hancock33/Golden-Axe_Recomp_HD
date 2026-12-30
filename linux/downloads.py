#!/usr/bin/env python3
"""Headless HD pack downloader used by the in-game menu on Linux.

usage: python3 downloads.py --action hd|pc6 [--status FILE]     (run from the game folder)

Installs into data/ of the current folder. The status file always holds one line,
state|percent|detail (state = run, done or error). Same checks as windows/downloads.ps1.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import urllib.request
import zipfile

MANIFEST = "https://raw.githubusercontent.com/TheOmega-hash/Golden-Axe-HD-Assets/main/manifest.json"
URL_RE = re.compile(r"https://github\.com/TheOmega-hash/Golden-Axe-HD-Assets/releases/download/[A-Za-z0-9._/-]+\.zip")
MAX_ZIP = 536870912
MAX_TOTAL = 1073741824
MAX_FILES = 10000

STAGES = ["bonus_night"] + ["stage%d" % i for i in range(1, 9)]
PACKS = {
    "hd": {
        "key": "textures",
        "name": re.compile(r"data/(hd_bg_v8|hdobj|hd_tex|menu)/[A-Za-z0-9_./-]+\.(png|txt|ref)"),
        "folders": ["hd_bg_v8", "hdobj", "hd_tex", "menu"],
        "required": [],
    },
    "pc6": {
        "key": "textures_pc",
        "name": re.compile(r"data/hd_bg_pc_realesrgan/[A-Za-z0-9_-]+\.(png|ref)"),
        "folders": ["hd_bg_pc_realesrgan"],
        "required": [n + ".png" for n in STAGES + ["select", "title"]] + [n + ".ref" for n in STAGES],
    },
}

status_file = None


def set_status(state, pct, detail):
    line = "%s|%d|%s" % (state, pct, detail)
    if not status_file:
        print(line, flush=True)
        return
    tmp = status_file + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write(line)
    os.replace(tmp, status_file)


def open_url(url, timeout):
    return urllib.request.urlopen(
        urllib.request.Request(url, headers={"User-Agent": "Golden-Axe-Recomp-HD"}), timeout=timeout)


def download(url, dest, size, first, last):
    """Streams url to dest, returns the SHA-256; never writes more than `size` bytes."""
    digest, got, shown = hashlib.sha256(), 0, -1
    with open_url(url, 60) as src, open(dest, "wb") as out:
        while True:
            buf = src.read(1 << 20)
            if not buf:
                break
            got += len(buf)
            if got > size:
                raise ValueError("Package verification failed.")
            out.write(buf)
            digest.update(buf)
            pct = first + (last - first) * got // size
            if pct != shown:
                set_status("run", pct, "download")
                shown = pct
    if got != size:
        raise ValueError("Package verification failed.")
    return digest.hexdigest()


def extract(archive, out, name_re):
    with zipfile.ZipFile(archive) as z:
        entries = [e for e in z.infolist() if not e.filename.endswith("/")]
        names = {e.filename.lower() for e in entries}
        if (len(entries) > MAX_FILES or len(names) != len(entries)
                or sum(e.file_size for e in entries) > MAX_TOTAL
                or any(".." in e.filename or not name_re.fullmatch(e.filename) for e in entries)):
            raise ValueError("Invalid path or size in the package.")
        shown = -1
        for i, e in enumerate(entries, 1):
            z.extract(e, out)
            pct = 87 + 10 * i // len(entries)
            if pct != shown:
                set_status("run", pct, "install")
                shown = pct


def swap_in(new_data, data, backup, folders):
    """Replaces data/<folder> by the new ones; on any failure the old ones come back."""
    os.makedirs(data, exist_ok=True)
    os.makedirs(backup)
    done = []
    try:
        for folder in folders:
            old, saved = os.path.join(data, folder), os.path.join(backup, folder)
            if os.path.lexists(old):
                os.rename(old, saved)
            done.append(folder)
            os.rename(os.path.join(new_data, folder), old)
    except OSError:
        for folder in reversed(done):
            old, saved = os.path.join(data, folder), os.path.join(backup, folder)
            if os.path.isdir(old):
                shutil.rmtree(old)
            if os.path.lexists(saved):
                os.rename(saved, old)
        raise


def install(action, base):
    pack = PACKS[action]
    set_status("run", 1, "manifest")
    with open_url(MANIFEST, 30) as r:
        info = json.loads(r.read(1 << 20).decode("utf-8-sig")).get(pack["key"]) or {}
    url, sha, size = str(info.get("url")), str(info.get("sha256")), info.get("size")
    if (not URL_RE.fullmatch(url) or not re.fullmatch(r"[a-f0-9]{64}", sha)
            or not isinstance(size, int) or not 1 <= size <= MAX_ZIP):
        raise ValueError("Invalid manifest.")
    # inside the game folder: same file system as data/, so the final renames are atomic
    temp = tempfile.mkdtemp(prefix="hd-download-", dir=base)
    backup = os.path.join(temp, "backup")
    try:
        archive, out = os.path.join(temp, "pack.zip"), os.path.join(temp, "extracted")
        digest = download(url, archive, size, 2, 85)
        set_status("run", 86, "verify")
        if digest != sha:
            raise ValueError("Package verification failed.")
        extract(archive, out, pack["name"])
        new_data = os.path.join(out, "data")
        for folder in pack["folders"]:
            if not os.path.isdir(os.path.join(new_data, folder)):
                raise ValueError("Incomplete package.")
        for name in pack["required"]:
            if not os.path.isfile(os.path.join(new_data, pack["folders"][0], name)):
                raise ValueError("Incomplete PC package.")
        if action == "pc6":
            with open(os.path.join(new_data, pack["folders"][0], "complete.ok"), "w") as f:
                f.write("PC 6x\n")
        set_status("run", 98, "install")
        swap_in(new_data, os.path.join(base, "data"), backup, pack["folders"])
    except BaseException:
        # a folder that could not be restored stays in the backup instead of being deleted
        if os.path.isdir(backup) and os.listdir(backup):
            raise
        shutil.rmtree(temp, ignore_errors=True)
        raise
    shutil.rmtree(temp, ignore_errors=True)
    set_status("done", 100, "installed")


def main():
    global status_file
    ap = argparse.ArgumentParser(description="Downloads and installs the optional HD packs.")
    ap.add_argument("--action", choices=sorted(PACKS), required=True)
    ap.add_argument("--status")
    args = ap.parse_args()
    status_file = args.status
    try:
        install(args.action, os.getcwd())
    except Exception as e:
        set_status("error", 0, re.sub(r"[\r\n|]", " ", str(e) or type(e).__name__))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
