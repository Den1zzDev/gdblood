# gdblood

[![CI](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml/badge.svg)](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Experimental GDExtension bindings connecting the [Blood](https://github.com/anomalyco/blood) programming language to Godot `4.8` without `godot-cpp`.

> **Experimental proof-of-concept:** Both Blood and `gdblood` are **HIGHLY experimental**, and this project is a proof-of-concept. APIs will break, edges are rough, and nobody is putting a gun to your head not to test it yourself.

**Primary repository:** [GitCafe (`git.cafe/den1zz/gdblood`)](https://git.cafe/den1zz/gdblood) *(mirror: [GitHub (`github.com/Den1zzDev/gdblood`)](https://github.com/Den1zzDev/gdblood))*

## What it does

`gdblood` follows the same three-layer design as `godot-rust` (`gdext`), skipping `godot-cpp` and talking directly to Godot's C GDExtension interface (`gdextension_interface.h`):

- **Minimal C11 ABI dispatch + Blood `@repr(C)` ABI mirrors (`pkg/gdblood_sys`).** Loads **84 / 179** Godot `4.8` interface procs (64 named + 20 `packed_*` operator-index procs) via `get_proc_address`, exposes **285** `gdblood_sys_*` symbols with header/Blood parity, compiles with `-O2` and `REAL_T_IS_DOUBLE` support (`float_64` and `double_64`), locks 8 core ABI structs with `offsetof`/`sizeof`/`_Alignof` `_Static_assert`s and pure-Blood `@repr(C)` mirrors (`gdextension_abi.blood`), uses growable power-of-2 `_Thread_local` caches plus flat O(1) slot arrays cleaned up automatically on worker-thread exit via C11 `tss_create`, stages method/signal/property-list/generic-`ptrcall` specs with `MethodArgumentMetadata` and error propagation, provides bulk `slot_copy_{in,out}` and alignment-safe `memcpy` accessors so extension code stays free of `std.Unsafe`, and includes an ASan/UBSan mock test harness (`tests/dispatch_mock_test.c`, 89 `gdblood_sys_*` functions exercised including worker-thread TSS teardown).
- **Blood-native `extension_api.json` codegen (`pkg/gdblood_codegen`).** Uses Blood's zero-copy `std.json.Cursor` to parse all 10 top-level sections of Godot `4.8`'s `extension_api.json` (1,069 classes, 38 builtins, 22 global enums, 42 singletons, 114 utility functions, 14 native structures), indexes lookups in O(1), recursively validates `@repr(C)` struct offsets for `float_64` and `double_64`, supports transitive parent-class closure, emits **6** Blood binding files plus generated C11 callback forwarders (`--emit-callbacks`), and supports `--check`, `--classes`, `--all-classes`, `--build-config`, `--prefix`, `--virtuals`, and `--no-*` flags.
- **Typed runtime layer (`pkg/gdblood`).** Provides `Gd<T>` (casting, instance IDs, class names), compiler-enforced `linear struct GdRef<T>` and container wrappers (`GdString`, `GdVariant`, `GdArray`, `GdDictionary`, `GdPackedArray`), `Rid`, O(1) generational `InstanceSlotTable<T>` (free-list reuse + 32-bit wrapping generation counter), LE byte codecs for all 16 math builtins plus `Rid`/`NodePath`/raw Variant bytes, zero-copy `str -> [u8]` slicing (zero `std.bytes.of_str` heap allocations), single-allocation string reads, `ClassRegistration` metadata/property-list/default-arg/signal helpers, Godot logging, precision queries, and generated bindings in `pkg/gdblood/generated/`.
- **Runnable Godot 4.8 demo (`examples/hello_gdblood`).** Registers a reloadable `HelloSpinner` (`Node2D`) node in Blood using a generated C11 forwarder (`hello_callbacks.c`), bulk `slot_copy_{in,out}` state I/O, `_ready`/`_process`/notifications, `property_can_revert`/`property_get_revert`, `to_string`, exported `spin_speed` and `target_node` (`Node2D`) properties, `spin_burst` with `MethodArgumentMetadata` and default args, exact `VariantType` validation via `set_call_error`, a `burst_triggered(new_speed, total_bursts)` signal, and a live runtime self-test covering casting, `RefCounted`, containers, utilities, builtin methods, and dense slot hits.

## Quick start

### Requirements

- **Blood** `0.0.19`+ (tested with `blood 0.0.19`)
- **Clang** 16+ (tested with `clang 23.1.7`)
- **Python 3** for repository invariant checks
- **Godot** `4.8.stable` (`linux.x86_64`)

### Build and verify

```sh
git clone https://git.cafe/den1zz/gdblood.git
cd gdblood

# 1. Regenerate Godot 4.8 bindings and the C11 callback forwarder.
blood run gdblood_codegen.main -- third_party/godot/4.8-stable/extension_api.json pkg/gdblood/generated
blood run gdblood_codegen.main -- --emit-callbacks examples/hello_gdblood/hello_callbacks.c --prefix gdblood_hello --virtuals _ready,_process

# 2. Run the 8-step verification gate (invariants, C11 float_64/double_64 -O2 + ASan/UBSan mock tests,
#    codegen & callback --check, blood check/lint/test, optimized --release --opt 3 --lto thin cdylib build).
./scripts/verify.sh

# Or pass GODOT to also import the extension and run the headless verifier:
GODOT=/path/to/Godot_v4.8-stable_linux.x86_64 ./scripts/verify.sh
```

Expected output from the verification scene:

```text
gdblood: registered HelloSpinner on Godot 4.8.0
HelloSpinner._ready executed in Blood
GDBLOOD_VERIFY_PASS: spin_speed=10.0 bursts=1 elapsed=0.0377 rotation=0.3767 notifs=14
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md): layer split, C11 dispatch rationale, Blood `cdylib` aliasing contracts, and instance storage
- [Code Generation](docs/CODEGEN.md): `extension_api.json` schema coverage, allowlist policy, generated files, and Godot upgrade steps
- [Contributing](CONTRIBUTING.md): local checks, repository boundaries, and pull request workflow
- [Security](SECURITY.md): reporting vulnerabilities and the C-ABI boundary model
- [Agent Guide](AGENTS.md): concise repository map and invariants
- [Third-Party Licenses](THIRD_PARTY_LICENSES.md): Godot headers/API dumps and toolchain licensing
- [Code of Conduct](CODE_OF_CONDUCT.md): community standards

## Current limitations

- **No proc-macros:** Unlike `godot-rust`'s `#[derive(GodotClass)]` / `#[godot_api]`, classes, methods, properties, and signals are registered explicitly through `gdblood` registration calls.
- **Allowlisted default output (6 files, 8,841 lines):** Codegen parses the full Godot `4.8` schema and can emit all 1,069 classes via `--all-classes`. The default allowlist in `pkg/gdblood_codegen/allowlist_config.blood` emits 13 classes (12 listed + transitive parent `MainLoop`, 794 `Type.method` declarations), all 16 math builtins, 167 builtin methods, all 22 global enums (529 constants incl. 11 global constants), 102 utility functions (+ 12 vararg hashes), and 14 `NATIVE_STRUCT_FORMAT_*` C layout descriptors.
- **`double_64` codecs:** Both `gdextension_dispatch.c` (`-DREAL_T_IS_DOUBLE`) and codegen (`--build-config double_64`) support `double_64`, while `pkg/gdblood/variant.blood` byte codecs are currently `float_64` (`f32`) only.
- **Tiny C shim still required on Blood `0.0.19`:** Unlike `godot-rust`'s pure-Rust `godot-ffi`, Blood `0.0.19` cannot call runtime-loaded function pointers inside `@export` (`@indirect` / `CFn<F>`), take C callback addresses of `@export`/`@c_fn` symbols, hold mutable global/TLS runtime tables, emit dependency `@export`s into downstream `cdylib`s, or `provide { std.Unsafe }` from plain library functions. See [Architecture](docs/ARCHITECTURE.md) for the exact breakdown.
- **Generated C forwarder per extension:** Because of those `0.0.19` constraints, `examples/hello_gdblood/hello_callbacks.c` forwards Godot's C callback slots to Blood `@export` functions; `gdblood_codegen --emit-callbacks` generates it automatically.
- **Platform tested:** Linux `x86_64` (`float_64` single-precision ABI). `hello_gdblood.gdextension` declares `linux.{debug,release}.{x86_64,arm64}`, `macos.*`, and `windows.*.x86_64` entries.

## Transparency about AI

Most of the initial code and documentation in this repository was written with AI assistance. The maintainer directed the architecture, target version, naming constraints, proof-of-concept milestone, and live verification, while coding agents generated the implementation and scaffolding.

Contributions are welcome whether they are written by hand, scaffolded with models, or a mix of both.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The only rule is honesty: in your pull request description, state whether you used AI to help write the code, or if you wrote it yourself.

## License

MIT License. See [LICENSE](LICENSE), [NOTICE](NOTICE), and [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
