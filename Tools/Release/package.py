#!/usr/bin/env python3
"""Release packages (47): the editor and module archives (.tar.gz) the Hub downloads. Next to every archive a .meta.json that
make_manifest.py reads is written.

usage:
  package.py editor --bin build/bin --host linux-x86_64 --out dist [--channel official|prerelease|conquerorx] [--commit SHA]
  package.py module <id> --host any|<host> --out dist --add <source>[=<path in the archive>] ... [--bundles jdk,dotnet]

Editor archive: the contents of build/bin (except logs, caches, test projects) + conqueror-install.json (version, commit, channel).
Module archive: the Hub extracts it into <install>/Modules/<id>/; the files / folders given with --add go to the archive root (or to =path).
"""
import argparse
import json
import os
import re
import sys
import tarfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SKIP_DIRS = {"Library", "Logs", "logs", "Temp", "regression", "__pycache__", ".cache", "Cache", "Modules"}
# Logs, debug files, the local cache / black box; the NVIDIA DLSS runtime is NEVER distributed (separate license)
SKIP_FILES = re.compile(r"(\.log|\.pdb|\.ilk|\.exp|\.lib|\.a|imgui\.ini|\.result\.txt|blackbox\.bin|\.log\.\d+)$|^libnvidia-ngx|^nvngx", re.I)


def engine_version():
    text = open(os.path.join(ROOT, "Engine", "src", "Core", "Base", "Version.h"), encoding="utf-8").read()
    return re.search(r'#define CQ_ENGINE_VERSION "([^"]+)"', text).group(1)


PROGRAMS = re.compile(r"^(conquerors(engine|launcher|runtime)[^.]*|.*\.(sh|AppImage))$")


def tar_filter(info):
    # Readable by everyone, executables stay executable; ownership zero (reproducible archive). GitHub's artifacts drop the mode of a file, so the extra
    # Linux and BSD players arrived here without the right to run
    if info.isfile() and PROGRAMS.match(os.path.basename(info.name)):
        info.mode |= 0o111
    info.uid = info.gid = 0
    info.uname = info.gname = ""
    info.mtime = 0
    return info


NEVER = re.compile(r"^(libnvidia-ngx|nvngx)", re.I)   # NVIDIA DLSS: always left out


def add_tree(tar, src, arc, skip=True):
    if NEVER.search(os.path.basename(src)):
        return 0
    if os.path.isfile(src) or os.path.islink(src):
        tar.add(src, arcname=arc, recursive=False, filter=tar_filter)
        return os.path.getsize(src) if os.path.isfile(src) else 0
    total = 0
    for dirpath, dirnames, filenames in os.walk(src):
        dirnames[:] = sorted(d for d in dirnames if not (skip and d in SKIP_DIRS))
        for name in sorted(filenames):
            if (skip and SKIP_FILES.search(name)) or NEVER.search(name):
                continue
            p = os.path.join(dirpath, name)
            rel = os.path.relpath(p, src)
            tar.add(p, arcname=os.path.join(arc, rel) if arc else rel, recursive=False, filter=tar_filter)
            if os.path.isfile(p) and not os.path.islink(p):
                total += os.path.getsize(p)
    return total


def tar_to_zip(tar_path, zip_path):
    """The same archive as a .zip for people who download it by hand (the Hub uses the .tar.gz). The Unix mode of every file (the executables
    stay executable) and the symbolic links (the executables' compatibility names) are kept in the entries' external attributes, which
    Info-ZIP unzip, Python and macOS Archive Utility read."""
    with tarfile.open(tar_path, "r:gz") as tar, zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for m in tar:
            zi = zipfile.ZipInfo(m.name + ("/" if m.isdir() else ""), date_time=(1980, 1, 1, 0, 0, 0))
            zi.create_system = 3
            if m.issym():
                zi.external_attr = (0o120777 << 16)
                z.writestr(zi, m.linkname)
            elif m.isdir():
                zi.external_attr = (0o40755 << 16) | 0x10
                z.writestr(zi, b"")
            elif m.isfile():
                zi.external_attr = ((0o100000 | (m.mode & 0o777)) << 16)
                zi.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(zi, tar.extractfile(m).read())


