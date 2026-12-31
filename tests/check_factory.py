"""Run python tests/check_factory.py [release.zip] to check the development collection."""
from pathlib import Path
import argparse
import hashlib
import json
import zipfile

factory = Path(__file__).resolve().parents[1] / "assets/starter_pack/Factory"
# Local reference fingerprints identify the selected models. No redistribution granted.
amalgam = {
    "FNDR BFSR VB Edge WRM2 CAB FREE.nam": "3c308e31061740c915264f13e8fd23b0a106d11c81ffe0ed367946058aecbb08",
    "MES DRECF RD Gain2 BAL O808 CAB.nam": "82e3eaf16c93be5ee11f07f9e50726101bb759f89eb0dfdca2f28d34506d65e5",
    "MRSH JT100 I Crunch BAL3 CAB2.nam": "fc889f00fd3bc0554c80fa3f53cad77812ae05fc9ab2cca07eb28804ecc875d2",
    "MRSH SJUB LD Drive2 BAL CAB.nam": "4c62903cc68ad238299bb5d17ebe8dd405638bfc4baafff489cbbf88df94df5f",
    "MTCH HD30 II Edge FAT CAB.nam": "ec50d11f3e5d3eb80d8f7b2cc2fa58f34135b06c7c9c00bc896dcd0264de1fad"
}

def check(name, data):
    models = [slot["a"] for slot in json.loads(data)["slots"] if slot["type"] == "nam"]
    if not models or any(uri not in {"factory://" + f for f in amalgam} for uri in models):
        raise ValueError(f"{name}: unexpected factory capture {models}")
    return models

rigs = sorted(factory.glob("*.rigx"))
manifest = factory / "Factory.rigassets"
catalog = json.loads(manifest.read_bytes())
entries = catalog["assets"]
paths = {entry["path"]: entry for entry in entries}
expected = {rig.name for rig in rigs} | {"NAM/" + name for name in amalgam}
if (catalog.get("version") != 1 or len(entries) != len(paths) or set(paths) != expected
        or len({row["id"].casefold() for row in entries}) != len(entries)):
    raise ValueError("Factory manifest has missing, duplicated or unrecognized entries")
for rig in rigs:
    row = paths[rig.name]
    fingerprint = hashlib.sha256(rig.read_bytes().replace(b"\r\n", b"\n")).hexdigest()
    if (row["kind"], row["distribution"], row["sha256"]) != ("rig", "included", fingerprint):
        raise ValueError(f"Stale or invalid manifest entry for {rig.name}")
for name, digest in amalgam.items():
    row = paths["NAM/" + name]
    if (row["creator"] != "Amalgam Audio" or not row["source"].startswith("https://www.tone3000.com/tones/")
            or row["kind"] != "nam" or row["distribution"] != "local-only" or row["sha256"] != digest):
        raise ValueError(f"Capture metadata or distribution status mismatch for {name}")
used = {uri for rig in rigs for uri in check(rig.name, rig.read_bytes())}
if used != {"factory://" + f for f in amalgam}:
    raise ValueError("The factory set does not cover the selected models")
for name, digest in amalgam.items():
    model = factory / "NAM" / name
    if not model.exists():
        print("Missing locally:", name)
    elif hashlib.sha256(model.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Model differs from the approved local selection: {name}")
print(f"{len(rigs)} rigs reference {len(used)} Amalgam Audio models")
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("archives", nargs="*")
parser.add_argument("--legacy", action="store_true", help="Allow pre-catalog preview ZIPs without a manifest")
args = parser.parse_args()
for archive in args.archives:
    with zipfile.ZipFile(archive) as z:
        for entry in z.infolist():
            path = "/" + entry.filename.replace(chr(92), "/").lower()
            if not entry.is_dir() and (path.endswith((".nam", ".wav", ".aidax")) or "/factory/nam/" in path):
                raise ValueError(f"Uncleared asset in {archive}: {entry.filename}")
        for folder in ("Standalone/assets/", "VST3/RigX.vst3/Contents/Resources/assets/"):
            for rig in rigs + ([] if args.legacy else [manifest]):
                suffix = folder + "starter_pack/Factory/" + rig.name
                matches = [n for n in z.namelist() if n == suffix or n.endswith("/" + suffix)]
                if len(matches) != 1 or z.read(matches[0]).replace(b"\r\n", b"\n") != rig.read_bytes().replace(b"\r\n", b"\n"):
                    raise ValueError(f"Missing, duplicated or stale rig: {suffix}")
        print("Verified factory presets and excluded capture files:", archive)
