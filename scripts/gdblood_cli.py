#!/usr/bin/env python3
"""Zero-dependency CLI to scaffold, build, verify, and sync gdblood Godot 4.8 projects.

Usage:
  ./scripts/gdblood_cli.py new <dir> [--name my_ext] [--class MyNode] [--parent Node2D] [--godot-project <path>]
  ./scripts/gdblood_cli.py build <dir> [--debug | --release | --all] [--regen-callbacks]
  ./scripts/gdblood_cli.py verify <dir> [--godot /path/to/godot]
  ./scripts/gdblood_cli.py sync <dir>
"""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
META_FILE = "gdblood.json"
DEFAULT_TOOLCHAIN = "0.0.22"


def find_blood() -> str:
    env_blood = os.environ.get("BLOOD")
    if env_blood and shutil.which(env_blood):
        return env_blood
    found = shutil.which("blood")
    if found:
        return found
    home_blood = pathlib.Path.home() / ".blood/bin/blood"
    if home_blood.is_file() and os.access(home_blood, os.X_OK):
        return str(home_blood)
    raise SystemExit("error: could not find `blood` executable (set BLOOD=/path/to/blood)")


def detect_platform(target_triple: str | None = None) -> tuple[str, str]:
    """Returns `(os_key, arch_key)` matching Godot's `.gdextension` tags."""
    if target_triple:
        t = target_triple.lower()
        os_key = "windows" if "windows" in t else ("macos" if ("apple" in t or "darwin" in t) else "linux")
        arch_key = "arm64" if ("aarch64" in t or "arm64" in t) else "x86_64"
        return os_key, arch_key
    sys_name = platform.system().lower()
    machine = platform.machine().lower()
    os_key = "windows" if "win" in sys_name else ("macos" if sys_name == "darwin" else "linux")
    arch_key = "arm64" if machine in ("arm64", "aarch64") else "x86_64"
    return os_key, arch_key


def shared_lib_filename(name: str, os_key: str, debug: bool) -> str:
    suffix = ".debug" if debug else ""
    if os_key == "windows":
        return f"{name}{suffix}.dll"
    if os_key == "macos":
        return f"lib{name}{suffix}.dylib"
    return f"lib{name}{suffix}.so"


def find_godot(explicit: str | None) -> str | None:
    candidates = [
        explicit,
        os.environ.get("GODOT"),
        shutil.which("godot"),
        shutil.which("godot4"),
        shutil.which("godot.exe"),
        str(pathlib.Path.home() / ".local/share/Ryko.GodotHub/godot-versions/4.8-stable/Godot_v4.8-stable_linux.x86_64"),
        "/Applications/Godot.app/Contents/MacOS/Godot",
        str(pathlib.Path.home() / "Applications/Godot.app/Contents/MacOS/Godot"),
    ]
    for c in candidates:
        if c and pathlib.Path(c).is_file() and os.access(c, os.X_OK):
            return c
    return None


def validate_snake(value: str, label: str) -> str:
    if not re.fullmatch(r"[a-z][a-z0-9_]*", value):
        raise SystemExit(f"error: {label} must be lowercase snake_case (got '{value}')")
    return value


def validate_class(value: str, label: str) -> str:
    if not re.fullmatch(r"[A-Z][A-Za-z0-9_]*", value):
        raise SystemExit(f"error: {label} must be PascalCase (got '{value}')")
    return value


def to_pascal(snake: str) -> str:
    return "".join(part.capitalize() for part in snake.split("_") if part)


def run(cmd: list[str], cwd: pathlib.Path) -> None:
    subprocess.run(cmd, cwd=cwd, check=True)


def vendor_runtime(project_dir: pathlib.Path) -> None:
    vendor_dir = project_dir / "vendor"
    vendor_dir.mkdir(parents=True, exist_ok=True)
    for pkg in ("gdblood_sys", "gdblood"):
        dst = vendor_dir / pkg
        if dst.exists():
            shutil.rmtree(dst)
        shutil.copytree(ROOT / "pkg" / pkg, dst)


