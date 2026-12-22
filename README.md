# gdblood

[![CI](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml/badge.svg)](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Experimental GDExtension bindings connecting the [Blood](https://github.com/anomalyco/blood) programming language to Godot `4.8` without `godot-cpp`.

> **Experimental proof-of-concept:** Both Blood and `gdblood` are **HIGHLY experimental**, and this project is a proof-of-concept. APIs will break, edges are rough, and nobody is putting a gun to your head not to test it yourself.

**Primary repository:** [GitCafe (`git.cafe/Den1zzDev/gdblood`)](https://git.cafe/Den1zzDev/gdblood) *(mirror: [GitHub (`github.com/Den1zzDev/gdblood`)](https://github.com/Den1zzDev/gdblood))*

## What it does

`gdblood` follows the same three-layer design as `godot-rust` (`gdext`), skipping `godot-cpp` and talking directly to Godot's C GDExtension interface (`gdextension_interface.h`):

- **Minimal C11 ABI dispatch (`pkg/gdblood_sys`).** Resolves Godot 4.8 function pointers via `get_proc_address`, constructs `GDExtensionClassCreationInfo6` structs against Godot's official header, stages method/signal specs without raw pointer arrays in Blood, and provides alignment-safe `memcpy` slot accessors so extension code stays free of `std.Unsafe`.
- **Blood-native `extension_api.json` codegen (`pkg/gdblood_codegen`).** Uses Blood's zero-copy `std.json.Cursor` to parse all 10 top-level sections of Godot 4.8's `extension_api.json` (1,069 classes, 38 builtins, 22 global enums, 42 singletons, 114 utility functions) and emits allowlisted Blood bindings.
- **Typed runtime layer (`pkg/gdblood`).** Provides `Gd<T>`, `InstanceSlotTable<T>`, `Variant` readers/writers, `ClassRegistration` helpers, Godot logging, and generated bindings in `pkg/gdblood/generated/`.
- **Runnable Godot 4.8 demo (`examples/hello_gdblood`).** Registers a custom `HelloSpinner` (`Node2D`) node in Blood with `_ready`, `_process` (driving `Node2D.set_rotation` through the generated binding), an exported `spin_speed` property, a callable `spin_burst(multiplier)` method, and a `burst_triggered(new_speed, total_bursts)` signal.

## Quick start

### Requirements

- **Blood** `0.0.19`+ (tested with `blood 0.0.19`)
- **Clang** 16+ (tested with `clang 23.1.7`)
- **Python 3** for repository invariant checks
- **Godot** `4.8.stable` (`linux.x86_64`)

### Build and verify

```sh
git clone https://git.cafe/Den1zzDev/gdblood.git
cd gdblood

# 1. Regenerate Godot 4.8 bindings using Blood codegen.
blood run gdblood_codegen.main -- third_party/godot/4.8-stable/extension_api.json pkg/gdblood/generated

# 2. Run invariants, checks, lints, and unit tests.
python3 scripts/check_invariants.py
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

Expected output from the verification scene:

```text
gdblood: registered HelloSpinner on Godot 4.8.0
HelloSpinner._ready executed in Blood
GDBLOOD_VERIFY_PASS: spin_speed=10.0 bursts=1 elapsed=0.0182 rotation=0.1822
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md): layer split, C11 dispatch rationale, Blood `cdylib` aliasing contracts, and instance storage
- [Code Generation](docs/CODEGEN.md): `extension_api.json` schema coverage, allowlist policy, generated files, and Godot upgrade steps
- [Contributing](CONTRIBUTING.md): local checks, repository boundaries, and pull request workflow
- [Security](SECURITY.md): reporting vulnerabilities and the C-ABI boundary model
- [Agent Guide](AGENTS.md): concise repository map and invariants
- [Changelog](CHANGELOG.md): release history
- [Third-Party Licenses](THIRD_PARTY_LICENSES.md): Godot headers/API dumps and toolchain licensing
- [Code of Conduct](CODE_OF_CONDUCT.md): community standards

## Current limitations

- **No proc-macros:** Unlike `godot-rust`'s `#[derive(GodotClass)]` / `#[godot_api]`, classes, methods, properties, and signals are registered explicitly through `gdblood` registration calls.
- **Allowlisted v1 output:** Codegen parses the full Godot 4.8 schema, while `pkg/gdblood_codegen/allowlist_config.blood` emits `Object`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Engine`, core math builtins, and core global enums for fast compiles.
- **Tiny C forwarder per extension:** Blood `0.0.19` cannot take raw function-pointer addresses of `@export` symbols directly, so `examples/hello_gdblood/hello_callbacks.c` forwards Godot's C callback slots to Blood `@export` functions.
- **Platform tested:** Linux `x86_64` (`float_64` single-precision ABI).

## Transparency about AI

Most of the initial code and documentation in this repository was written with AI assistance. The maintainer directed the architecture, target version, naming constraints, proof-of-concept milestone, and live verification, while coding agents generated the implementation and scaffolding.

Contributions are welcome whether they are written by hand, scaffolded with models, or a mix of both.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The only rule is honesty: in your pull request description, state whether you used AI to help write the code, or if you wrote it yourself.

## License

MIT License. See [LICENSE](LICENSE), [NOTICE](NOTICE), and [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
