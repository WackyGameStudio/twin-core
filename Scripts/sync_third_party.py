"""Download and install Twin Core's prebuilt third-party libraries.

gRPC 1.62.0 / Protobuf 25.1 / Abseil / RE2 prebuilt for Unreal Engine 5.7-5.8 on Windows,
taken from the TempoThirdParty project (Apache-2.0, https://github.com/tempo-sim/TempoThirdParty).
The archive is verified against the SHA-256 digest GitHub publishes for the release asset.

Usage (from any Python 3.10+):
    python Scripts/sync_third_party.py              # download, verify, install
    python Scripts/sync_third_party.py --archive F  # install from an already downloaded archive
    python Scripts/sync_third_party.py --force      # reinstall even if the marker matches
"""

from __future__ import annotations

import argparse
import hashlib
import shutil
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

RELEASE = "v0.18"
ASSET = f"TempoThirdParty-gRPC-Windows-{RELEASE}.tar.gz"
URL = f"https://github.com/tempo-sim/TempoThirdParty/releases/download/{RELEASE}/{ASSET}"
SHA256 = "966a39bd33912eb78a783ad1825f2792e7e3029107e87400b6bf6048ebc6d676"

CORE_ROOT = Path(__file__).resolve().parents[1]
MODULE_DIR = CORE_ROOT / "TwinBridge" / "Source" / "ThirdParty" / "TwinGrpc"
MARKER = MODULE_DIR / ".ttp_release"
PAYLOAD_DIRS = ("Binaries", "Includes", "Libraries")


def sha256_of(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def download(target: Path) -> None:
    print(f"Downloading {URL}")
    with urllib.request.urlopen(URL) as response, target.open("wb") as out:
        shutil.copyfileobj(response, out)


def install(archive: Path) -> None:
    actual = sha256_of(archive)
    if actual != SHA256:
        raise SystemExit(f"SHA-256 mismatch for {archive}: expected {SHA256}, got {actual}")
    print(f"SHA-256 verified: {actual}")

    with tempfile.TemporaryDirectory() as extract_root:
        with tarfile.open(archive, "r:gz") as tar:
            tar.extractall(extract_root, filter="data")
        source = Path(extract_root) / "gRPC"
        missing = [name for name in PAYLOAD_DIRS if not (source / name).is_dir()]
        if missing:
            raise SystemExit(f"Unexpected archive layout, missing: {missing}")

        MODULE_DIR.mkdir(parents=True, exist_ok=True)
        for name in PAYLOAD_DIRS:
            destination = MODULE_DIR / name
            if destination.exists():
                shutil.rmtree(destination)
            shutil.copytree(source / name, destination)

    MARKER.write_text(f"{RELEASE}\n{SHA256}\n", encoding="utf-8")
    print(f"Installed {ASSET} into {MODULE_DIR}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--archive", type=Path, help="use an already downloaded archive")
    parser.add_argument("--force", action="store_true", help="reinstall even if up to date")
    args = parser.parse_args()

    if not args.force and MARKER.exists() and MARKER.read_text(encoding="utf-8").startswith(RELEASE):
        print(f"Third-party libraries are up to date ({RELEASE}).")
        return 0

    if args.archive:
        install(args.archive)
        return 0

    with tempfile.TemporaryDirectory() as download_root:
        archive = Path(download_root) / ASSET
        download(archive)
        install(archive)
    return 0


if __name__ == "__main__":
    sys.exit(main())