def emit_minimal_callbacks(out_path: pathlib.Path, prefix: str, virtuals: str) -> None:
    blood = find_blood()
    run(
        [
            blood,
            "run",
            "gdblood_codegen.main",
            "--",
            "--emit-callbacks",
            str(out_path.resolve()),
            "--prefix",
            prefix,
            "--virtuals",
            virtuals,
            "--minimal",
        ],
        cwd=ROOT,
    )


def render_extension_blood(name: str, service_name: str, class_name: str, parent_name: str, prefix: str) -> str:
    return f"""namespace {name}

extern service {service_name} {{
    fn bootstrap(
        get_proc_address: std.ffi.MutPtr<u8>,
        library: std.ffi.MutPtr<u8>,
        r_initialization: std.ffi.MutPtr<u8>,
    ) -> u8 = "{prefix}_bootstrap"
}}

pub const CLASS_NAME: str = "{class_name}"
pub const PARENT_CLASS_NAME: str = "{parent_name}"
pub const CLASS_TAG: i64 = 1

pub const VIRTUAL_SLOT_READY: i32 = 1
pub const VIRTUAL_SLOT_PROCESS: i32 = 2

pub const METHOD_SET_SPEED: i64 = 1
pub const METHOD_GET_SPEED: i64 = 2
pub const METHOD_BOOST: i64 = 3
pub const METHOD_GET_ELAPSED: i64 = 4

// Fixed-layout per-instance state allocated via Godot's allocator.
pub const OFFSET_OWNER_PTR: u64 = 0
pub const OFFSET_SPEED: u64 = 8
pub const OFFSET_ELAPSED: u64 = 16
pub const INSTANCE_BUFFER_BYTES: u64 = 24
pub const DEFAULT_SPEED: f64 = 2.0

@export("{prefix}_library_init")
pub fn {prefix}_library_init(
    get_proc_address: std.ffi.MutPtr<u8>,
    library: std.ffi.MutPtr<u8>,
    r_initialization: std.ffi.MutPtr<u8>,
) -> u8 needs {{ {service_name} }} {{
    {service_name}.bootstrap(get_proc_address, library, r_initialization)
}}

@export("{prefix}_on_init")
pub fn {prefix}_on_init(level: i32) needs {{ gdblood_sys.GdExtensionDispatch }} {{
    if gdblood_sys.InitializationLevel.from_raw_tag(level) is .Some(.Scene) {{
        gdblood.register_class(gdblood.ClassRegistration {{
            class_name: CLASS_NAME
            parent_name: PARENT_CLASS_NAME
            class_tag: CLASS_TAG
        }})

        gdblood.begin_method(CLASS_NAME, "set_speed", METHOD_SET_SPEED, .None)
        gdblood.add_method_arg("speed", .Float)
        let _ = gdblood.finish_method_checked("{class_name}.set_speed")

        gdblood.begin_method(CLASS_NAME, "get_speed", METHOD_GET_SPEED, .Some(.Float))
        let _ = gdblood.finish_method_checked("{class_name}.get_speed")

        gdblood.begin_method(CLASS_NAME, "boost", METHOD_BOOST, .Some(.Float))
        gdblood.add_method_arg("multiplier", .Float)
        gdblood.add_method_default_f64(2.0)
        let _ = gdblood.finish_method_checked("{class_name}.boost")

        gdblood.begin_method(CLASS_NAME, "get_elapsed", METHOD_GET_ELAPSED, .Some(.Float))
        let _ = gdblood.finish_method_checked("{class_name}.get_elapsed")

        gdblood.register_exported_property(
            CLASS_NAME,
            "speed",
            .Float,
            gdblood.PROPERTY_HINT_RANGE.to_u32(),
            "0.0,100.0,0.1",
            "set_speed",
            "get_speed",
        )

        gdblood.begin_signal(CLASS_NAME, "boosted")
        gdblood.add_signal_arg("new_speed", .Float)
        let _ = gdblood.finish_signal_checked("{class_name}.boosted")

        let ver = gdblood.engine_version()
        gdblood.print_godot("{name}: registered {class_name} on Godot ${{ver.major}}.${{ver.minor}}.${{ver.patch}}")
    }}
}}

@export("{prefix}_on_deinit")
pub fn {prefix}_on_deinit(level: i32) needs {{ gdblood_sys.GdExtensionDispatch }} {{
    if gdblood_sys.InitializationLevel.from_raw_tag(level) is .Some(.Scene) {{
        gdblood.unregister_class(CLASS_NAME)
    }}
}}

@export("{prefix}_create_instance")
pub fn {prefix}_create_instance(
    class_tag: i64,
    notify_postinitialize: u8,
) -> std.ffi.MutPtr<u8> needs {{ gdblood_sys.GdExtensionDispatch }} {{
    let _ = class_tag
    let _ = notify_postinitialize
    let (owner, state_raw) = gdblood.construct_extension_instance(
        PARENT_CLASS_NAME,
        CLASS_NAME,
        INSTANCE_BUFFER_BYTES,
    )
    if state_raw.is_null() {{
        return std.ffi.MutPtr.null()
    }}
    gdblood.write_slot_ptr(state_raw, OFFSET_OWNER_PTR, owner)
    gdblood.write_slot_f64(state_raw, OFFSET_SPEED, DEFAULT_SPEED)
    gdblood.write_slot_f64(state_raw, OFFSET_ELAPSED, 0.0)
    owner
}}

@export("{prefix}_free_instance")
pub fn {prefix}_free_instance(
    class_tag: i64,
    instance: std.ffi.MutPtr<u8>,
) needs {{ gdblood_sys.GdExtensionDispatch }} {{
    let _ = class_tag
    gdblood.free_instance_buffer(instance)
}}

@export("{prefix}_set_property")
pub fn {prefix}_set_property(
    instance: std.ffi.MutPtr<u8>,
    name_sn: std.ffi.Ptr<u8>,
    value_var: std.ffi.Ptr<u8>,
) -> u8 needs {{ gdblood_sys.GdExtensionDispatch }} {{
    if instance.is_null() {{
        return 0
    }}
    if gdblood.string_name_ptr_equals(name_sn, "speed") {{
        gdblood.store_f64_from_variant(instance, OFFSET_SPEED, value_var)
        return 1
    }}
    0
}}

@export("{prefix}_get_property")
pub fn {prefix}_get_property(
    instance: std.ffi.MutPtr<u8>,
    name_sn: std.ffi.Ptr<u8>,
    ret_var: std.ffi.MutPtr<u8>,
) -> u8 needs {{ gdblood_sys.GdExtensionDispatch }} {{
    if instance.is_null() {{
        return 0
    }}
    if gdblood.string_name_ptr_equals(name_sn, "speed") {{
        gdblood.load_f64_into_variant(std.ffi.Ptr.as_const(instance), OFFSET_SPEED, ret_var)
        return 1
    }}
    0
}}

@export("{prefix}_select_virtual")
pub fn {prefix}_select_virtual(
    class_tag: i64,
    name_sn: std.ffi.Ptr<u8>,
    hash: u32,
) -> i32 needs {{ gdblood_sys.GdExtensionDispatch }} {{
    let _ = class_tag
    let _ = hash
    if gdblood.string_name_ptr_equals(name_sn, "_ready") {{
        return VIRTUAL_SLOT_READY
    }}
    if gdblood.string_name_ptr_equals(name_sn, "_process") {{
        return VIRTUAL_SLOT_PROCESS
    }}
    0
}}

@export("{prefix}_virtual_ready")
pub fn {prefix}_virtual_ready(
    instance: std.ffi.MutPtr<u8>,
    args: std.ffi.Ptr<u8>,
) needs {{ gdblood_sys.GdExtensionDispatch }} {{
    let _ = args
    if !instance.is_null() {{
        gdblood.print_godot("{class_name}._ready executed in Blood")
    }}
}}

@export("{prefix}_virtual_process")
pub fn {prefix}_virtual_process(
    instance: std.ffi.MutPtr<u8>,
    args: std.ffi.Ptr<u8>,
) needs {{ gdblood_sys.GdExtensionDispatch }} {{
    if instance.is_null() {{
        return
    }}
    let delta = gdblood.callback_arg_f64(args, 0)
    let speed = gdblood.read_slot_f64(instance, OFFSET_SPEED)
    let elapsed = gdblood.read_slot_f64(instance, OFFSET_ELAPSED) + delta
    gdblood.write_slot_f64(instance, OFFSET_ELAPSED, elapsed)
    let _ = speed
}}

@export("{prefix}_method_call")
pub fn {prefix}_method_call(
    method_tag: i64,
    instance: std.ffi.MutPtr<u8>,
    args: std.ffi.Ptr<u8>,
    arg_count: i64,
    ret_var: std.ffi.MutPtr<u8>,
) -> i32 needs {{ gdblood_sys.GdExtensionDispatch }} {{
    if instance.is_null() {{
        return gdblood_sys.CallErrorType.InstanceIsNull.to_raw_tag()
    }}
    if method_tag == METHOD_SET_SPEED {{
        if arg_count < 1 {{
            gdblood.set_call_error(0, .Float)
            return gdblood_sys.CallErrorType.TooFewArguments.to_raw_tag()
        }}
        gdblood.store_f64_from_variant(instance, OFFSET_SPEED, gdblood.callback_arg_ptr(args, 0))
        gdblood.write_variant_nil(ret_var)
        return gdblood_sys.CallErrorType.Ok.to_raw_tag()
    }}
    if method_tag == METHOD_GET_SPEED {{
        gdblood.load_f64_into_variant(std.ffi.Ptr.as_const(instance), OFFSET_SPEED, ret_var)
        return gdblood_sys.CallErrorType.Ok.to_raw_tag()
    }}
    if method_tag == METHOD_BOOST {{
        if arg_count < 1 {{
            gdblood.set_call_error(0, .Float)
            return gdblood_sys.CallErrorType.TooFewArguments.to_raw_tag()
        }}
        let mult = gdblood.read_variant_f64(gdblood.callback_arg_ptr(args, 0))
        let new_speed = gdblood.read_slot_f64(instance, OFFSET_SPEED) * mult
        gdblood.write_slot_f64(instance, OFFSET_SPEED, new_speed)
        let owner_raw = gdblood.read_slot_ptr(instance, OFFSET_OWNER_PTR)
        if !owner_raw.is_null() {{
            let _ = gdblood.emit_signal_f64(owner_raw, "boosted", new_speed)
        }}
        gdblood.write_variant_f64(ret_var, new_speed)
        return gdblood_sys.CallErrorType.Ok.to_raw_tag()
    }}
    if method_tag == METHOD_GET_ELAPSED {{
        gdblood.load_f64_into_variant(std.ffi.Ptr.as_const(instance), OFFSET_ELAPSED, ret_var)
        return gdblood_sys.CallErrorType.Ok.to_raw_tag()
    }}
    gdblood_sys.CallErrorType.InvalidMethod.to_raw_tag()
}}

test "extension state buffer layout stays bounded" {{
    assert OFFSET_ELAPSED + 8 == INSTANCE_BUFFER_BYTES
}}
"""


