# gdblood

Blood bindings for Godot 4.8 via GDExtension.

`gdblood` follows the same three-layer architecture as `godot-rust` (`gdext`):
it skips `godot-cpp` and connects Blood directly to Godot's C GDExtension
interface (`gdextension_interface.h`), with a Blood-native `extension_api.json`
code generator.

## Repository layout

| Path | Package | Responsibility |
|---|---|---|
| `pkg/gdblood_sys` | `gdblood_sys` | Minimal C11 dispatch layer over Godot 4.8 `gdextension_interface.h` (`GDExtensionClassCreationInfo6`), `extern service GdExtensionDispatch`, and raw ABI discriminants |
| `pkg/gdblood_codegen` | `gdblood_codegen` | Blood CLI parser covering all 10 top-level sections of `extension_api.json` and allowlisted Blood binding emitter |
| `pkg/gdblood` | `gdblood` | Runtime wrappers (`Gd<T>`, `InstanceSlotTable<T>`, `Variant` readers/writers, `ClassRegistration` helpers, Godot logging) plus generated bindings in `pkg/gdblood/generated/` |
| `examples/hello_gdblood` | `hello_gdblood` | Runnable Godot 4.8 extension defining `HelloSpinner` (`Node2D`) with `_ready`, `_process`, exported `spin_speed`, `spin_burst(multiplier)`, and signal `burst_triggered` |
| `third_party/godot/4.8-stable` | — | Unmodified `extension_api.json`, `gdextension_interface.h`, and `gdextension_interface.json` dumped from Godot `4.8.stable.official.6b1d9928d` |
| `docs/` | — | [Architecture](docs/architecture.md) and [codegen](docs/codegen.md) design notes |

## Prerequisites

- **Blood** `0.0.19`+ (tested with `blood 0.0.19`)
- **Clang** 16+ (tested with `clang 23.1.7`)
- **Godot** `4.8.stable` (`linux.x86_64`)

## Quick start

```sh
# 1. Regenerate Godot 4.8 bindings using Blood codegen.
blood run gdblood_codegen.main -- third_party/godot/4.8-stable/extension_api.json pkg/gdblood/generated

# 2. Type-check, lint, and run unit tests across all packages.
blood check
blood lint
blood test

# 3. Build the example GDExtension shared library.
mkdir -p examples/hello_gdblood/godot_project/bin
blood build hello_gdblood \
  --emit cdylib \
  --emit-header examples/hello_gdblood/godot_project/bin/hello_gdblood.h \
  -o examples/hello_gdblood/godot_project/bin/libhello_gdblood.so

# 4. Import the extension and run the headless Godot 4.8 verification scene.
GODOT=/path/to/Godot_v4.8-stable_linux.x86_64
"$GODOT" --headless --import --path examples/hello_gdblood/godot_project
"$GODOT" --headless --path examples/hello_gdblood/godot_project --quit-after 30
```

Expected verification output:

```text
gdblood: registered HelloSpinner on Godot 4.8.0
HelloSpinner._ready executed in Blood
GDBLOOD_VERIFY_PASS: spin_speed=10.0 bursts=1 elapsed=0.0183 rotation=0.1825
```

## Current limitations

- **Pre-alpha:** Both Blood (`0.0.19`) and `gdblood` are pre-1.0; APIs may change.
- **No proc-macros:** Unlike `godot-rust`'s `#[derive(GodotClass)]` / `#[godot_api]`, classes, methods, properties, and signals are registered explicitly via `gdblood` registration calls.
- **Allowlisted v1 bindings:** `gdblood_codegen` parses all 1,069 classes and 38 builtins from `extension_api.json`, and emits the allowlist in `pkg/gdblood_codegen/allowlist_config.blood` (`Object`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Engine`, core math structs, and core global enums).
- **Platform tested:** Linux `x86_64` (`float_64` single-precision ABI).
