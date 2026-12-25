# Changelog

All notable changes to `gdblood` are documented in this file.

## [0.1.0] - 2026-12-25

First official experimental pre-1.0 release targeting **Godot `4.8.stable`** and **Blood `0.0.22`+**.

### Added
- **Pure-Blood math & utilities**: 167 `@inline` builtin math methods (`Vector2`, `Rect2`, `Vector3`, `Transform2D`, `Quaternion`, `Color`) and 68 of 102 `GodotUtility` functions execute in pure Blood with zero C-ABI crossings.
- **SIMD-assisted codegen**: `gdblood_codegen` parses all 10 `extension_api.json` sections using an AVX2 `u8x32` span scanner, emits 6 typed binding files, and generates C11 callback forwarders via `--emit-callbacks`.
- **Return-value virtuals & `virtual_call_with_data`**: `--virtuals name:ret` forwards return-value pointers, and `--virtual-with-data` wires `get_virtual_call_data` / `call_virtual_with_data`.
- **Foreign-thread entry & trap reporting**: Generated C11 forwarders register foreign Godot worker threads once via `blood_thread_enter()` and report Blood traps to Godot's error console via `blood_cdylib_last_trap()` -> `gdblood_sys_report_trap()`.
- **Expanded linear runtime wrappers**: Added `GdStringName`, `GdNodePath`, `GdCallable`, `GdSignal`, typed `GdVariant` getters/inspection (`get_type`, `as_bool`, `as_i64`, `as_f64`, `as_str`, `as_rid`, `as_object_raw`, `hash`, `booleanize`, `stringify`, `duplicate`, `evaluate`), extended `GdArray`/`GdDictionary`/`GdPackedArray` operations (`push_bool`, `pop_back`, `set_variant_raw`, `set_typed`, `has_str`, `erase_str`, `keys`, `values`, `set_str_f64`, `set_str_bool`, `set_str_variant_raw`, `is_empty`, `resize`, `elem_size`, `copy_out_all_bytes`), and simple `Gd.set_instance_binding`/`get_instance_binding`/`free_instance_binding` wrappers.
- **`double_64` math codecs**: Added `pkg/gdblood/variant_double64.blood` with exact `f64` layout structs and little-endian codecs matching Godot's `-DREAL_T_IS_DOUBLE` ABI sizes.
- **Cross-platform TLS cleanup & portability**: Added POSIX `pthread` and Win32 FLS fallbacks alongside C11 `<threads.h>` `tss_create`, plus `GDBLOOD_THREAD_LOCAL` and MSVC guards in `gdextension_dispatch.h`.
- **Verification & release tooling**: Added real `--dev` debug `.so` builds, expanded live Godot `4.8` verifier checks (dynamic `get_property_list`, `validate_property`, `GdCallable`/`GdSignal`, `InstanceSlotTable`, instance bindings, TLS mode), `scripts/test_downstream.sh`, `benchmarks/run_bench.sh`, `docs/QUICKSTART.md`, headless Godot `4.8` CI job, and tagged release workflow.

### Known limitations
- Tested platform: Linux `x86_64` only (macOS, Windows `x86_64`, and Linux `arm64` remain experimental and untested in CI).
- Blood `0.0.22` FFI limits require a generated C11 callback forwarder per extension (tracking upstream [`anomalyco/blood#347`](https://github.com/anomalyco/blood/issues/347)).
- Code generation defaults to 13 common classes (`--all-classes` emits all 1,069 classes into a single large file).

### Licensing
- Source code and documentation: [MIT License](LICENSE).
- Mascot artwork (`assets/gdblood.svg` and verbatim copy `examples/hello_gdblood/godot_project/icon.svg`): Copyright (c) 2026 Elül (Eylül), [`CC BY-NC-ND 4.0`](assets/LICENSE.md).
- Third-party Godot Engine headers and API dumps: MIT License (see [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md)).