def cmd_new(args: argparse.Namespace) -> int:
    project_dir = pathlib.Path(args.dir).resolve()
    name = validate_snake(args.name, "--name")
    class_name = validate_class(args.class_name, "--class")
    parent_name = validate_class(args.parent, "--parent")
    prefix = f"gdblood_{name}"
    service_name = f"{to_pascal(name)}Callbacks"

    ext_dir = project_dir / name
    if ext_dir.exists() and any(ext_dir.iterdir()):
        raise SystemExit(f"error: extension directory already exists and is not empty: {ext_dir}")

    if args.godot_project:
        godot_dir = pathlib.Path(args.godot_project).resolve()
        godot_dir.mkdir(parents=True, exist_ok=True)
        write_sample_scene = False
    else:
        godot_dir = project_dir / "godot_project"
        godot_dir.mkdir(parents=True, exist_ok=True)
        write_sample_scene = True

    (godot_dir / "bin").mkdir(parents=True, exist_ok=True)
    ext_dir.mkdir(parents=True, exist_ok=True)

    print(f"gdblood: vendoring runtime into {project_dir / 'vendor'}")
    vendor_runtime(project_dir)

    (project_dir / "workspace.blood").write_text(
        f"""Workspace {{
    members: [
        "vendor/gdblood_sys"
        "vendor/gdblood"
        "{name}"
    ]
    toolchain: "{DEFAULT_TOOLCHAIN}"
}}
""",
        encoding="utf-8",
    )

    (ext_dir / "package.blood").write_text(
        f"""Package {{
    name: "{name}"
    deps: [
        Dep {{
            name: "gdblood"
            allow_ffi: true
        }}
        Dep {{
            name: "gdblood_sys"
            allow_ffi: true
        }}
    ]
    ffi: Ffi {{
        symbols: [
            "gdblood_sys_*"
            "{prefix}_*"
        ]
        common: Link {{
            c_sources: ["{name}_callbacks.c"]
            c_flags: ["-std=c11", "-Wall", "-Wextra", "-fPIC"]
        }}
    }}
}}
""",
        encoding="utf-8",
    )

    print(f"gdblood: generating minimal C11 callback forwarder ({name}_callbacks.c)")
    emit_minimal_callbacks(ext_dir / f"{name}_callbacks.c", prefix, "_ready,_process")

    (ext_dir / "extension_entry.blood").write_text(
        render_extension_blood(name, service_name, class_name, parent_name, prefix),
        encoding="utf-8",
    )

    gdext_path = godot_dir / f"{name}.gdextension"
    gdext_path.write_text(
        f"""[configuration]

entry_symbol = "{prefix}_library_init"
compatibility_minimum = "4.8"
; Uses --minimal callback forwarder (no recreate_instance). Remove --minimal and export
; full lifecycle callbacks before enabling reloadable = true.
reloadable = false

[libraries]

; Linux (x86_64 tested in CI; arm64 cross-platform ready)
linux.debug.x86_64 = "res://bin/lib{name}.debug.so"
linux.release.x86_64 = "res://bin/lib{name}.so"
linux.debug.arm64 = "res://bin/lib{name}.debug.so"
linux.release.arm64 = "res://bin/lib{name}.so"

; macOS (universal / arm64 / x86_64; C11 dispatch tested on macOS CI)
macos.debug = "res://bin/lib{name}.debug.dylib"
macos.release = "res://bin/lib{name}.dylib"

; Windows (x86_64 / arm64; C11 dispatch tested on Windows CI)
windows.debug.x86_64 = "res://bin/{name}.debug.dll"
windows.release.x86_64 = "res://bin/{name}.dll"
windows.debug.arm64 = "res://bin/{name}.debug.dll"
windows.release.arm64 = "res://bin/{name}.dll"
""",
        encoding="utf-8",
    )

    # Pre-register the extension in .godot/extension_list.cfg so Godot 4.8 loads it
    # during startup rather than mid-scan on first --import (avoids a Godot 4.8 shutdown crash).
    ext_list_path = godot_dir / ".godot/extension_list.cfg"
    ext_list_path.parent.mkdir(parents=True, exist_ok=True)
    ext_entry = f"res://{name}.gdextension"
    existing_entries = (
        ext_list_path.read_text(encoding="utf-8").splitlines()
        if ext_list_path.is_file()
        else []
    )
    if ext_entry not in existing_entries:
        existing_entries.append(ext_entry)
        ext_list_path.write_text("\n".join(existing_entries) + "\n", encoding="utf-8")

    if write_sample_scene:
        (godot_dir / "project.godot").write_text(
            f"""; Engine configuration file.
config_version=5

[application]

config/name="{class_name} Demo"
run/main_scene="res://main.tscn"
config/features=PackedStringArray("4.8")
""",
            encoding="utf-8",
        )
        (godot_dir / "main.tscn").write_text(
            f"""[gd_scene load_steps=2 format=3]

[ext_resource type="Script" path="res://main.gd" id="1_main"]

[node name="Main" type="{parent_name}"]
script = ExtResource("1_main")
""",
            encoding="utf-8",
        )
        (godot_dir / "main.gd").write_text(
            f"""extends {parent_name}

var _node: {parent_name}
var _boosted := false
var _frames := 0


func _on_boosted(new_speed: float) -> void:
\t_boosted = is_equal_approx(new_speed, 5.0)


func _ready() -> void:
\t_node = ClassDB.instantiate("{class_name}")
\t_node.connect("boosted", _on_boosted)
\tadd_child(_node)
\tvar boosted: float = _node.call("boost", 2.5)
\tif not is_equal_approx(boosted, 5.0) or not _boosted:
\t\tprinterr("GDBLOOD_STARTER_FAIL: boost returned %s" % boosted)
\t\tget_tree().quit(1)


func _process(_delta: float) -> void:
\t_frames += 1
\tif _frames >= 5:
\t\tvar elapsed: float = _node.call("get_elapsed")
\t\tif elapsed <= 0.0:
\t\t\tprinterr("GDBLOOD_STARTER_FAIL: elapsed=%s" % elapsed)
\t\t\tget_tree().quit(1)
\t\t\treturn
\t\tprint("GDBLOOD_STARTER_PASS: class={class_name} speed=%s elapsed=%.4f" % [_node.get("speed"), elapsed])
\t\t_node.queue_free()
\t\tget_tree().quit(0)
""",
            encoding="utf-8",
        )

    meta = {
        "name": name,
        "prefix": prefix,
        "class_name": class_name,
        "parent_name": parent_name,
        "virtuals": "_ready,_process",
        "minimal": True,
        "godot_project": str(godot_dir.relative_to(project_dir))
        if godot_dir.is_relative_to(project_dir)
        else str(godot_dir),
    }
    (project_dir / META_FILE).write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")

    (project_dir / "README.md").write_text(
        f"""# {class_name} (`gdblood` extension)

Generated by `gdblood_cli.py`.

## Build

```sh
{ROOT / 'scripts/gdblood_cli.py'} build .
```

## Verify in headless Godot `4.8`

```sh
{ROOT / 'scripts/gdblood_cli.py'} verify .
```

## Update vendored `gdblood` runtime

```sh
{ROOT / 'scripts/gdblood_cli.py'} sync .
```

Then open `{godot_dir / 'project.godot'}` in Godot `4.8`.
""",
        encoding="utf-8",
    )

    print(f"ok: created gdblood project at {project_dir}")
    print(f"next: {ROOT / 'scripts/gdblood_cli.py'} verify {project_dir}")
    return 0


