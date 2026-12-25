<p align="center">
  <img src="assets/gdblood.svg" alt="gdblood mascot by Elül (Eylül)" width="260" />
</p>

<h1 align="center">gdblood</h1>

<p align="center">
  Mascot and logo crafted by my IRL friend <strong>Elül (Eylül)</strong> — huge shoutout and thank you! ❤️
</p>

Write Godot `4.8` gameplay logic in [Blood](https://github.com/anomalyco/blood) (`0.0.22` or later) and keep your scenes, UI, and wiring in GDScript. `gdblood` talks directly to Godot's C GDExtension interface without `godot-cpp` or any C++ code.

Both Blood and `gdblood` are experimental pre-1.0 projects. We aim to get better every day, though today it fits prototypes, learning Blood, and testing hot simulation code rather than shipping a commercial game.

The repository lives on [GitHub (`github.com/Den1zzDev/gdblood`)](https://github.com/Den1zzDev/gdblood) and is mirrored on [GitCafe (`git.cafe/den1zz/gdblood`)](https://git.cafe/den1zz/gdblood).

[![CI](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml/badge.svg)](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

## When to use Blood in a Godot game

Keep GDScript for menus, dialogue, state transitions, and Inspector glue. Move a system into `gdblood` when frame time goes into updating thousands of enemies, bullets, particles, or grid cells in pure math.

Our Godot `4.8` benchmarks below show that rule in numbers. Calling a tiny getter or changing an exported variable from GDScript stays in the tens of nanoseconds across GDScript, `gdext` (`godot-rust`), and `gdblood`. Moving a 10,000-entity math loop into `gdblood` or `gdext` cuts that work from `0.243 ms` to `0.013 ms`, about 19x faster.

## Benchmark comparison against GDScript and `godot-rust` (`gdext`)

All tests ran inside one headless Godot `4.8.stable` project on Linux `x86_64` (AMD Ryzen AI MAX+ 395) with frame sleep disabled (`application/run/low_processor_mode=false`, `low_processor_mode_sleep_usec=0`). Each number is a representative median of 3-7 trials comparing typed GDScript, `gdblood` (`--release --opt 3 --lto thin`, C `-std=c11 -O3 -fPIC`), and `gdext` (`godot-rust` `0.5.6`, `api-4-8`, `opt-level = 3`, `lto = "thin"`). The shared host has some run-to-run noise; rerun the harness locally for close calls.

Every runtime executed the exact same node logic (`_ready`, `_process`, notifications, `to_string`, exported `spin_speed` and `target_node`, `spin_burst` signal, and `sim_step`). All three matched the same `sim_step` checksum (`7.96013696086568` over 200 calls at speed 4.0; the live verifier also checks the single-call value `0.09950171201082` at speed 10.0) to confirm identical math.

### Frame budget and real game workloads

Lower is better on every row. A 60 FPS frame gives your whole game `16.67 ms`.

| What your game does | Typed GDScript | `gdblood` | `gdext` (disengaged) | `gdext` (default) | What it means |
| --- | ---: | ---: | ---: | ---: | --- |
| Update 10,000 entities in one math loop | `0.243 ms` (1.5% frame) | `0.013 ms` (0.08%) | `0.013 ms` (0.08%) | `0.013 ms` (0.08%) | **About 19x faster** than GDScript (`gdblood` and `gdext` tie) |
| Run `_process` on 1,000 active `Node2D`s | `0.138 ms` (0.83% frame) | `0.046 ms` (0.28%) | `0.086 ms` (0.52%) | `0.188 ms` (1.13%) | `gdblood` is **~3x faster than GDScript**, ~1.9x faster than disengaged `gdext`, and ~4x faster than default `gdext` |
| Spawn, `_ready`, and free 100 nodes | `0.251 ms` | `0.275 ms` | `0.309 ms` | `0.281 ms` | Engine tree cost dominates; all four are within ~0.06 ms |
| Emit a signal from a gameplay method | `208 ns` | `210 ns` | `305 ns` | `410 ns` | `gdblood` ties GDScript and is ~1.4x faster than disengaged `gdext` (~2x default) |
| Set and get an exported property via `.set`/`.get` | `32 ns` | `68 ns` | `71 ns` | `71 ns` | Keep frequent reflection-style edits in GDScript |
| Direct `spin_speed` property read/write | `20.5 ns` | `28.2 ns` | `31.2 ns` | `33.6 ns` | `gdblood` beats both `gdext` builds |
| Call `get_spin_speed()` directly | `51.6 ns` | `48.1 ns` | `44.3 ns` | `46.0 ns` | Within 8 ns across all four |
| Call `Object.call("get_spin_speed")` | `61.3 ns` | `90.1 ns` | `84.1 ns` | `86.0 ns` | Dynamic lookup dominates; within 29 ns |
| Extra `.so` binary size in your export | `0 B` | `315 KB` (stripped) | `3.42 MB` | `3.50 MB` (`3.27 MB` stripped) | `gdblood` is **~10.6x smaller** than `gdext` |

\*`gdext` (default) enables `safeguards balanced` runtime borrow checks; the disengaged column uses `safeguards-release-disengaged`. `gdblood` avoids `godot-rust`'s Rust-side guard overhead too, so it beats even disengaged `gdext` on `_process` and signal emission while matching it on pure math.

### Key takeaways for choosing a stack

- **Heavy simulation loops**: If your game updates 10,000 bullets, boids, or tiles per frame, moving that loop out of GDScript frees about `0.23 ms` per call. `gdblood` matches `gdext` within noise on pure math.
- **Active scene nodes**: Updating 1,000 spinning `Node2D`s takes about `0.046 ms` in `gdblood`, versus `0.086 ms` in disengaged `gdext`, `0.138 ms` in GDScript, and `0.188 ms` in default `gdext`.
- **Small cross-language calls**: Spawning waves, emitting signals, and reading properties from GDScript stay within tens of nanoseconds; direct property access is slightly faster in `gdblood` than `gdext`, while reflection-style `.set`/`.get` is fastest in GDScript.
- **Export size**: The `gdblood` demo binary is `322,136 B` (`315 KB`, already stripped), about one tenth the size of the equivalent `gdext` library (`3.27 MB` stripped).
- **Pure-Blood math & utility calls**: All 167 emitted builtin math methods (`Vector2`, `Rect2`, `Vector3`, `Transform2D`, `Quaternion`, `Color`) and 68 of 102 `GodotUtility` functions execute in **100% pure Blood** (`@inline`, zero C-ABI crossings, zero `needs { GdExtensionDispatch }`).
- **Codegen speed**: `gdblood_codegen.main` runs in **`9.68 ms`** (median of 6, down from `37.82 ms` — **3.91x faster** with `-66.89%` instructions and `-28,229` fewer heap allocations) thanks to the AVX2-assisted pure-Blood JSON span scanner.

`gdblood` uses inline fixed-layout handles and selected C single-crossing fast paths instead of `gdext`'s Rust guard layer, which keeps `_process` and signal emission ahead even against `gdext` with safeguards disengaged. On the `examples/hello_gdblood` demo specifically, `HelloSpinner._ready` prints a line so the verifier can inspect it; the benchmark copy silenced that print across all three runtimes to measure engine overhead fairly.

## What writing a Godot node in Blood looks like

In `examples/hello_gdblood/hello_spinner_node.blood`, your node's per-instance data sits in a flat `@repr(C)` struct with explicit lifecycle methods.

```blood
@repr(C) @derive(Copy)
pub struct HelloSpinnerState {
    pub owner_raw_addr: u64 = 0
    pub spin_speed: f64 = 2.0
    pub burst_count: i64 = 0
    pub elapsed_seconds: f64 = 0.0
    pub rotation_rad: f64 = 0.0
    pub ready_called: u8 = 0
    pub enter_tree_called: u8 = 0
    pub exit_tree_called: u8 = 0
    pub pad0: u8 = 0
    pub notification_count: u32 = 0
    pub target_node_raw_addr: u64 = 0
}

pub fn HelloSpinnerState.on_process(mut state: HelloSpinnerState, delta: f64) -> f64 {
    state.elapsed_seconds += delta
    state.rotation_rad += state.spin_speed * delta
    state.rotation_rad
}
```

From GDScript, the registered `HelloSpinner` behaves like any `Node2D`. You can inspect `spin_speed` and `target_node` in the Inspector, call `spin_burst(2.5)`, and connect to `burst_triggered`.

## Start a new Godot `4.8` project in one command

Install Blood `0.0.22+`, Clang `16+`, Python 3, and Godot `4.8.stable`, then run:

```sh
git clone https://github.com/Den1zzDev/gdblood.git
cd gdblood
./scripts/gdblood_cli.py new ../my_game --name my_ext --class PlayerMover --parent Node2D
./scripts/gdblood_cli.py verify ../my_game
```

That vendors `gdblood`, generates a minimal `--minimal` C11 callback forwarder (only 8 core callbacks to export), writes a ready-to-open Godot `4.8` project, builds debug and release `.so` libraries, and runs headless Godot `4.8` verification. Pass `--godot-project /path/to/existing/project` to attach to an existing Godot game. See [Quickstart](docs/QUICKSTART.md) for details (`build`, `sync`, and full hot-reload callbacks).

## Run the demo in Godot `4.8`

Install these tools first:

- Blood `0.0.22` or later (tested on `blood 0.0.22`)
- Clang `16` or later (tested on `clang 23.1.7`)
- Python 3
- Godot `4.8.stable` for Linux `x86_64`

Clone the repository and run the verification script, which builds the `HelloSpinner` extension and runs the Godot `4.8` test scene:

```sh
git clone https://github.com/Den1zzDev/gdblood.git
cd gdblood
GODOT=/path/to/Godot_v4.8-stable_linux.x86_64 ./scripts/verify.sh
```

Godot loads `examples/hello_gdblood/godot_project`, tests properties, signals, `_ready`, `_process`, casting, containers, and `RefCounted`, and prints:

```text
gdblood: registered HelloSpinner on Godot 4.8.0
HelloSpinner._ready executed in Blood
GDBLOOD_VERIFY_PASS: spin_speed=10.0 bursts=1 elapsed=0.0186 rotation=0.1860 notifs=14
```

You can also open `examples/hello_gdblood/godot_project/project.godot` directly in the Godot `4.8` editor after running `./scripts/verify.sh`.

## What works today and what is missing

`gdblood` already covers the core building blocks for Godot `4.8` experiments, and it still has clear gaps before production use:

- **Explicit registration instead of macros**: You call registration functions directly instead of writing attributes like `#[derive(GodotClass)]`.
- **Small default class set**: Default codegen emits 13 common classes (`Object`, `RefCounted`, `Resource`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Control`, `Sprite2D`, `Viewport`, `SceneTree`, `Engine`, and `MainLoop`), all 16 math types, 22 global enums, 102 utility functions, and 14 native struct descriptors. Pass `--all-classes` to `gdblood_codegen` to emit all 1,069 Godot `4.8` classes.
- **`double_64` codec layer**: `pkg/gdblood/variant_double64.blood` provides exact `f64` layout structs and little-endian codecs matching Godot's `-DREAL_T_IS_DOUBLE` ABI, while default generated engine bindings target `float_64`.
- **One tested platform**: Tests currently cover only Linux `x86_64`. Cross-platform TLS fallbacks (`pthread` and Win32 FLS) compile, but Linux `arm64`, macOS, and Windows `x86_64` do not yet have CI test runs.
- **Small generated C file per extension**: Because of Blood `0.0.22` Foreign Function Interface (FFI) limits, each extension compiles a generated C11 callback forwarder (`hello_callbacks.c`). `gdblood_codegen --emit-callbacks` writes it for you.

## Go deeper

If you want to contribute, extend the bindings, or inspect the C Application Binary Interface (ABI) internals, read these docs:

- [Quickstart](docs/QUICKSTART.md): Create a new Godot `4.8` GDExtension in Blood from scratch.
- [Architecture](docs/ARCHITECTURE.md): Layer split, Blood `0.0.22` FFI limits, thread-local caches, and internal C11 microbenchmarks.
- [Code generation](docs/CODEGEN.md): `extension_api.json` sections, CLI flags, generated file counts, and Godot upgrade steps.
- [Changelog](CHANGELOG.md): Release notes and known limitations for `v0.1.0`.
- [Benchmarks](benchmarks/run_bench.sh): Reproducible local build-size, codegen-timing, and Godot `sim_step` harness.
- [Contributing](CONTRIBUTING.md): Setup, verification commands, repository rules, and pull request workflow.
- [Security](SECURITY.md): Private vulnerability reporting, C-ABI protections, and experimental toolchain warnings.
- [Agent guide](AGENTS.md): Repository map and automated invariant rules.
- [Third-party licenses](THIRD_PARTY_LICENSES.md): Godot API dump and Blood licensing notes.
- [Code of conduct](CODE_OF_CONDUCT.md): Contributor Covenant v2.1 community standards.

## Credits, transparency, and license

Huge shoutout to **Elül (Eylül)** for designing and drawing the `gdblood` mascot ([`assets/gdblood.svg`](assets/gdblood.svg))! Seriously, thank you for giving the project a face with that crimson gear-head bat design.

The mascot artwork (including the verbatim demo icon at [`examples/hello_gdblood/godot_project/icon.svg`](examples/hello_gdblood/godot_project/icon.svg)) is Copyright (c) 2026 **Elül (Eylül)** under [`CC BY-NC-ND 4.0`](assets/LICENSE.md) — non-commercial sharing with attribution, no unauthorized modifications or commercial use. Contact **Den1zz** (`deniz@den1zz.dev`), her authorized representative, for permissions or licensing questions. It adapts motifs from the Godot Engine logo by Andrea Calabró (`CC BY 4.0`); see [`assets/LICENSE.md`](assets/LICENSE.md) for full attribution and Godot Foundation trademark notes.

Most of the initial code and documentation came from AI coding agents working under maintainer direction. You can contribute code written by hand, with AI assistance, or a mix of both. State which tool or model you used in each pull request per [CONTRIBUTING.md](CONTRIBUTING.md).

`gdblood` uses the MIT License for its source code and documentation. See [LICENSE](LICENSE), [NOTICE](NOTICE), [assets/LICENSE.md](assets/LICENSE.md), and [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for terms.
