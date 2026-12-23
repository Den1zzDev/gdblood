# Agent and Contributor Guide

`gdblood` is a highly experimental proof-of-concept binding connecting the Blood
language (`0.0.19`+) to Godot `4.8` via GDExtension.

## Repository map

- `workspace.blood` — Blood workspace listing `pkg/gdblood_sys`,
  `pkg/gdblood_codegen`, `pkg/gdblood`, and `examples/hello_gdblood`.
- `pkg/gdblood_sys/` — C11 dispatch shim (`gdextension_dispatch.{h,c}`),
  vendored `godot_headers/gdextension_interface.h`, `extern service GdExtensionDispatch`,
  Godot ABI enum/struct declarations, and standalone mock tests under `tests/`.
- `pkg/gdblood_codegen/` — Blood-native `extension_api.json` parser covering all
  10 top-level schema sections, O(1) indexes, allowlisted binding emitter
  (6 files), and C11 callback forwarder emitter (`callback_forwarder_emitter.blood`).
- `pkg/gdblood/` — Runtime wrappers (`Gd<T>`, `linear struct GdRef<T>`,
  `GdString`/`GdVariant`/`GdArray`/`GdDictionary`/`GdPackedArray` in
  `godot_containers.blood`, O(1) generational `InstanceSlotTable<T>`,
  `Variant` and math byte codecs, `ClassRegistration`, logging) and 6
  generated files under `pkg/gdblood/generated/`.
- `examples/hello_gdblood/` — Runnable, reloadable Godot 4.8 GDExtension
  defining `HelloSpinner` (`Node2D`) with generated `hello_callbacks.c` and
  headless verifier `godot_project/main_verifier.gd`.
- `third_party/godot/4.8-stable/` — Unmodified dumps from Godot
  `4.8.stable.official.6b1d9928d`.
- `scripts/check_invariants.py` — Automated repository invariant checker
  (generated banners, `std.Unsafe` ban, callback `typedef` and `extern` parity).
- `scripts/verify.sh` — Full 8-step local verification gate script.
- `docs/ARCHITECTURE.md` and `docs/CODEGEN.md` — Technical design notes.

## Rules

1. Follow `blood guide style` and `blood guide naming`; use specific file and
   function names (no `utils`, `helpers`, `common`, or `misc`).
2. Never edit files in `pkg/gdblood/generated/` or generated
   `examples/hello_gdblood/hello_callbacks.c` by hand. Change
   `pkg/gdblood_codegen/` and re-run `blood run gdblood_codegen.main` (and
   `--emit-callbacks` for callback forwarders).
3. Keep `pkg/gdblood_sys/godot_headers/gdextension_interface.h` byte-identical
   to `third_party/godot/4.8-stable/gdextension_interface.h`.
4. Do not add `std.Unsafe` to `pkg/gdblood/` or `examples/` (not even in
   comments, as `scripts/check_invariants.py` matches text). Prefer zero-copy
   `let b: [u8] = s` over `std.bytes.of_str`, and use
   `Option<std.ffi.MutPtr<u8>>` for nullable C pointer returns in `extern service`.
5. Do not add `godot-cpp` or C++ sources.
6. Run the full 8-step verification gate before committing (`./scripts/verify.sh`):
   - `python3 scripts/check_invariants.py`
   - `clang -std=c11 -O2 -Wall -Wextra -Werror -fPIC` for `float_64`,
     `-DREAL_T_IS_DOUBLE`, and `examples/hello_gdblood/hello_callbacks.c`
   - ASan/UBSan `dispatch_mock_test.c` run
   - `blood run gdblood_codegen.main -- --check third_party/godot/4.8-stable/extension_api.json pkg/gdblood/generated`
   - `blood run gdblood_codegen.main -- --check --emit-callbacks examples/hello_gdblood/hello_callbacks.c --prefix gdblood_hello --virtuals _ready,_process`
   - `blood check && blood lint && blood test`
   - `blood build hello_gdblood --release --opt 3 --lto thin --emit cdylib -o examples/hello_gdblood/godot_project/bin/libhello_gdblood.so`
   - Godot 4.8 headless import & scene run (when Godot 4.8 is installed).
7. Keep GitCafe (`origin`, `git.cafe`) as the primary remote and GitHub
   (`github`, `github.com/Den1zzDev/gdblood`) as the mirror.
