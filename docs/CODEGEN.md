# Code generation reference

`gdblood_codegen` is a Blood command-line tool that reads Godot's `extension_api.json` and writes typed Blood bindings into `pkg/gdblood/generated/`. It can also write an extension's C11 callback forwarder with `--emit-callbacks`.

## Parsed `extension_api.json` sections

`pkg/gdblood_codegen/extension_api_parser.blood` uses zero-copy `std.json.Cursor` (RFC 8259 streaming JavaScript Object Notation (JSON) parser) to read all 10 top-level sections of Godot `4.8`'s `extension_api.json`. For default allowlisted builds, `pkg/gdblood_codegen/fast_json_scanner.blood` uses 32-byte SIMD (`std.simd.u8x32`) to skip non-allowlisted `classes` and `builtin_classes` entries with zero AST allocations before passing selected spans to `std.json.Cursor` (`9.68 ms` wall time vs `37.82 ms` baseline, **3.91x faster**).

1. `header`
2. `builtin_class_sizes`
3. `builtin_class_member_offsets`
4. `global_constants` (11 constants)
5. `global_enums` (22 enums)
6. `utility_functions` (114 functions)
7. `builtin_classes` (38 types)
8. `classes` (1,069 classes)
9. `singletons` (42 singletons)
10. `native_structures` (14 structures)

## Default allowlist configuration

`pkg/gdblood_codegen/allowlist_config.blood` defines `AllowlistConfig.default_v1()`. The emitter builds `AllowlistIndex` sets and pairs them with `ExtensionApiIndex` for O(1) lookup across the full Godot API.

- `build_configuration`: `"float_64"` (also accepts `"double_64"`)
- `emit_all_global_enums`: `true` (emits all 22 global enums; `global_enums` acts as the fallback list when `false`)
- `math_builtins`: all 16 math and layout structs (`Vector2`, `Vector2i`, `Rect2`, `Rect2i`, `Vector3`, `Vector3i`, `Transform2D`, `Vector4`, `Vector4i`, `Plane`, `Quaternion`, `AABB`, `Basis`, `Transform3D`, `Projection`, `Color`)
- `builtin_method_types`: `Vector2`, `Vector3`, `Rect2`, `Transform2D`, `Quaternion`, `Color`
- `engine_classes`: `Object`, `RefCounted`, `Resource`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Control`, `Sprite2D`, `Viewport`, `SceneTree`, `Engine` (parent closure adds `MainLoop` for 13 emitted classes)
- Boolean emit flags: `emit_global_constants`, `emit_class_enums`, `emit_class_signals`, `emit_class_properties`, `emit_vararg_methods`, `emit_utility_functions`, `emit_builtin_methods`, `emit_native_structures`, and `close_class_parents` all default to `true`

## CLI flags

Invoke the generator with `blood run gdblood_codegen.main --` followed by any combination of flags and optional positional paths (`extension_api.json` and `output_dir`).

```sh
blood run gdblood_codegen.main -- \
  [--check] [--all-classes] [--build-config float_64] \
  [--classes Node2D,Sprite2D] [--no-parent-closure] \
  [--no-global-constants] [--no-class-enums] [--no-utilities] \
  [--no-builtins] [--no-native-structures] \
  [--emit-callbacks path/to/callbacks.c] \
  [--prefix gdblood_ext] [--virtuals _ready,_process] [--virtual-with-data] \
  [extension_api.json [output_dir]]
