"""Fetch a pinned m153 CPU Skia SDK for a single Android or iOS target."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile


DIGESTS = {
    "aarch64-linux-android": "cc3190d818a6294f1fb5433021162d4f149dae61bd13dfffb1a85f4dba16a965",
    "x86_64-linux-android": "ef6e642bae73e7d0b8ffac8abf2cfd4aef51b763eed8a4d854854a0542e0b2ad",
    "aarch64-apple-ios": "53d31e2de9f394b45920114776b17b13548d84aec4b738d1ccd0d3727f0a4ca7",
    "aarch64-apple-ios-sim": "dedf1def3fee2b00edb1047c567c2e8369e8d2f58a2d63b8b97d95676b06929d",
}
FILES = ("LICENSE_SKIA", "libskia.a", "libskparagraph.a", "libskshaper.a",
         "libskunicode_core.a", "libskunicode_icu.a")


def install(target, archive, output):
    if hashlib.sha256(archive.read_bytes()).hexdigest() != DIGESTS[target]:
        raise SystemExit(f"Skia SHA-256 mismatch for {target}")
    output.mkdir(parents=True, exist_ok=True)
    marker = output / ".skia-target"
    if marker.exists() and marker.read_text().strip() != target:
        raise SystemExit(f"Use a different output directory for {target}")
    with tarfile.open(archive, "r:gz") as package:
        for name in FILES:
            member = package.getmember(f"skia-binaries/{name}")
            if not member.isfile():
                raise SystemExit(f"Invalid archive entry: {name}")
            with package.extractfile(member) as src, (output / name).open("wb") as dst:
                shutil.copyfileobj(src, dst)
    marker.write_text(target + "\n")
    print(f"-DALGUI_SKIA_LIB_DIR={output.resolve()}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=DIGESTS)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    name = f"skia-binaries-b7f043e0b1e2a850e702-{args.target}-jpegd-jpege-pdf-textlayout.tar.gz"
    url = f"https://github.com/rust-skia/skia-binaries/releases/download/0.153.3/{name}"
    with tempfile.TemporaryDirectory() as tmp:
        archive = Path(tmp) / name
        subprocess.run(["curl", "--fail", "--location", "--retry", "3", "--output", archive, url],
                       check=True)
        install(args.target, archive, args.output)


if __name__ == "__main__":
    main()
