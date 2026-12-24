<p align="center">
  <img src="assets/gdblood.svg" alt="gdblood mascot by Elül (Eylül)" width="260" />
</p>

<h1 align="center">gdblood</h1>

<p align="center">
  Mascot and logo crafted by my IRL friend <strong>Elül (Eylül)</strong> — huge shoutout and thank you! ❤️
</p>

Write Godot `4.8` gameplay logic in [Blood](https://github.com/anomalyco/blood) (`0.0.20` or later) and keep your scenes, UI, and wiring in GDScript. `gdblood` talks directly to Godot's C GDExtension interface without `godot-cpp` or any C++ code.

Both Blood and `gdblood` are experimental pre-1.0 projects. We aim to get better every day, though today it fits prototypes, learning Blood, and testing hot simulation code rather than shipping a commercial game.

The primary repository lives on [GitCafe (`git.cafe/den1zz/gdblood`)](https://git.cafe/den1zz/gdblood), and [GitHub (`github.com/Den1zzDev/gdblood`)](https://github.com/Den1zzDev/gdblood) mirrors it.

[![CI](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml/badge.svg)](https://github.com/Den1zzDev/gdblood/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

## When to use Blood in a Godot game

Keep GDScript for menus, dialogue, state transitions, and Inspector glue. Move a system into `gdblood` when frame time goes into updating thousands of enemies, bullets, particles, or grid cells in pure math.

Our Godot `4.8` benchmarks below show that rule in numbers. Calling a tiny getter or changing an exported variable from GDScript costs roughly the same in GDScript, `gdext` (`godot-rust`), and `gdblood`. Moving a 10,000-entity math loop into `gdblood` or `gdext` cuts that work from `0.89 ms` to `0.016 ms`, over 55x faster.

## Benchmark comparison against GDScript and `godot-rust` (`gdext`)

All tests ran inside one headless Godot `4.8.stable` project on Linux `x86_64` (AMD Ryzen AI MAX+ 395) with frame sleep disabled (`low_processor_mode_sleep_usec = 0`). Each number is the median of 7 trials comparing typed GDScript, `gdblood` (`--release --opt 3 --lto thin`), and `gdext` (`godot-rust` `0.5.6`, `api-4-8`, `opt-level = 3`, `lto = "thin"`).

Every runtime executed the exact same node logic (`_ready`, `_process`, notifications, `to_string`, exported `spin_speed` and `target_node`, `spin_burst` signal, and `sim_step`). All three matched the same `sim_step` checksum (`104110.473044912`) to confirm identical math.

### Frame budget and real game workloads

Lower is better on every row. A 60 FPS frame gives your whole game `16.67 ms`.

| What your game does | Typed GDScript | `gdblood` | `gdext` (disengaged) | `gdext` (default) | What it means |
| --- | ---: | ---: | ---: | ---: | --- |
| Update 10,000 entities in one math loop | `0.89 ms` (5.4% frame) | `0.016 ms` (0.10%) | `0.016 ms` (0.09%) | `0.011 ms` (0.07%)* | **55x to 57x faster** than GDScript (`gdblood` and `gdext` tie) |
| Run `_process` on 1,000 active `Node2D`s | `0.14 ms` (0.83% frame) | `0.11 ms` (0.69%) | `0.11 ms` (0.63%) | `0.22 ms` (1.31%)* | `gdblood` beats GDScript and default `gdext` |
| Spawn, `_ready`, and free 100 nodes | `0.28 ms` | `0.34 ms` | `0.33 ms` | `0.31 ms`* | Engine tree cost dominates all three |
| Emit a signal from a gameplay method | `254.9 ns` | `341.0 ns` | `345.5 ns` | `421.3 ns`* | GDScript avoids the C boundary hop |
| Set and get an exported property from GDScript | `82.5 ns` | `112.6 ns` | `105.8 ns` | `96.7 ns`* | Keep frequent Inspector tweaks in GDScript |
| Call a getter method from GDScript | `74.1 ns` | `73.5 ns` | `68.2 ns` | `66.0 ns`* | All three sit within 6 ns |
| Extra `.so` binary size in your export | `0 B` | `278 KB` | `3.48 MB` (`3.18 MB` stripped) | `3.58 MB` (`3.24 MB` stripped) | `gdblood` is **11.7x smaller** stripped |

\*`gdext` (default) enables `safeguards balanced` runtime borrow checks and ran in a separate 7-trial pass against the same scene. In that pass, GDScript hit `0.86 ms` on the math loop and `0.14 ms` on `_process`, and `gdblood` hit `0.014 ms` and `0.11 ms`. Disabling those checks with `safeguards-release-disengaged` cuts `gdext`'s `_process` time in half from `0.22 ms` to `0.11 ms`.

### Key takeaways for choosing a stack

- **Heavy simulation loops**: If your game updates 10,000 bullets, boids, or tiles per frame, moving that loop out of GDScript frees nearly `0.9 ms` per call. `gdblood` matches `gdext` within noise on pure math.
- **Active scene nodes**: Updating 1,000 spinning `Node2D`s takes about `0.11 ms` in `gdblood` or disengaged `gdext`, versus `0.14 ms` in GDScript and `0.22 ms` in default `gdext`.
- **Small cross-language calls**: Spawning waves, emitting signals, and reading properties from GDScript stay within tens of nanoseconds across all three. You gain nothing by rewriting thin UI scripts in Blood or Rust.
- **Export size**: The `gdblood` demo binary is `277,736 B` (already stripped), roughly one twelfth the size of the equivalent `gdext` library (`3.24 MB` stripped).

`gdblood` skips `godot-rust`'s runtime borrow checks, which helps its `_process` speed today. On the `examples/hello_gdblood` demo specifically, `HelloSpinner._ready` prints a line so the verifier can inspect it; the benchmark copy silenced that print across all three runtimes to measure engine overhead fairly.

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

## Run the demo in Godot `4.8`

Install these tools first:

- Blood `0.0.20` or later (tested on `blood 0.0.20`)
- Clang `16` or later (tested on `clang 23.1.7`)
- Python 3
- Godot `4.8.stable` for Linux `x86_64`

Clone the repository and run the verification script, which builds the `HelloSpinner` extension and runs the Godot `4.8` test scene:

```sh
git clone https://git.cafe/den1zz/gdblood.git
cd gdblood
GODOT=/path/to/Godot_v4.8-stable_linux.x86_64 ./scripts/verify.sh
```

Godot loads `examples/hello_gdblood/godot_project`, tests properties, signals, `_ready`, `_process`, casting, containers, and `RefCounted`, and prints:

```text
gdblood: registered HelloSpinner on Godot 4.8.0
HelloSpinner._ready executed in Blood
GDBLOOD_VERIFY_PASS: spin_speed=10.0 bursts=1 elapsed=0.0377 rotation=0.3767 notifs=14
```

You can also open `examples/hello_gdblood/godot_project/project.godot` directly in the Godot `4.8` editor after running `./scripts/verify.sh`.

## What works today and what is missing

`gdblood` already covers the core building blocks for Godot `4.8` experiments, and it still has clear gaps before production use:

- **Explicit registration instead of macros**: You call registration functions directly instead of writing attributes like `#[derive(GodotClass)]`.
- **Small default class set**: Default codegen emits 13 common classes (`Object`, `RefCounted`, `Resource`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Control`, `Sprite2D`, `Viewport`, `SceneTree`, `Engine`, and `MainLoop`), all 16 math types, 22 global enums, 102 utility functions, and 14 native struct descriptors. Pass `--all-classes` to `gdblood_codegen` to emit all 1,069 Godot `4.8` classes.
- **Single-precision (`float_64`) codecs only**: The C layer and codegen accept `double_64`, but `pkg/gdblood/variant.blood` only encodes `f32` math values right now.
- **One tested platform**: Tests currently cover only Linux `x86_64`. `hello_gdblood.gdextension` declares paths for Linux `arm64`, macOS, and Windows `x86_64`, none of which have test runs yet.
- **Small generated C file per extension**: Because of Blood `0.0.20` Foreign Function Interface (FFI) limits, each extension compiles a generated C11 callback forwarder (`hello_callbacks.c`). `gdblood_codegen --emit-callbacks` writes it for you.

## Go deeper

If you want to contribute, extend the bindings, or inspect the C Application Binary Interface (ABI) internals, read these docs:

- [Architecture](docs/ARCHITECTURE.md): Layer split, Blood `0.0.20` FFI limits, thread-local caches, and internal C11 microbenchmarks.
- [Code generation](docs/CODEGEN.md): `extension_api.json` sections, CLI flags, generated file counts, and Godot upgrade steps.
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
