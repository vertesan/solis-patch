# Pinned LSPatch engine

The source is the unmodified official release artifact:

- Project: https://github.com/JingMatrix/LSPatch
- Release: https://github.com/JingMatrix/LSPatch/releases/tag/v1.2
- Source artifact: https://github.com/JingMatrix/LSPatch/releases/download/v1.2/lspatch-v1.2-487-release.jar
- Downloaded: 2026-11-16
- Size: 12,106,851 bytes
- SHA-256: `d238fdc414d121b7fa454d8b4ccf420df3a8c97d563761861ff92bd9c5da2165`
- Project license: GPL-3.0; source and component notices are available in the
  upstream repository/tag and this artifact's license/Maven metadata entries.

R8 rejects mixed archives containing Java bytecode and payload DEX files even
when the DEX lives under assets. `prepare_lspatch.py` verifies the official hash,
then moves `assets/lspatch/{loader,metaloader}.dex` out of the class JAR into
`lspatch-resources/` with their exact original classloader paths. AGP also strips
`.so` entries from JAR Java resources, so all four native engine payloads are
placed under `lspatch-assets/lspatch/so/<abi>/liblspatch.so` and packaged through
the Android assets source set. Their final APK paths are unchanged. All other
entry content is preserved. No class bytecode is changed or duplicate-class
removal performed.

- Android class JAR: `lspatch-v1.2-487-android.jar`
- SHA-256: `4b330432a6f50a4f4a3b167b8b7339752401b6af219a1a8efd21859eafd8c49f`
- `loader.dex` SHA-256: `16f544f449bb75e3147886314a5c3f66b0ef7da53e1e07715efbcbd77bbb70ac`
- `metaloader.dex` SHA-256: `6af8e8c959a1837099ea10974f87bf7847648a3c9cef18a9362ff83a83aa0c54`
- ARM64 `liblspatch.so` SHA-256: `2cff54544c166523fae5ae8f522510a4f6bcf189a3d3b02d14087e8d572ffb97`
- ARMv7 `liblspatch.so` SHA-256: `b64081ebd118ccb2ff123a2d55477fac665a8bfa83f833e6007f1baa2c6e973c`
- x86 `liblspatch.so` SHA-256: `038f023cc83496a08c5a12cc2c009abd93f4456591b3fcf36c8cf8ab5329d651`
- x86_64 `liblspatch.so` SHA-256: `0ad971ee6ca57593911fc1a719f5898786edc8bcbdcaa1b91ccb2bb7c0551c18`

`tests/distribution/verify-vendor.py` checks every prepared entry against the
official source artifact and, optionally, verifies runtime payloads in a built APK.

The engine includes APK signing/ZIP tools, binary XML handling, Guava, Gson,
Bouncy Castle, Commons IO and JCommander. The app must preserve all loader/native
payload resources. The original artifact is cached under ignored
`app/build/vendor-downloads` and is re-downloaded/hash-verified by the script if
absent.

Solis Patch calls the public `ApkPatcher` / `PatchSpec` API. Its generated signing
identity is separate from the public demonstration keystore shipped in this JAR.
