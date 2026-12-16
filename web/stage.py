#!/usr/bin/env python3
"""Assemble the site in build/site: the page, the client and server engines,
the game's data, and the licences. build/site is also the gh-pages checkout
that publish_site.sh pushes, so its .git is kept.
"""
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE = os.path.join(ROOT, "engine")
OUT = os.path.join(ROOT, "build", "site")
WEB = os.path.join(ROOT, "web")


def read(*path):
    with open(os.path.join(*path), "rb") as f:
        return f.read()


def game_data():
    """The files the engine expects under /game, as (path, bytes)."""
    files = {}

    def add(src, dst, keep=lambda name: True):
        for d, _, names in os.walk(os.path.join(ENGINE, src)):
            for n in names:
                full = os.path.join(d, n)
                if keep(n):
                    files[f"/game/{dst}/{os.path.relpath(full, os.path.join(ENGINE, src))}"] = read(full)

    add("config", "config", lambda n: n.endswith((".cfg", ".srv")))
    add("language", "language", lambda n: n.endswith(".txt") and n not in ("new.txt", "update.txt"))
    add("textures", "textures", lambda n: n.endswith((".png", ".jpg")))
    add("models", "models", lambda n: n.endswith((".mod", ".obj")))
    add("sound", "sound", lambda n: n.endswith(".wav"))
    # Templates that upstream's configure fills in.
    files["/game/config/aiplayers.cfg"] = read(ENGINE, "config", "aiplayers.cfg.in")
    files["/game/language/languages.txt"] = read(ENGINE, "language", "languages.txt.in").replace(b"@progtitle@", b"Armagetron Advanced")
    files["/game/config/autoexec.cfg"] = read(WEB, "autoexec.cfg")

    # Maps, renamed to their canonical names by upstream's own script.
    maps = os.path.join(ROOT, "build", "maps")
    subprocess.run(["sh", "batch/make/sortresources", "resource/proto", maps, "batch/make/sortresources.py"],
                   cwd=ENGINE, check=True, stdout=subprocess.DEVNULL)
    for d, _, names in os.walk(maps):
        for n in names:
            if n.endswith((".xml", ".dtd")):
                full = os.path.join(d, n)
                files["/game/resource/included/" + os.path.relpath(full, maps)] = read(full)
    return sorted(files.items())


def main():
    os.makedirs(OUT, exist_ok=True)
    for name in os.listdir(OUT):
        path = os.path.join(OUT, name)
        if name != ".git":
            shutil.rmtree(path) if os.path.isdir(path) else os.remove(path)

    for kind, name in (("client", "armagetron"), ("server", "armagetron-server")):
        for ext in ("js", "wasm"):
            src = os.path.join(ROOT, "build", kind, f"{name}.{ext}")
            if not os.path.exists(src):
                sys.exit(f"missing {src}: run `pixi run build` first")
            shutil.copy(src, OUT)

    files = game_data()
    index = json.dumps([[p, len(b)] for p, b in files]).encode()
    with open(os.path.join(OUT, "gamedata.bin"), "wb") as f:
        f.write(struct.pack("<I", len(index)) + index + b"".join(b for _, b in files))

    for f in ("netplay.js", "p2p.js", "gamedata.js", "server-worker.js"):
        shutil.copy(os.path.join(WEB, f), OUT)
    shutil.copytree(os.path.join(WEB, "vendor"), os.path.join(OUT, "vendor"))
    shutil.copytree(os.path.join(ROOT, "licenses"), os.path.join(OUT, "licenses"))
    shutil.copy(os.path.join(ENGINE, "textures", "title.jpg"), OUT)
    shutil.copy(os.path.join(ENGINE, "textures", "icon.png"), OUT)
    shutil.copy(os.path.join(WEB, "SOURCE.md"), OUT)
    open(os.path.join(OUT, ".nojekyll"), "w").close()

    # The page asks for everything with ?v=<build>, so a new build is never
    # mixed with cached files from an old one.
    h = hashlib.sha256()
    for name in sorted(os.listdir(OUT)):
        if os.path.isfile(os.path.join(OUT, name)):
            h.update(read(OUT, name))
    build = h.hexdigest()[:12]
    page = read(WEB, "index.html").decode()
    page = page.replace("@BUILD@", build)
    for f in ("netplay.js", "gamedata.js"):
        page = page.replace(f'src="{f}"', f'src="{f}?v={build}"')
    with open(os.path.join(OUT, "index.html"), "w") as f:
        f.write(page)
    total = sum(os.path.getsize(os.path.join(d, n)) for d, _, ns in os.walk(OUT) if ".git" not in d.split(os.sep) for n in ns)
    print(f"build {build}: {total / 1e6:.1f} MB in {OUT}")


if __name__ == "__main__":
    main()
