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
`AllowlistConfig`:

- `build_configuration`: `"float_64"` (standard 64-bit pointer, single-precision
  vector/color layout)
- `global_enums`: `Side`, `Corner`, `Orientation`, `Error`, `PropertyHint`,
  `PropertyUsageFlags`, `MethodFlags`
- `math_builtins`: `Vector2`, `Vector2i`, `Rect2`, `Rect2i`, `Vector3`,
  `Vector3i`, `Vector4`, `Vector4i`, `Color`
- `engine_classes`: `Object`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Engine`

## Generated files

| File | Contents |
|---|---|
| `pkg/gdblood/generated/godot_global_enums.blood` | `pub const` integer constants (safe for bitfields and duplicate alias values) |
| `pkg/gdblood/generated/godot_builtin_math.blood` | `@repr(C) @derive(Copy)` math structs matching `builtin_class_member_offsets` for `float_64` |
| `pkg/gdblood/generated/godot_engine_classes.blood` | Class handle structs, `as_<parent>` upcasts, `VIRTUAL_HASH_*` constants, and typed `ptrcall` method wrappers embedding exact Godot method hashes |

## Upgrading to a new Godot version

1. Dump the new engine's specs into `third_party/godot/<version>/`:
   ```sh
   godot --headless --dump-gdextension-interface \
     --dump-extension-api --dump-gdextension-interface-json
   ```
2. Copy the new `gdextension_interface.h` into
   `pkg/gdblood_sys/godot_headers/gdextension_interface.h`.
3. Re-run codegen and verification:
   ```sh
   blood run gdblood_codegen.main -- \
     third_party/godot/<version>/extension_api.json pkg/gdblood/generated
   blood check && blood lint && blood test
   ```