```

- `--check`: Generates files in memory and exits with status `1` if any target file differs byte-for-byte.
- `--all-classes`: Emits all 1,069 classes from `extension_api.json`.
- `--build-config <cfg>`: Selects the `builtin_class_sizes` and `builtin_class_member_offsets` configuration (default `float_64`).
- `--classes <csv>`: Replaces the `engine_classes` allowlist and adds transitive base classes unless you pass `--no-parent-closure`.
- `--no-parent-closure`: Disables automatic insertion of ancestor classes.
- `--no-global-constants`, `--no-class-enums`, `--no-utilities`, `--no-builtins`, `--no-native-structures`: Omit the corresponding generated sections.
- `--emit-callbacks <path>`: Runs `callback_forwarder_emitter.blood` to write a C11 callback forwarder matching `pkg/gdblood_sys/gdextension_dispatch.h`, including foreign-thread registration (`blood_thread_enter`) and trap reporting (`blood_cdylib_last_trap` -> `gdblood_sys_report_trap`).
- `--prefix <symbol_prefix>`: Sets the exported C symbol prefix used by `--emit-callbacks` (default `gdblood_ext`).
- `--virtuals <csv>`: Lists virtual method callbacks wired by `--emit-callbacks` (default `_ready,_process`). Append `:ret` (for example `_get_minimum_size:ret`) to forward a return-value `void *ret` parameter.
- `--virtual-with-data`: Wires `get_virtual_call_data` and `call_virtual_with_data` in `gdblood_sys_set_lifecycle_callbacks`.
- `--minimal`: Omits optional lifecycle/editor/ptrcall callbacks (`recreate_instance`, `property_can_revert`, `property_get_revert`, `get_property_list`, `free_property_list`, `validate_property`, `notification`, `to_string`, `reference`, `unreference`, `method_ptrcall`) so new extensions only need to export core callbacks (`on_init`, `on_deinit`, `create_instance`, `free_instance`, `set_property`, `get_property`, `select_virtual`, virtual slots, and `method_call`).

Before writing any binding files, `verify_math_builtin_offsets` checks every computed `@repr(C)` field offset and total struct size against `extension_api.json`. This check covers nested structs including `Basis`, `Transform2D`, `Transform3D`, `Projection`, `AABB`, `Plane`, `Quaternion`, `Rect2`, and `Rect2i`, and it exits with status `1` on any mismatch.

## Generated files

Running `gdblood_codegen` with default settings writes 7,388 lines across 6 files (down from 8,690 lines after moving all 167 builtin math methods and 68 scalar utility functions to pure Blood via `pure_blood_emitter.blood`). All generated files slice strings directly via `let b: [u8] = s` with zero `std.bytes.of_str` calls.

| File | Lines | Contents |
| --- | ---: | --- |
| `pkg/gdblood/generated/godot_global_enums.blood` | 580 | 529 `pub const` values covering 11 global constants and all 22 global enums |
| `pkg/gdblood/generated/godot_builtin_math.blood` | 178 | 16 `@repr(C) @derive(Copy)` structs matching `builtin_class_member_offsets` |
| `pkg/gdblood/generated/godot_builtin_methods.blood` | 517 | 167 `@inline` pure-Blood math methods (zero C-ABI crossings) and 5 `pub const` values across 6 types |
| `pkg/gdblood/generated/godot_engine_classes.blood` | 5,622 | 13 classes, 794 `pub fn` methods, `IS_REFCOUNTED_*`, `PROP_*`, `SIGNAL_*`, `VIRTUAL_HASH_*`, `cast_from`, `acquire_ref`, `emit_*`, and `begin_*_varcall` helpers |
| `pkg/gdblood/generated/godot_utility_functions.blood` | 458 | 102 `pub fn` utility wrappers (68 pure Blood, 34 Godot-backed) and 12 vararg hash constants |
| `pkg/gdblood/generated/godot_native_structures.blood` | 33 | 14 `NATIVE_STRUCT_FORMAT_*` C layout descriptor constants |

## Upgrade to a new Godot version

Follow these steps when updating `gdblood` to a newer Godot release:

1. Dump the new engine's specs into `third_party/godot/<version>/`:

```sh
godot --headless --dump-gdextension-interface \
  --dump-extension-api --dump-gdextension-interface-json
```

2. Copy the new `gdextension_interface.h` verbatim into `pkg/gdblood_sys/godot_headers/gdextension_interface.h` so `scripts/check_invariants.py` passes.

3. Regenerate the 6 binding files, regenerate `hello_callbacks.c`, and run `./scripts/verify.sh`:

```sh
blood run gdblood_codegen.main -- third_party/godot/<version>/extension_api.json pkg/gdblood/generated
blood run gdblood_codegen.main -- --emit-callbacks examples/hello_gdblood/hello_callbacks.c --prefix gdblood_hello --virtuals _ready,_process
./scripts/verify.sh
```
