# Agent and contributor guide

`gdblood` is an experimental proof-of-concept binding connecting Blood (`0.0.22` and later) to Godot `4.8` via GDExtension. Read this map and the rules below before editing the repository.

## Repository map

- `workspace.blood`: Blood workspace listing `pkg/gdblood_sys`, `pkg/gdblood_codegen`, `pkg/gdblood`, and `examples/hello_gdblood`.
- `assets/gdblood.svg`: Official `gdblood` mascot artwork created by Elül (Eylül) (`CC BY-NC-ND 4.0`, see `assets/LICENSE.md`). Kept byte-identical to `examples/hello_gdblood/godot_project/icon.svg`.
- `pkg/gdblood_sys/`: C11 dispatch shim (`gdextension_dispatch.h` and `gdextension_dispatch.c`, including alignment-safe memory/slot accessors), vendored `godot_headers/gdextension_interface.h`, `extern service GdExtensionDispatch`, Godot Application Binary Interface (ABI) enum and struct mirrors (`gdextension_abi.blood`), and mock tests under `tests/dispatch_mock_test.c`.
- `pkg/gdblood_codegen/`: Blood-native `extension_api.json` parser covering all 10 top-level schema sections, O(1) indexes, allowlisted binding emitter (6 files), and C11 callback forwarder emitter (`callback_forwarder_emitter.blood`).
- `pkg/gdblood/`: Runtime wrappers (`Gd<T>`, `linear struct GdRef<T>`, `GdString`, `GdVariant`, `GdArray`, `GdDictionary`, `GdPackedArray`, `Rid`, O(1) generational `InstanceSlotTable<T>`, `Variant` and math byte codecs, class registration, logging) and 6 generated files under `pkg/gdblood/generated/`.
- `examples/hello_gdblood/`: Reloadable Godot `4.8` GDExtension defining `HelloSpinner` (`Node2D`) with generated `hello_callbacks.c` and headless verifier `godot_project/main_verifier.gd`.
- `third_party/godot/4.8-stable/`: Unmodified dumps from Godot `4.8.stable.official.6b1d9928d`.
- `blood-lint.json`: Project lint allowlist for generated Godot signatures with multiple `bool` flags and constructor-pattern names.
- `scripts/check_invariants.py`: Invariant checker for required files, header parity, `std.Unsafe` bans, generated banners, callback `typedef` and `extern` parity, JSON schema sections, and tracked build outputs.
- `scripts/verify.sh`: 9-step local verification gate.
- `scripts/test_downstream.sh`: External workspace smoke test verifying downstream `gdblood` consumption.
- `docs/QUICKSTART.md`, `docs/ARCHITECTURE.md`, and `docs/CODEGEN.md`: Quickstart, architecture, and code generation references.

## Enforced rules

Follow these rules on every change:

1. Follow `blood guide style` and `blood guide naming`. Use specific file and function names rather than `utils`, `helpers`, `common`, or `misc`.
2. Never edit files in `pkg/gdblood/generated/` or `examples/hello_gdblood/hello_callbacks.c` by hand. Change `pkg/gdblood_codegen/` and re-run `blood run gdblood_codegen.main` (with `--emit-callbacks` for callback forwarders).
3. Keep `pkg/gdblood_sys/godot_headers/gdextension_interface.h` byte-identical to `third_party/godot/4.8-stable/gdextension_interface.h`.
4. Do not add `std.Unsafe` to `pkg/gdblood/` or `examples/`, even in comments, because `scripts/check_invariants.py` matches raw text. Slice strings directly as `let b: [u8] = s` instead of `std.bytes.of_str`, and type nullable C pointer returns in `extern service` as `Option<std.ffi.MutPtr<u8>>`.
5. Do not add `godot-cpp` or C++ sources.
6. Run `./scripts/verify.sh` before committing. It runs invariants, `-std=c11 -O2 -Wall -Wextra -Werror -fPIC` builds for `float_64`, `-DREAL_T_IS_DOUBLE`, forced pthread TLS fallback, and `hello_callbacks.c`, AddressSanitizer (ASan) and UndefinedBehaviorSanitizer (UBSan) mock tests, codegen and callback `--check` runs, `blood check && blood lint && blood test`, release and real `--dev` debug `cdylib` builds, external downstream consumption smoke tests, and headless Godot `4.8` verification when `GODOT` is set.
7. Keep GitHub (`github.com/Den1zzDev/gdblood`) as the primary remote and keep GitCafe (`git.cafe/den1zz/gdblood`) synced.
