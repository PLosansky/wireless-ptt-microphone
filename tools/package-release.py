"""Package only freshly built CI artifacts; never read connected devices."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import zipfile

version = os.environ["VERSION"]
if not re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+", version):
    raise SystemExit("Expected stable version vMAJOR.MINOR.PATCH")
targets = {
    "sender-esp32c3": "ESP32-C3",
    "sender-esp32s3": "ESP32-S3",
    "receiver-esp32s3": "ESP32-S3",
    "receiver-esp32s3-devkit": "ESP32-S3",
}
release = Path("release")
site = Path("site")
release.mkdir()
site.mkdir()
shutil.copyfile("web/index.html", site / "index.html")
for target, chip in targets.items():
    src = Path("artifacts") / ("funkptt-" + target)
    dst = site / "stable" / target
    dst.mkdir(parents=True)
    hashes = json.loads((src / "SHA256.json").read_text())
    for name, digest in hashes.items():
        assert Path(name).name == name
        assert hashlib.sha256((src / name).read_bytes()).hexdigest() == digest
    args = json.loads((src / "flasher_args.json").read_text())
    parts = []
    for offset, name in args["flash_files"].items():
        assert Path(name).name == name and name in hashes
        assert "nvs" not in name.lower()
        shutil.copyfile(src / name, dst / name)
        parts.append({"path": name, "offset": int(offset, 0)})
    for mode, entries in [("update", parts), ("factory", [{"path": "factory.bin", "offset": 0}])]:
        manifest = {"name": "FunkPTT " + target, "version": version,
                    "new_install_prompt_erase": False,
                    "builds": [{"chipFamily": chip, "parts": entries}]}
        (dst / (mode + ".json")).write_text(json.dumps(manifest, indent=2))
    shutil.copyfile(src / "factory.bin", dst / "factory.bin")
    shutil.copyfile(src / "factory.bin", release / (target + ".bin"))
    with zipfile.ZipFile(release / (target + "-update.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        for name in sorted(hashes):
            if name != "factory.bin":
                z.write(src / name, name)
    # Update ZIP has its own checksum in the release-wide list.
shutil.copyfile("artifacts/FunkPTT-Konfiguration/FunkPTT-Konfiguration.exe", release / "FunkPTT-Konfiguration.exe")
(site / "version.json").write_text(json.dumps({"stable": version, "development": None}))
(site / ".nojekyll").touch()
(release / "SHA256SUMS.txt").write_text("".join(
    hashlib.sha256(p.read_bytes()).hexdigest() + "  " + p.name + "\n"
    for p in sorted(release.iterdir()) if p.is_file()))
