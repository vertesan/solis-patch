"""Check the prepared LSPatch bundle and optionally a packaged module APK."""
from pathlib import Path
import hashlib
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[2]
LIBS = ROOT / "app/libs"
ORIGINAL = ROOT / "app/build/vendor-downloads/lspatch-v1.2-487-original.jar"
SOURCE_SHA = "d238fdc414d121b7fa454d8b4ccf420df3a8c97d563761861ff92bd9c5da2165"
PREPARED_SHA = "4b330432a6f50a4f4a3b167b8b7339752401b6af219a1a8efd21859eafd8c49f"
DEX = {"assets/lspatch/loader.dex", "assets/lspatch/metaloader.dex"}
NATIVE = {f"assets/lspatch/so/{abi}/liblspatch.so" for abi in ("arm64-v8a", "armeabi-v7a", "x86", "x86_64")}


def main():
    if not ORIGINAL.is_file():
        raise SystemExit("Run app/libs/prepare_lspatch.py first to restore the verified original cache")
    assert hashlib.sha256(ORIGINAL.read_bytes()).hexdigest() == SOURCE_SHA, "Original digest differs"
    prepared = LIBS / "lspatch-v1.2-487-android.jar"
    assert hashlib.sha256(prepared.read_bytes()).hexdigest() == PREPARED_SHA, "Prepared digest differs"
    with zipfile.ZipFile(ORIGINAL) as source, zipfile.ZipFile(prepared) as classes:
        expected_names = set(source.namelist()) - DEX - NATIVE
        assert set(classes.namelist()) == expected_names, "Prepared archive entry set differs"
        for name in source.namelist():
            if name in DEX:
                content = (LIBS / "lspatch-resources" / name).read_bytes()
            elif name in NATIVE:
                content = (LIBS / "lspatch-assets" / name.removeprefix("assets/")).read_bytes()
            else:
                content = classes.read(name)
            assert content == source.read(name), f"Changed entry: {name}"
        print("PASS: all original entry contents preserved across class JAR, DEX resources and native assets")
        for argument in sys.argv[1:]:
            with zipfile.ZipFile(argument) as apk:
                for name in DEX | NATIVE | {"assets/public.xml"}:
                    assert apk.read(name) == source.read(name), f"Missing/changed APK payload: {name}"
            print(f"PASS: complete pinned engine payloads in {Path(argument).name}")


if __name__ == "__main__":
    main()
