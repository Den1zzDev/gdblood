# Code Generation (`gdblood_codegen`)

`gdblood_codegen` is a Blood CLI that parses Godot's `extension_api.json` and
emits typed Blood source files into `pkg/gdblood/generated/`.

## Input schema coverage

`pkg/gdblood_codegen/extension_api_parser.blood` uses `std.json.Cursor`
(zero-copy RFC 8259 streaming cursor) and parses all 10 top-level sections of
Godot 4.8's `extension_api.json`:

1. `header`
2. `builtin_class_sizes`
3. `builtin_class_member_offsets`
4. `global_constants`
5. `global_enums`
6. `utility_functions`
7. `builtin_classes`
8. `classes`
9. `singletons`
10. `native_structures`

## Allowlist policy

`pkg/gdblood_codegen/allowlist_config.blood` controls emitted output via
`AllowlistConfig` (indexed into `AllowlistIndex` sets and paired with
`ExtensionApiIndex` for O(1) lookup at full-API scale):

- `build_configuration`: `"float_64"` (also supports `"double_64"`)
- `emit_all_global_enums`: `true` (emits all 22 global enums; `global_enums`
  holds the fallback subset when `false`)
- `math_builtins`: all 16 math/layout structs (`Vector2`, `Vector2i`, `Rect2`,
  `Rect2i`, `Vector3`, `Vector3i`, `Transform2D`, `Vector4`, `Vector4i`,
  `Plane`, `Quaternion`, `AABB`, `Basis`, `Transform3D`, `Projection`, `Color`)
- `builtin_method_types`: `Vector2`, `Vector3`, `Rect2`, `Transform2D`,
  `Quaternion`, `Color`
- `engine_classes`: `Object`, `RefCounted`, `Resource`, `Node`, `CanvasItem`,
  `Node2D`, `Node3D`, `Control`, `Sprite2D`, `Viewport`, `SceneTree`, `Engine`
  (plus transitive parent closure adding `MainLoop` -> 13 emitted classes)
- `emit_global_constants`, `emit_class_enums`, `emit_class_signals`,
  `emit_class_properties`, `emit_vararg_methods`, `emit_utility_functions`,
  `emit_builtin_methods`, `emit_native_structures`, `close_class_parents`: all
  `true`

## CLI flags

```sh
blood run gdblood_codegen.main -- \
  [--check] \
  [--all-classes] \
  [--build-config <cfg>] \
  [--classes <ClassA,ClassB>] \
  [--no-parent-closure] \
  [--no-global-constants] \
  [--no-class-enums] \
  [--no-utilities] \
  [--no-builtins] \
  [--no-native-structures] \
  [--emit-callbacks <path>] \
  [--prefix <symbol_prefix>] \
  [--virtuals <_ready,_process,...>] \
  [<extension_api.json> [<output_dir>]]
```

- `--check` generates bindings (or the callback forwarder) in memory and fails
  with exit code `1` if any file differs byte-for-byte.
- `--all-classes` emits all 1,069 classes from `extension_api.json`.
- `--build-config` selects the `builtin_class_sizes` /
  `builtin_class_member_offsets` configuration (defaults to `float_64`).
- `--classes` overrides the emitted `engine_classes` allowlist; transitive base
  classes are added automatically unless `--no-parent-closure` is passed.
- `--emit-callbacks` writes a C11 callback forwarder (`callback_forwarder_emitter.blood`)
  using `--prefix` and `--virtuals`, matching `gdextension_dispatch.h`.

Before emitting files, `verify_math_builtin_offsets` recursively checks every
computed `@repr(C)` member offset (including nested structs such as `Basis`,
`Transform2D`, `Transform3D`, `Projection`, `AABB`, `Plane`, `Quaternion`, and
`Rect2*`) and total struct size against `extension_api.json` for the selected
build configuration, aborting on any mismatch.

## Generated files

| File | Default output | Contents |
|---|---|---|
| `pkg/gdblood/generated/godot_global_enums.blood` | 580 lines | 529 `pub const` global constants and all 22 global enum/bitfield values |
| `pkg/gdblood/generated/godot_builtin_math.blood` | 178 lines | 16 `@repr(C) @derive(Copy)` math/layout structs matching `builtin_class_member_offsets` |
| `pkg/gdblood/generated/godot_builtin_methods.blood` | 1,360 lines | 167 typed builtin methods and 5 constants across `Vector2`, `Vector3`, `Rect2`, `Transform2D`, `Quaternion`, `Color` (pure-Blood fast paths where applicable) |
| `pkg/gdblood/generated/godot_engine_classes.blood` | 5,928 lines | 13 classes, 794 `Type.method` declarations (dense `ptrcall_slot_*` fast paths, `enum::*`/`bitfield::*`, `cast_from`, `acquire_ref`, `emit_<sig>`, `begin_<vararg>_varcall`), `IS_REFCOUNTED_*`, `PROP_*`, `SIGNAL_*`, `VIRTUAL_HASH_*` |
| `pkg/gdblood/generated/godot_utility_functions.blood` | 762 lines | 102 wrapped utility functions plus 12 vararg hash constants |
| `pkg/gdblood/generated/godot_native_structures.blood` | 33 lines | 14 `NATIVE_STRUCT_FORMAT_*` C layout descriptor constants |

Total default generated output: **8,841 lines** across 6 files (all using
zero-copy `str -> [u8]` slicing with zero `std.bytes.of_str` calls).

## Upgrading to a new Godot version

1. Dump the new engine's specs into `third_party/godot/<version>/`:
   ```sh
   godot --headless --dump-gdextension-interface \
     --dump-extension-api --dump-gdextension-interface-json
   ```
2. Copy the new `gdextension_interface.h` into
   `pkg/gdblood_sys/godot_headers/gdextension_interface.h`.
3. Re-run codegen (bindings + callback forwarder) and verification:
   ```sh
   blood run gdblood_codegen.main -- \
     third_party/godot/<version>/extension_api.json pkg/gdblood/generated
   blood run gdblood_codegen.main -- \
     --emit-callbacks examples/hello_gdblood/hello_callbacks.c \
     --prefix gdblood_hello --virtuals _ready,_process
   ./scripts/verify.sh
   ```
