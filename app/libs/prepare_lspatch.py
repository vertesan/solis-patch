"""Split official LSPatch payloads for Android's class/resource/asset pipelines.

No payload bytes are modified. Resources keep their exact APK/classloader names.
Run from any directory with Python 3; only stdlib is required.
"""
from pathlib import Path
import hashlib
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parent
URL = "https://github.com/JingMatrix/LSPatch/releases/download/v1.2/lspatch-v1.2-487-release.jar"
SHA256 = "d238fdc414d121b7fa454d8b4ccf420df3a8c97d563761861ff92bd9c5da2165"
SOURCE = ROOT.parent / "build/vendor-downloads/lspatch-v1.2-487-original.jar"
DEST = ROOT / "lspatch-v1.2-487-android.jar"
RESOURCE_ROOT = ROOT / "lspatch-resources"
ASSET_ROOT = ROOT / "lspatch-assets"
DEX_PAYLOADS = {"assets/lspatch/loader.dex", "assets/lspatch/metaloader.dex"}
NATIVE_PAYLOADS = {
    f"assets/lspatch/so/{abi}/liblspatch.so"
    for abi in ("arm64-v8a", "armeabi-v7a", "x86", "x86_64")
}
PAYLOADS = DEX_PAYLOADS | NATIVE_PAYLOADS


def payload_path(name):
    if name in DEX_PAYLOADS:
        return RESOURCE_ROOT / name
    # AGP's assets source set adds the 'assets/' prefix when packaging the APK.
    return ASSET_ROOT / name.removeprefix("assets/")


def main():
    SOURCE.parent.mkdir(parents=True, exist_ok=True)
    if not SOURCE.exists():
        with urllib.request.urlopen(URL, timeout=60) as response:
            data = response.read(32 * 1024 * 1024)
        if hashlib.sha256(data).hexdigest() != SHA256:
            raise RuntimeError("Official artifact digest mismatch")
        SOURCE.write_bytes(data)
    if hashlib.sha256(SOURCE.read_bytes()).hexdigest() != SHA256:
        raise RuntimeError("Cached official artifact digest mismatch")
    found = set()
    with zipfile.ZipFile(SOURCE) as source, zipfile.ZipFile(DEST, "w", compression=zipfile.ZIP_DEFLATED) as target:
        for info in source.infolist():
            data = source.read(info)
            if info.filename in PAYLOADS:
                out = payload_path(info.filename)
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(data)
                found.add(info.filename)
            else:
                target.writestr(info, data)
    if found != PAYLOADS:
        raise RuntimeError("Official artifact is missing expected loader payloads")
    print("Prepared", DEST.name, hashlib.sha256(DEST.read_bytes()).hexdigest())
    for name in sorted(found):
        print(name, hashlib.sha256(payload_path(name).read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