def write_meta(archive, meta):
    meta["installed_size"] = meta.get("installed_size", 0)
    with open(archive + ".meta.json", "w") as f:
        json.dump(meta, f, indent=1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("kind", choices=["editor", "module"])
    ap.add_argument("id", nargs="?")
    ap.add_argument("--bin")
    ap.add_argument("--lib", help="shared libraries for lib/ (only .so / .dylib files are taken)")
    ap.add_argument("--host", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--channel", default="official")
    ap.add_argument("--commit", default=os.environ.get("GITHUB_SHA", ""))
    ap.add_argument("--add", action="append", default=[])
    ap.add_argument("--bundles", default="")
    ap.add_argument("--zip", action="store_true", help="editor: also write the archive as a .zip next to the .tar.gz")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    version = engine_version()

    if args.kind == "editor":
        tag = f"conquerorx-{args.commit[:8]}" if args.channel == "conquerorx" else version
        name = f"conquerorsengine-{tag}-{args.host}.tar.gz"
        path = os.path.join(args.out, name)
        info = json.dumps({"version": version, "commit": args.commit, "channel": args.channel}, indent=1).encode()
        with tarfile.open(path, "w:gz", compresslevel=9, format=tarfile.GNU_FORMAT) as tar:
            # Layout: bin/ (editor, Hub, player; RUNPATH $ORIGIN/../lib) + lib/ (shared libraries; on macOS also Python)
            size = add_tree(tar, args.bin, "bin")
            if args.lib and os.path.isdir(args.lib):
                for lib in sorted(os.listdir(args.lib)):
                    p = os.path.join(args.lib, lib)
                    if (".so" in lib or lib.endswith(".dylib")) and not SKIP_FILES.search(lib) and (os.path.isfile(p) or os.path.islink(p)):
                        size += add_tree(tar, p, os.path.join("lib", lib))
                    elif re.fullmatch(r"python3\.\d+", lib):     # macOS: the standard library of the Python that comes with the editor
                        size += add_tree(tar, p, os.path.join("lib", lib))
            # Packagers (Build looks for the scripts upward from the editor's folder): Tools/<platform>
            for tool in ("Android", "Web", "iOS", "HarmonyOS", "Linux", "Windows", "macOS", "QNX", "Hurd", "FFmpeg"):
                src = os.path.join(ROOT, "Tools", tool)
                if os.path.isdir(src):
                    size += add_tree(tar, src, os.path.join("Tools", tool))
            ti = tarfile.TarInfo("conqueror-install.json")
            ti.size = len(info)
            ti.mode = 0o644
            import io
            tar.addfile(ti, io.BytesIO(info))
        write_meta(path, {"kind": "editor", "host": args.host, "installed_size": size})
        if args.zip:
            zip_path = path[: -len(".tar.gz")] + ".zip"
            tar_to_zip(path, zip_path)
            print(f"{os.path.basename(zip_path)}: {os.path.getsize(zip_path) / 1048576:.1f} MB")
    else:
        if not args.id:
            sys.exit("module id missing")
        name = f"module-{args.id}-{args.host}.tar.gz"
        path = os.path.join(args.out, name)
        size = 0
        with tarfile.open(path, "w:gz", compresslevel=9, format=tarfile.GNU_FORMAT) as tar:
            for spec in args.add:
                src, _, arc = spec.partition("=")
                if not os.path.exists(src):
                    sys.exit(f"missing: {src}")
                size += add_tree(tar, src, arc or os.path.basename(src.rstrip("/")), skip=False)
        bundles = [b for b in args.bundles.split(",") if b]
        write_meta(path, {"kind": "module", "id": args.id, "host": args.host, "bundles": bundles, "installed_size": size})
    print(f"{name}: {os.path.getsize(path) / 1048576:.1f} MB")


if __name__ == "__main__":
    main()
