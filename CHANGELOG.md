# Changelog

All notable changes to `gdblood` are documented in this file.

## [0.1.1] - 2026-12-27

Patch release updating the toolchain to **Blood `0.0.25`**, shipping the `gdblood_cli.py` scaffolder/builder and cross-OS C11 CI portability fixes landed since `v0.1.0`, fixing pure-Blood math and benchmark bugs, and tightening runtime tests.

### Changed
- **Blood `0.0.25`**: Raised the workspace toolchain pin, CI/release download archive and SHA-256, `scripts/test_downstream.sh`, `scripts/gdblood_cli.py`, and active docs/comments to Blood `0.0.25`.
- **Idiomatic Blood & deduplication**: Unified 7 duplicated stack/heap UTF-8 readers into `read_utf8_with` (stack closure), replaced hand-rolled rounding/lerp with `std.f64.round`/`std.f32.round`/`std.f64.lerp` (also emitted directly by `gdblood_codegen`), made `color_to_html` zero-alloc using a stack buffer (`@budget(max_heap_allocs: 0)`), unified `to_upper_snake_case`/`to_lower_snake_case` into `format_snake_case`, reused `gdblood_construct_string_arg` inside `gdblood_emit_signal_fast_call`, extracted `execute_spin_burst`, and applied `blood rewrite --pass bare-match-variant` in `gd_handle.blood`.
- **CLI & portability (since `v0.1.0`)**: Added `scripts/gdblood_cli.py` multi-platform scaffolder/builder/verifier, `--minimal` callback forwarder mode, `.godot/extension_list.cfg` pre-seeding, hardened C11/pthread/Win32 TLS fallbacks, and macOS/Windows C11 dispatch CI matrix checks.

### Fixed
- Fixed double-negative bug in `vec2_bounce` and `vec3_bounce` (now returns `v - 2 * dot(v, n) * n = -reflect`, matching Godot).
- Fixed rounding inaccuracy for `0.49999999999999994` / `0.49999997f32` via `std.f64.round` / `std.f32.round`.
- Fixed `benchmarks/run_bench.sh` (undefined Python `i`, unsupported Godot stdin `-s -`, and passing `Node2D` scene script `main_verifier.gd` to `--script`).
- Guarded `GdPackedArray.copy_out_all_bytes` against `u64` multiplication overflow, added missing `arg_count > 1` check to `METHOD_SET_TARGET_NODE`, and corrected stale `print_error` line numbers in `class_registry.blood` and `extension_entry.blood`.
- Expanded tests in `pkg/gdblood/gdblood_tests.blood` to cover all 11 `double_64` codecs, bounce/round/lerp regressions, zero-alloc `color_to_html`, and `read_utf8_with` boundary clamping.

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