def load_meta(project_dir: pathlib.Path) -> dict:
    meta_path = project_dir / META_FILE
    if not meta_path.is_file():
        raise SystemExit(f"error: missing {meta_path} (is this a gdblood project created by `new`?)")
    return json.loads(meta_path.read_text(encoding="utf-8"))


def resolve_godot_dir(project_dir: pathlib.Path, meta: dict) -> pathlib.Path:
    raw = pathlib.Path(meta["godot_project"])
    return raw if raw.is_absolute() else (project_dir / raw)


def cmd_build(args: argparse.Namespace) -> int:
    project_dir = pathlib.Path(args.dir).resolve()
    meta = load_meta(project_dir)
    name = meta["name"]
    godot_dir = resolve_godot_dir(project_dir, meta)
    bin_dir = godot_dir / "bin"
    bin_dir.mkdir(parents=True, exist_ok=True)

    if args.regen_callbacks:
        cb_path = project_dir / name / f"{name}_callbacks.c"
        emit_minimal_callbacks(cb_path, meta["prefix"], meta.get("virtuals", "_ready,_process"))

    blood = find_blood()
    target = getattr(args, "target", None)
    os_key, _arch_key = detect_platform(target)
    extra_target = ["--target", target] if target else []
    mode = "all"
    if args.debug:
        mode = "debug"
    elif args.release:
        mode = "release"

    if mode in ("debug", "all"):
        out_debug = bin_dir / shared_lib_filename(name, os_key, debug=True)
        run(
            [blood, "build", name, "--dev", "--emit", "cdylib", *extra_target, "-o", str(out_debug)],
            cwd=project_dir,
        )
    if mode in ("release", "all"):
        out_rel = bin_dir / shared_lib_filename(name, os_key, debug=False)
        run(
            [
                blood, "build", name, "--release", "--opt", "3", "--lto", "thin",
                "--emit", "cdylib", *extra_target, "-o", str(out_rel),
            ],
            cwd=project_dir,
        )
    print(f"ok: built {name} ({mode}, {os_key}) -> {bin_dir}")
    return 0


