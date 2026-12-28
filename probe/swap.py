"""swap.py <repository> <commit> <out> <editor .tar.gz>...: the same editor archives with the two repaired shader files (SunLit, SunNow) and this commit's id; every
other entry is copied as it is. Writes the .tar.gz, the .zip and the .meta.json, and compares old with new."""
import io, json, os, sys, tarfile
repo, commit, out = sys.argv[1:4]
sys.path.insert(0, os.path.join(repo, "Tools", "Release"))
import package
NAMES = ["SunLit.cqsh", "SunNow.cqsh"]
P = "Engine/src/Shaders/PostProcess/"
new = {n: open(os.path.join(repo, P + n), "rb").read() for n in NAMES}
os.makedirs(out, exist_ok=True)
for src in sys.argv[4:]:
    dst = os.path.join(out, os.path.basename(src)); done = []; n = 0
    with tarfile.open(src, "r:gz") as a, tarfile.open(dst, "w:gz", compresslevel=9, format=tarfile.GNU_FORMAT) as b:
        for m in a:
            n += 1
            if m.isfile():
                data = a.extractfile(m).read(); base = os.path.basename(m.name)
                if m.name.endswith(tuple(P + x for x in NAMES)):
                    data = new[base]; done.append(m.name)
                elif m.name == "conqueror-install.json":
                    j = json.loads(data); assert j["version"] == package.engine_version(); j["commit"] = commit
                    data = json.dumps(j, indent=1).encode(); done.append(m.name)
                m.size = len(data); b.addfile(m, io.BytesIO(data))
            else:
                b.addfile(m)
    assert sorted(os.path.basename(x) for x in done) == ["SunLit.cqsh", "SunNow.cqsh", "conqueror-install.json"], done
    size, count, differ = 0, 0, []
    with tarfile.open(src, "r:gz") as a, tarfile.open(dst, "r:gz") as b:
        for x, y in zip(a, b):
            count += 1
            assert (x.name, x.mode, x.type, x.linkname) == (y.name, y.mode, y.type, y.linkname), (x.name, y.name)
            if x.isfile():
                q = b.extractfile(y).read(); size += len(q)
                if a.extractfile(x).read() != q: differ.append(x.name)
    assert count == n and sorted(differ) == sorted(done), differ
    meta = json.load(open(src + ".meta.json")); package.write_meta(dst, meta)
    package.tar_to_zip(dst, dst[:-len(".tar.gz")] + ".zip")
    print(os.path.basename(dst), n, "entries, changed:", differ, os.path.getsize(dst), flush=True)
