"""Validate the Windows ZIP without running it, locally or in release staging."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import zipfile


ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r"project\(DirectPipe VERSION ([0-9.]+)",
                    (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")).group(1)
PACKAGE = f"DirectPipe-v{VERSION}-Windows.zip"
BINARIES = {
    "DirectPipe.exe",
    "DirectPipe Receiver.dll",
    "DirectPipe Receiver.vst3/Contents/x86_64-win/DirectPipe Receiver.vst3",
}
MODULE = "DirectPipe Receiver.vst3/Contents/Resources/moduleinfo.json"
PAYLOAD = BINARIES | {MODULE}


def require(condition, message):
    # This is a packaging gate even under python -O or PYTHONOPTIMIZE.
    if not condition:
        raise SystemExit(f"Windows package verification failed: {message}")


def check_archive(archive):
    digests = {}
    with zipfile.ZipFile(archive) as zipped:
        files = [item for item in zipped.infolist() if not item.is_dir()]
        require(sorted(item.filename for item in files) == sorted(PAYLOAD),
                "expected only the host, Receiver VST2, VST3 and module metadata, once each")
        for member in files:
            name = member.filename
            data = zipped.read(member)
            digests[name] = hashlib.sha256(data).hexdigest()
            if name == MODULE:
                # JUCE's SDK helper emits trailing commas. Normalize only for parsing.
                text = re.sub(r",(\s*[}\]])", r"\1", data.decode("utf-8"))
                require(json.loads(text).get("Version") == VERSION, "wrong VST3 module version")
                continue
            require(len(data) >= 64 and data[:2] == b"MZ", f"invalid DOS header in {name}")
            pe = struct.unpack_from("<I", data, 60)[0]
            require(pe + 6 <= len(data) and data[pe:pe + 4] == b"PE\0\0",
                    f"invalid PE header in {name}")
            require(struct.unpack_from("<H", data, pe + 4)[0] == 0x8664,
                    f"expected an AMD64 binary for {name}")
    return digests


def check_local_stage(base, digests):
    stage = base / "windows-stage"
    staged = {p.relative_to(stage).as_posix(): p for p in stage.rglob("*") if p.is_file()}
    require(set(staged) == PAYLOAD, "unexpected or missing file in windows-stage")
    for name, path in staged.items():
        require(hashlib.sha256(path.read_bytes()).hexdigest() == digests[name],
                f"archive differs from staged file {name}")
    identities = json.loads((base / "windows-identity.json").read_text(encoding="utf-8-sig"))
    names = [i["path"].replace("\\", "/") for i in identities]
    require(sorted(names) == sorted(BINARIES), "expected one identity for each Windows binary")
    for name, identity in zip(names, identities):
        require(identity["sha256"].lower() == digests[name], f"identity hash mismatch for {name}")
        require(identity["file_version"] == identity["product_version"] == VERSION,
                f"unexpected version for {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--release", action="store_true",
                        help="Check the final release directory before checksum generation, without writing a report")
    args = parser.parse_args()
    base = args.directory
    archive = base / PACKAGE
    if args.release:
        expected = {PACKAGE, f"DirectPipe-v{VERSION}-macOS.dmg", f"DirectPipe-v{VERSION}-Linux.tar.gz",
                    "com.directpipe.directpipe.streamDeckPlugin"}
        require({p.name for p in base.iterdir()} == expected, "unexpected or missing release asset")
        require(all((base / name).is_file() and (base / name).stat().st_size for name in expected),
                "empty or invalid release asset")
    else:
        require(not any(p.suffix.lower() == ".exe" for p in base.iterdir()),
                "unexpected standalone executable alongside the Windows ZIP")

    digests = check_archive(archive)
    package_hash = hashlib.sha256(archive.read_bytes()).hexdigest()
    if not args.release:
        check_local_stage(base, digests)
        result = {"zip_sha256": package_hash, "file_count": len(digests),
                  "pe_amd64": len(BINARIES), "payload_matches_staging": True,
                  "payload_sha256": digests, "public_release": False}
        (base / "windows-package-verification.json").write_text(
            json.dumps(result, indent=2), encoding="utf-8")
    print(f"PASS: {archive.name}, {len(BINARIES)} AMD64 binaries, {len(digests)} exact payload files")
    print("SHA256: " + package_hash)


if __name__ == "__main__":
    main()