def cmd_verify(args: argparse.Namespace) -> int:
    project_dir = pathlib.Path(args.dir).resolve()
    meta = load_meta(project_dir)
    blood = find_blood()
    run([blood, "check"], cwd=project_dir)
    run([blood, "test"], cwd=project_dir)
    build_args = argparse.Namespace(dir=str(project_dir), debug=False, release=False, all=True, regen_callbacks=False)
    cmd_build(build_args)

    godot = find_godot(args.godot)
    if not godot:
        print("note: skipped headless Godot run (set GODOT=/path/to/Godot_v4.8-stable_linux.x86_64)")
        return 0
    godot_dir = resolve_godot_dir(project_dir, meta)
    run([godot, "--headless", "--import", "--path", str(godot_dir)], cwd=project_dir)
    run([godot, "--headless", "--path", str(godot_dir), "--quit-after", "30"], cwd=project_dir)
    print(f"ok: verified {meta['name']} in Godot 4.8")
    return 0


def cmd_sync(args: argparse.Namespace) -> int:
    project_dir = pathlib.Path(args.dir).resolve()
    _ = load_meta(project_dir)
    vendor_runtime(project_dir)
    print(f"ok: synced vendor/gdblood and vendor/gdblood_sys into {project_dir}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Scaffold, build, verify, and sync gdblood Godot 4.8 projects.")
    sub = parser.add_subparsers(dest="command", required=True)

    p_new = sub.add_parser("new", help="Create a ready-to-run gdblood + Godot 4.8 project (or attach to an existing Godot project)")
    p_new.add_argument("dir", help="Output directory for the Blood workspace")
    p_new.add_argument("--name", default="my_ext", help="Extension package name (snake_case, default: my_ext)")
    p_new.add_argument("--class", dest="class_name", default="MyBloodNode", help="Godot class name (PascalCase)")
    p_new.add_argument("--parent", default="Node2D", help="Parent Godot class (default: Node2D)")
    p_new.add_argument("--godot-project", default=None, help="Attach to an existing Godot 4.8 project directory")
    p_new.set_defaults(func=cmd_new)

    p_build = sub.add_parser("build", help="Build debug and/or release cdylibs into godot_project/bin/")
    p_build.add_argument("dir", help="gdblood project directory")
    grp = p_build.add_mutually_exclusive_group()
    grp.add_argument("--debug", action="store_true", help="Build --dev debug library only")
    grp.add_argument("--release", action="store_true", help="Build --release optimized library only")
    grp.add_argument("--all", action="store_true", help="Build both debug and release libraries (default)")
    p_build.add_argument("--regen-callbacks", action="store_true", help="Regenerate *_callbacks.c before building")
    p_build.add_argument("--target", default=None, help="Optional LLVM target triple passed to `blood build --target`")
    p_build.set_defaults(func=cmd_build)

    p_verify = sub.add_parser("verify", help="Run blood check/test, build, and headless Godot 4.8 verification")
    p_verify.add_argument("dir", help="gdblood project directory")
    p_verify.add_argument("--godot", default=None, help="Path to Godot 4.8 binary")
    p_verify.set_defaults(func=cmd_verify)

    p_sync = sub.add_parser("sync", help="Update vendored gdblood packages from this checkout")
    p_sync.add_argument("dir", help="gdblood project directory")
    p_sync.set_defaults(func=cmd_sync)

    parsed = parser.parse_args()
    return parsed.func(parsed)


if __name__ == "__main__":
    raise SystemExit(main())
