#!/usr/bin/env python3
"""Downloads the toolchains that come inside the language modules (47; only those whose licence allows redistribution): Zig (MIT),
Eclipse Temurin JDK 21 (GPL-2.0 + Classpath Exception), .NET 8 SDK (MIT), llvm-mingw (Apache-2.0 + LLVM exception, Windows C/C++),
and the Python of the macOS packages (python-build-standalone: CPython, PSF licence; it needs nothing else on the Mac).
The checksum of every file is verified against the publisher's own record; if it does not match the exit code is 1.

usage: fetch_toolchain.py <zig|jdk|dotnet|llvm-mingw|bundletool|python> <host: linux-x86_64|linux-arm64|windows-x86_64|macos-arm64|macos-x86_64> <target folder>
"""
import hashlib
import io
import json
import os
import re
import shutil
import sys
import tarfile
import tempfile
import urllib.request
import zipfile

UA = {"User-Agent": "conqueror-release"}


def get(url):
    """GitHub API requests are made with the workflow's token (GITHUB_TOKEN / GH_TOKEN): on GitHub's shared machines the anonymous
    limit is 60 requests an hour, and Release runs got stuck with "HTTP Error 403: rate limit exceeded". Retried on transient errors"""
    import time
    import urllib.error
    headers = dict(UA)
    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
    if token and url.startswith("https://api.github.com/"):
        headers["Authorization"] = "Bearer " + token
    for attempt in range(5):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=600) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code not in (403, 429, 500, 502, 503, 504) or attempt == 4:
                raise
            wait = 15 * (attempt + 1)
            print(f"{url}: HTTP {e.code}, retrying in {wait} s", file=sys.stderr)
            time.sleep(wait)
        except urllib.error.URLError:
            if attempt == 4:
                raise
            time.sleep(15 * (attempt + 1))


def version_key(v):
    return [int(p) if p.isdigit() else 0 for p in v.replace("-", ".").split(".")]


def verify(data, algo, expected):
    h = hashlib.new(algo, data).hexdigest()
    if h.lower() != expected.lower():
        sys.exit(f"checksum mismatch ({algo}): got {h}, expected {expected}")


