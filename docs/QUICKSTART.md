# Quickstart: use `gdblood` in a Godot `4.8` project

## Fastest path (one command)

Create a complete Godot `4.8` + Blood project with a working custom node (`_ready`, `_process`, exported `speed` property, `boost` method, and `boosted` signal):

```sh
./scripts/gdblood_cli.py new ../my_game --name my_ext --class PlayerMover --parent Node2D
./scripts/gdblood_cli.py verify ../my_game
```

Or attach a Blood extension directly to an **existing** Godot `4.8` project:

```sh
./scripts/gdblood_cli.py new ../my_game_blood --name my_ext --class PlayerMover --godot-project ../my_existing_godot_project
./scripts/gdblood_cli.py build ../my_game_blood
```

`gdblood_cli.py` handles:

- Vendoring `gdblood` and `gdblood_sys` into `vendor/` (and updating them later with `./scripts/gdblood_cli.py sync <dir>`)
- Generating a `--minimal` C11 callback forwarder (`<name>_callbacks.c`) so your Blood extension only exports **8 core callbacks** instead of 22
- Writing `workspace.blood`, `<name>/package.blood`, `<name>/extension_entry.blood`, and `<name>.gdextension`
- Building both debug (`--dev`) and release (`--release --opt 3 --lto thin`) `.so` files into `bin/`
- Running `blood check`, `blood test`, and headless Godot `4.8` verification (`verify` auto-detects `GODOT`, `godot`, `godot4`, and GodotHub `4.8-stable` installs)

## Manual setup (full callback set)

Use the manual path when you need hot-reload (`reloadable = true`), custom `to_string`, `property_can_revert`, `get_property_list`, `validate_property`, `reference`/`unreference`, or `method_ptrcall`.

## 1. Prerequisites

- Blood `0.0.22` or later (`blood --version`)
- Clang `16` or later (`clang --version`)
- Python 3
- Godot `4.8.stable` (Linux `x86_64`)

## 2. Create a package depending on `gdblood`

Create `my_ext/package.blood`:

```blood
Package {
    name: "my_ext"
    deps: [
        Dep { name: "gdblood", allow_ffi: true }
        Dep { name: "gdblood_sys", allow_ffi: true }
    ]
    ffi: Ffi {
        symbols: ["gdblood_sys_*", "my_ext_*"]
        common: Link {
            c_sources: ["my_ext_callbacks.c"]
            c_flags: ["-std=c11", "-Wall", "-Wextra", "-fPIC"]
        }
    }
}
```

## 3. Generate the C11 callback forwarder

Use `gdblood_codegen --emit-callbacks` so your forwarder matches `pkg/gdblood_sys/gdextension_callbacks.h`, registers foreign Godot worker threads via `blood_thread_enter`, and reports Blood traps via `gdblood_sys_report_trap`:

```sh
blood run gdblood_codegen.main -- \
  --emit-callbacks my_ext/my_ext_callbacks.c \
  --prefix my_ext \
  --virtuals _ready,_process
```

For virtuals that write a return value (such as `_get_minimum_size` or `_has_point`), append `:ret`:

```sh
--virtuals _ready,_process,_get_minimum_size:ret
```

Add `--virtual-with-data` if you also export `my_ext_get_virtual_call_data` and `my_ext_call_virtual_with_data`.

## 4. Register a class and export the entry point

In `my_ext/extension_entry.blood`:

- Declare `extern service MyExtCallbacks { fn bootstrap(...) -> u8 = "my_ext_bootstrap" }`.
- Export `my_ext_library_init`, `my_ext_on_init`, `my_ext_on_deinit`, and the instance/property/virtual/method callbacks listed in your generated `my_ext_callbacks.c`.
- Inside `my_ext_on_init` (at `InitializationLevel.Scene`), check `gdblood.is_single_precision_abi()`, call `gdblood.register_class(...)`, bind methods (`begin_method` / `add_method_arg` / `finish_method_checked`), properties, and signals.
- Keep your per-instance state in a flat `@repr(C)` struct allocated via `gdblood.alloc_instance_buffer` and freed with `gdblood.free_instance_buffer`, or store movable Blood values in `gdblood.InstanceSlotTable<T>`.

See [`examples/hello_gdblood/hello_spinner_node.blood`](../examples/hello_gdblood/hello_spinner_node.blood) and [`examples/hello_gdblood/extension_entry.blood`](../examples/hello_gdblood/extension_entry.blood) for a complete working reference.

## 5. Build debug and release libraries

```sh
mkdir -p my_godot_project/bin
blood build my_ext --dev --emit cdylib \
  -o my_godot_project/bin/libmy_ext.debug.so
blood build my_ext --release --opt 3 --lto thin --emit cdylib \
  -o my_godot_project/bin/libmy_ext.so
```

## 6. Wire the `.gdextension` file

```ini
[configuration]
entry_symbol = "my_ext_library_init"
compatibility_minimum = "4.8"
reloadable = true

[libraries]
linux.debug.x86_64 = "res://bin/libmy_ext.debug.so"
linux.release.x86_64 = "res://bin/libmy_ext.so"
```

Open `my_godot_project/project.godot` in Godot `4.8` or run headless verification:

```sh
/path/to/Godot_v4.8-stable_linux.x86_64 --headless --import --path my_godot_project
/path/to/Godot_v4.8-stable_linux.x86_64 --headless --path my_godot_project --quit-after 30
```
