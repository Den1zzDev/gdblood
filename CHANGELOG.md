# Changelog

All notable changes to `gdblood` will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- **Thread-local caching & staged generic `ptrcall` (`gdblood_sys`):** Added `_Thread_local` `MethodBind*` cache (512 entries, epoch-invalidated) and interned `StringName` cache (64 entries), staged generic `ptrcall_begin`/`push_*`/`commit_*` with `_Thread_local` return buffers (`last_f32`, `last_utf8_*`), `Vector3`/`Color`/`String` `Variant` and signal emission helpers, extended callbacks (`property_can_revert`, `property_get_revert`, `to_string`, `reference`, `unreference`, `method_ptrcall`), method return class names, `add_arg_ex`, default arguments, `_Static_assert` ABI checks, and `is_single_precision()`.
- **Standalone C11 mock tests (`pkg/gdblood_sys/tests/dispatch_mock_test.c`):** Added ASan+UBSan mock harness validating init error paths, caching, `Variant` cleanup, staging overflow checks, abstract class registration, generic `ptrcall`, interned `StringName` comparison, and unaligned slot access.
- **Expanded codegen & CLI flags (`gdblood_codegen`):** Added `--check`, `--build-config`, `--classes`, `--no-global-constants`, and `--no-class-enums` flags; `verify_math_builtin_offsets` layout verification; global constants, class constants/enums, transitive `as_<parent>` upcasts, `as_gd`/`from_gd` bridges, `<Singleton>.singleton()` accessors, and staged emission for `vec2_0`, `vec3_0`, `color_0`, `string_0`, `string_name_0`, `void_string_name`, `void_string`, `void_color`, `void_obj`, `obj_0`, multi-arg, and static methods.
- **Expanded runtime (`gdblood`):** Added `take_last_utf8`, `read_raw_godot_string`, `read_raw_string_name`, `is_single_precision_abi`, `Variant` readers/writers for `str`, `StringName`, `Vector2`, `Vector3`, `Color`, and raw `Object*`, plus `begin_method_with_flags`, `set_method_return_class`, `add_method_arg_ex`, `add_method_default_*`, `register_property_with_usage`, and `emit_arg_{vector2,vector3,color,object_raw}`.
- **Verification script & CI checks:** Added `scripts/verify.sh`, callback typedef parity checking in `scripts/check_invariants.py`, and ASan+UBSan mock tests in `.github/workflows/ci.yml`.

### Changed
- `finish_method()` and `finish_signal()` now return `i32` `GDExtensionCallErrorType` status codes instead of ignoring overflow/truncation errors.
- `class_registry.blood` and `hello_gdblood` now use generated `gdblood.METHOD_FLAG_*` and `gdblood.PROPERTY_*` constants; removed duplicated constants from `gdblood_sys/gdextension_types.blood`.
- `gdblood_sys_deref_*` and `gdblood_sys_write_*` now use alignment-safe `memcpy`.
- `gdblood_hello_on_init` checks `is_single_precision_abi()`, `gdblood_hello_create_instance` guards against `NULL` `owner`/`state_raw`, and `main_verifier.gd` verifies unknown property reads and waits for `queue_free()` teardown.

### Fixed
- Fixed codegen silently dropping `vec2_0`, `vec3_0`, `string_name_0`, `string_0`, and `void_string_name` `ptrcall` shapes.
- Fixed uncommitted `emit_signal_begin` leaking live `Variant`s, non-thread-local staging races, silent arg/name truncation, incomplete NULL checks in `gdblood_sys_init`, and `create_instance_func` being set on abstract/virtual classes.
- Removed unused `type_name` binding in `emit_global_enums` and duplicate `godot_builtin_field_type` in `blood_identifier.blood`.

## [0.1.0] - 2026-12-23

### Added
- **Godot 4.8 API dumps (`third_party/godot/4.8-stable/`):** Added unmodified `extension_api.json`, `gdextension_interface.h`, and `gdextension_interface.json` from `4.8.stable.official.6b1d9928d`.
- **`gdblood_sys` package:** Added a minimal C11 dispatch layer over `GDExtensionClassCreationInfo6`, `extern service GdExtensionDispatch`, ABI discriminants (`VariantType`, `InitializationLevel`, `CallErrorType`), staged registration/signal-emission APIs, and alignment-safe slot accessors for Godot-allocated instance buffers.
- **`gdblood_codegen` package:** Added a Blood CLI using `std.json.Cursor` that parses all 10 top-level sections of `extension_api.json` (1,069 classes, 38 builtins, 22 global enums, 42 singletons, 114 utility functions) and emits allowlisted global enums, `@repr(C)` math structs, and typed class method bindings.
- **`gdblood` package:** Added `Gd<T>`, `InstanceSlotTable<T>`, `Variant` readers/writers, `ClassRegistration` helpers, Godot logging wrappers, and generated bindings for Godot 4.8 (`Object`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Engine`, core math builtins, and core global enums).
- **`examples/hello_gdblood` demo:** Added a runnable Godot 4.8 GDExtension registering `HelloSpinner` (`Node2D`) with `_ready`, `_process` (using generated `Node2D.set_rotation`), exported property `spin_speed`, callable method `spin_burst(multiplier)`, signal `burst_triggered`, and a headless verification script (`main_verifier.gd`).
- **Open-source repository structure and docs:** Added `LICENSE`, `NOTICE`, `THIRD_PARTY_LICENSES.md`, `CODE_OF_CONDUCT.md`, `CONTRIBUTING.md`, `SECURITY.md`, `AGENTS.md`, `docs/ARCHITECTURE.md`, `docs/CODEGEN.md`, `.editorconfig`, `scripts/check_invariants.py`, and `.github/` templates and CI workflow.