def extract(data, name, dest, strip_to=None):
    tmp = tempfile.mkdtemp()
    try:
        if name.endswith(".zip"):
            zipfile.ZipFile(io.BytesIO(data)).extractall(tmp)
        else:
            with tarfile.open(fileobj=io.BytesIO(data)) as t:
                t.extractall(tmp, filter="tar")
        root = tmp
        entries = os.listdir(root)
        if len(entries) == 1 and os.path.isdir(os.path.join(root, entries[0])):
            root = os.path.join(root, entries[0])     # a single top folder is skipped
        if strip_to and os.path.isdir(os.path.join(root, strip_to)):
            root = os.path.join(root, strip_to)       # macOS JDK: Contents/Home
        if os.path.isdir(dest):
            shutil.rmtree(dest)
        shutil.copytree(root, dest, symlinks=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def zig(host, dest):
    index = json.loads(get("https://ziglang.org/download/index.json"))
    version = max((k for k in index if k != "master"), key=version_key)
    key = {"linux-x86_64": "x86_64-linux", "linux-arm64": "aarch64-linux", "windows-x86_64": "x86_64-windows", "macos-arm64": "aarch64-macos",
           "macos-x86_64": "x86_64-macos"}[host]
    entry = index[version][key]
    data = get(entry["tarball"])
    verify(data, "sha256", entry["shasum"])
    extract(data, entry["tarball"], dest)
    return f"Zig {version}"


def jdk(host, dest):
    osname, arch = {"linux-x86_64": ("linux", "x64"), "linux-arm64": ("linux", "aarch64"), "windows-x86_64": ("windows", "x64"),
                    "macos-arm64": ("mac", "aarch64"), "macos-x86_64": ("mac", "x64")}[host]
    info = json.loads(get(f"https://api.adoptium.net/v3/assets/latest/21/hotspot?architecture={arch}&image_type=jdk&os={osname}&vendor=eclipse"))
    pkg = info[0]["binary"]["package"]
    data = get(pkg["link"])
    verify(data, "sha256", pkg["checksum"])
    extract(data, pkg["name"], dest, strip_to=os.path.join("Contents", "Home") if osname == "mac" else None)
    return f"Temurin JDK {info[0]['version']['semver']}"


def dotnet(host, dest):
    meta = json.loads(get("https://dotnetcli.blob.core.windows.net/dotnet/release-metadata/8.0/releases.json"))
    latest = meta["latest-sdk"]
    rid = {"linux-x86_64": "linux-x64", "linux-arm64": "linux-arm64", "windows-x86_64": "win-x64", "macos-arm64": "osx-arm64",
           "macos-x86_64": "osx-x64"}[host]
    for rel in meta["releases"]:
        sdk = rel.get("sdk") or {}
        if sdk.get("version") != latest:
            continue
        for f in sdk["files"]:
            if f.get("rid") == rid and (f["name"].endswith(".zip") if rid.startswith("win") else f["name"].endswith(".tar.gz")):
                data = get(f["url"])
                verify(data, "sha512", f["hash"])
                os.makedirs(dest, exist_ok=True)
                tmp = dest + ".tmp"
                extract(data, f["name"], tmp)
                if os.path.isdir(dest):
                    shutil.rmtree(dest)
                os.rename(tmp, dest)
                return f".NET SDK {latest}"
    sys.exit(f".NET SDK {latest} for {rid} not found")


def llvm_mingw(host, dest):
    rel = json.loads(get("https://api.github.com/repos/mstorsjo/llvm-mingw/releases/latest"))
    for a in rel["assets"]:
        if a["name"].endswith("ucrt-x86_64.zip"):
            digest = a.get("digest") or ""
            if not digest.startswith("sha256:"):
                sys.exit("llvm-mingw asset has no SHA-256 digest; refusing to bundle an unverified download")
            data = get(a["browser_download_url"])
            verify(data, "sha256", digest.split(":", 1)[1])
            extract(data, a["name"], dest)
            return f"llvm-mingw {rel['tag_name']}"
    sys.exit("llvm-mingw ucrt-x86_64 zip not found")


def bundletool(host, dest):
    rel = json.loads(get("https://api.github.com/repos/google/bundletool/releases/latest"))
    for a in rel["assets"]:
        if a["name"].startswith("bundletool-all-") and a["name"].endswith(".jar"):
            digest = a.get("digest") or ""
            if not digest.startswith("sha256:"):
                sys.exit("bundletool asset has no SHA-256 digest; refusing to bundle an unverified download")
            data = get(a["browser_download_url"])
            verify(data, "sha256", digest.split(":", 1)[1])
            os.makedirs(dest, exist_ok=True)
            with open(os.path.join(dest, "bundletool.jar"), "wb") as f:
                f.write(data)
            return f"bundletool {rel['tag_name']} (Apache-2.0)"
    sys.exit("bundletool jar not found")


def python(host, dest):
    """CPython with headers for building and linking the macOS programs; what a script never needs (Tk, pip, tests, IDLE) is removed"""
    arch = {"macos-arm64": "aarch64", "macos-x86_64": "x86_64"}[host]
    rel = json.loads(get("https://api.github.com/repos/astral-sh/python-build-standalone/releases/latest"))
    for a in rel["assets"]:
        if re.fullmatch(rf"cpython-3\.14\.\d+\+\d+-{arch}-apple-darwin-install_only_stripped\.tar\.gz", a["name"]):
            digest = a.get("digest") or ""
            if not digest.startswith("sha256:"):
                sys.exit("the Python asset has no SHA-256 digest; refusing to bundle an unverified download")
            data = get(a["browser_download_url"])
            verify(data, "sha256", digest.split(":", 1)[1])
            extract(data, a["name"], dest)
            lib = os.path.join(dest, "lib")
            std = os.path.join(lib, "python3.14")
            for name in ("test", "idlelib", "tkinter", "turtledemo", "ensurepip", "site-packages", "pydoc_data"):
                shutil.rmtree(os.path.join(std, name), ignore_errors=True)
            for folder, pattern in ((std, r"config-.*|turtle\.py"), (os.path.join(std, "lib-dynload"), r"_tkinter.*|_test.*|_ctypes_test.*|_xx.*|xx.*"),
                                    (lib, r"(lib)?(tcl|tk|itcl|thread).*")):
                for name in os.listdir(folder) if os.path.isdir(folder) else []:
                    if re.fullmatch(pattern, name, re.I):
                        p = os.path.join(folder, name)
                        shutil.rmtree(p) if os.path.isdir(p) and not os.path.islink(p) else os.remove(p)
            return a["name"].split("-apple")[0]
    sys.exit(f"no Python 3.14 for {host}")


def main():
    tool, host, dest = sys.argv[1], sys.argv[2], os.path.abspath(sys.argv[3])
    what = {"zig": zig, "jdk": jdk, "dotnet": dotnet, "llvm-mingw": llvm_mingw, "bundletool": bundletool, "python": python}[tool](host, dest)
    with open(os.path.join(dest, "BUNDLED.txt"), "w") as f:
        f.write(f"{what} for {host}, bundled by Conqueror's Engine (see the tool's own license file in this folder).\n")
    print(f"{tool}: {what} -> {dest}")


if __name__ == "__main__":
    main()
