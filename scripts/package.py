#!/usr/bin/env python3
"""Package Lucent into .levipack and unwrapped .mcmod; audit ELF/manifest/ZIP."""
import hashlib
import json
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

root = pathlib.Path(__file__).resolve().parent.parent
out = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "dist"
out.mkdir(parents=True, exist_ok=True)

manifest = json.loads((root / "manifest.json").read_text())
version = manifest["version"]
name = manifest["entry"]
assert manifest["name"] == "Lucent"
assert isinstance(version, str) and re.fullmatch(r"\d+\.\d+\.\d+", version), version
assert name == "liblucent.so"

# Validate version declarations agree.
lip = (root / "lip.toml").read_text()
m = re.search(r'^version\s*=\s*"([^"]+)"\s*$', lip, re.MULTILINE)
assert m and m.group(1) == version, f"lip.toml version mismatch: {m.group(1) if m else None} != {version}"
cmake = (root / "CMakeLists.txt").read_text()
m = re.search(r"project\(Lucent VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)\s+LANGUAGES CXX\)", cmake)
assert m and m.group(1) == version, f"CMakeLists.txt version mismatch: {m.group(1) if m else None} != {version}"
changelog = (root / "CHANGELOG.md").read_text()
assert f"## {version}" in changelog, f"CHANGELOG.md missing ## {version}"

native = root / "build" / name
assert native.is_file(), native


def audit(blob: bytes) -> None:
    assert blob[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", blob, 16) == (3, 183)
    with tempfile.TemporaryDirectory() as td:
        f = pathlib.Path(td) / name
        f.write_bytes(blob)
        syms = subprocess.check_output(["readelf", "--dyn-syms", "-W", str(f)], text=True)
        lines = [x for x in syms.splitlines() if x.endswith(" PLGetModRegistration")]
        assert len(lines) == 1 and "GLOBAL DEFAULT" in lines[0] and " UND " not in lines[0], lines
        print(lines[0].strip())


def add(z: zipfile.ZipFile, path: str, data: bytes) -> None:
    info = zipfile.ZipInfo(path, date_time=(2026, 12, 22, 0, 0, 0))
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o100644 << 16
    z.writestr(info, data)


blob = native.read_bytes()
audit(blob)
sha = hashlib.sha256(blob).hexdigest()
for ext in ("levipack", "mcmod"):
    target = out / f"Lucent.{ext}"
    with zipfile.ZipFile(target, "w") as z:
        add(z, "manifest.json", json.dumps(manifest, indent=2).encode() + b"\n")
        add(z, name, blob)
        add(z, "config/config.json", b'{\n  "lookEnabled": true,\n  "exposureEnabled": true\n}\n')
        add(z, "config/config.schema.json", (root / "config.schema.json").read_bytes())
        for extra in ("LICENSE", "NOTICES.md"):
            p = root / extra
            if p.is_file():
                add(z, extra, p.read_bytes())
    with zipfile.ZipFile(target) as z:
        assert z.testzip() is None and len(z.namelist()) == len(set(z.namelist()))
        assert z.read("manifest.json") and z.read(name) == blob
    print(f"{target}: SHA256 {sha}")
print("ELF, manifest, archive and byte identity PASS")
