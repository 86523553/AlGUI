"""Build an unsigned Android APK with the installed SDK and JDK. No Gradle."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
ACTIVITY = "org.alongscode.algui.demo.MainActivity"


def newest(parent, pattern):
    candidates = [p for p in parent.glob(pattern) if p.is_dir()]
    if not candidates:
        raise SystemExit(f"Missing Android SDK component in {parent}")
    return max(candidates, key=lambda p: tuple(map(int, re.findall(r"\d+", p.name))))


def native_abi(library):
    with library.open("rb") as lib:
        elf = lib.read(20)
    abi = {183: "arm64-v8a", 62: "x86_64"}.get(int.from_bytes(elf[18:20], "little"))
    if elf[:6] != b"\x7fELF\x02\x01" or elf[16:18] != b"\x03\x00" or not abi:
        raise SystemExit("Expected an arm64-v8a or x86_64 shared object")
    return abi


def add_notices(apk):
    notices = ROOT / "third_party/NOTICES.md"
    links = re.findall(r"\]\(([^)]+)\)", notices.read_text(encoding="utf-8"))
    files = {ROOT / "LICENSE", notices}
    for link in links:
        if ":" not in link:
            path = (notices.parent / link).resolve()
            path.relative_to(notices.parent)
            files.add(path)
    for path in sorted(files):
        apk.write(path, "assets/" + path.relative_to(ROOT).as_posix(), zipfile.ZIP_DEFLATED)


def build(args, tmp):
    abi = native_abi(args.lib) if args.lib else None
    platform = newest(args.sdk / "platforms", "android-[0-9]*") / "android.jar"
    tools = newest(args.sdk / "build-tools", "[0-9]*")
    aapt = tools / "aapt2"
    align = tools / "zipalign"
    java_bin = Path(os.environ["JAVA_HOME"]) / "bin" if os.getenv("JAVA_HOME") else Path()
    classes, dex = tmp / "classes", tmp / "dex"
    classes.mkdir()
    dex.mkdir()

    subprocess.check_call([java_bin / "javac", "--release", "8", "-encoding", "UTF-8",
                           "-classpath", platform, "-d", classes, "-h", tmp,
                           HERE / "MainActivity.java"])
    header = next(tmp.glob("*MainActivity.h")).read_text(encoding="utf-8")
    native = (HERE / "android_host.cpp").read_text(encoding="utf-8")
    for symbol in re.findall(r"Java_\w+", header):
        if symbol not in native:
            raise SystemExit(f"Missing JNI function {symbol}")

    subprocess.check_call([java_bin / "java", "-cp", tools / "lib/d8.jar",
                           "com.android.tools.r8.D8", "--release", "--min-api", "28",
                           "--lib", platform, "--output", dex, *sorted(classes.rglob("*.class"))])
    raw, aligned = tmp / "raw.apk", tmp / "aligned.apk"
    manifest = HERE / "AndroidManifest.xml"
    if args.motion:
        # Install alongside the palette while keeping Java and JNI names unchanged.
        android = "http://schemas.android.com/apk/res/android"
        ET.register_namespace("android", android)
        tree = ET.parse(manifest)
        tree.getroot().set("package", "org.alongscode.algui.motion")
        app = tree.find("application")
        app.set(f"{{{android}}}label", "AlGUI 动效")
        app.find("activity").set(f"{{{android}}}name", ACTIVITY)
        manifest = tmp / "AndroidManifest.xml"
        tree.write(manifest, encoding="utf-8", xml_declaration=True)
    subprocess.check_call([aapt, "link", "-I", platform, "--manifest", manifest, "-o", raw])
    with zipfile.ZipFile(raw, "a") as apk:
        apk.write(dex / "classes.dex", "classes.dex", zipfile.ZIP_DEFLATED)
        add_notices(apk)
        if args.lib:
            apk.write(args.lib, f"lib/{abi}/libalgui_demo.so", zipfile.ZIP_STORED)

    subprocess.check_call([align, "-P", "16", "4", raw, aligned])
    subprocess.check_call([align, "-c", "-P", "16", "4", aligned])
    badging = subprocess.check_output([aapt, "dump", "badging", aligned], encoding="utf-8")
    for line in badging.splitlines():
        if line.startswith(("package:", "application:", "launchable-activity:", "native-code:", "sdkVersion:")):
            print(line)
    if f"launchable-activity: name='{ACTIVITY}'" not in badging:
        raise SystemExit("Missing launcher Activity")
    print(f"{platform.parent.name}, build-tools {tools.name}, {(dex / 'classes.dex').stat().st_size} bytes DEX")
    if args.lib:
        name = "algui-motion" if args.motion else "algui"
        output = args.output or Path(f"build/{name}-{abi}-unsigned.apk")
        output.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(aligned, output)
        print(f"Unsigned APK: {output}")


def main():
    fallback = Path(os.getenv("LOCALAPPDATA", Path.home())) / "Android/Sdk"
    sdk = os.getenv("ANDROID_HOME") or os.getenv("ANDROID_SDK_ROOT") or fallback
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=sdk, help="Android SDK directory")
    parser.add_argument("--motion", action="store_true", help="Package the motion gallery under its own app ID")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--check-java", action="store_true", help="Check Java, DEX and manifest only")
    group.add_argument("--lib", type=Path, help="CMake's libalgui_demo.so")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.output and args.output.suffix.lower() != ".apk":
        parser.error("--output must be an APK path")
    with tempfile.TemporaryDirectory(prefix="algui-android-") as directory:
        build(args, Path(directory))


if __name__ == "__main__":
    main()
