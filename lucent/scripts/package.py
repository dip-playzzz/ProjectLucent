#!/usr/bin/env python3
"""Package Lucent into .levipack and unwrapped .mcmod; audit ELF/manifest/ZIP."""
import hashlib, json, pathlib, shutil, struct, subprocess, sys, tempfile, zipfile
root = pathlib.Path(__file__).resolve().parent.parent
out = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "dist"
out.mkdir(parents=True, exist_ok=True)
version = "1.0.0"
name = "liblucent.so"
package = root
manifest = json.loads((package / "manifest.json").read_text())
assert manifest["version"] == version and manifest["entry"] == name
native = root / "build" / name
assert native.is_file(), native

def audit(blob):
    assert blob[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", blob, 16) == (3, 183)
    with tempfile.TemporaryDirectory() as td:
        f = pathlib.Path(td) / name
        f.write_bytes(blob)
        syms = subprocess.check_output(["readelf", "--dyn-syms", "-W", str(f)], text=True)
        lines = [x for x in syms.splitlines() if x.endswith(" PLGetModRegistration")]
        assert len(lines) == 1 and "GLOBAL DEFAULT" in lines[0] and " UND " not in lines[0], lines
        print(lines[0].strip())

def add(z, path, data):
    info = zipfile.ZipInfo(path, date_time=(2026, 12, 21, 0, 0, 0))
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o100644 << 16
    z.writestr(info, data)

blob = native.read_bytes()
audit(blob)
sha = hashlib.sha256(blob).hexdigest()
for ext, wrap in (("levipack", True), ("mcmod", False)):
    target = out / f"Lucent.{ext}"
    with zipfile.ZipFile(target, "w") as z:
        add(z, "manifest.json", json.dumps(manifest, indent=2).encode())
        add(z, name, blob)
        add(z, "config/config.json", b'{"lookEnabled":true,"exposureEnabled":true}\n')
        add(z, "config/config.schema.json", (package / "config.schema.json").read_bytes())
        for extra in ("LICENSE", "NOTICES.md"):
            p = package / extra
            if p.is_file(): add(z, extra, p.read_bytes())
    with zipfile.ZipFile(target) as z:
        assert z.testzip() is None and len(z.namelist()) == len(set(z.namelist()))
        assert z.read("manifest.json") and z.read(name) == blob
    print(f"{target}: SHA256 {sha}")
print("ELF, manifest, archive and byte identity PASS")
