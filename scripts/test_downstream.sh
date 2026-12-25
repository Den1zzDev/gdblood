#!/usr/bin/env bash
set -euo pipefail

# Smoke-tests consuming `gdblood` and `gdblood_sys` from an external workspace
# outside this repository (verifying package.blood, allow_ffi, header inclusion,
# and std.Unsafe-free dependency wiring on Blood 0.0.22+).

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BLOOD="${BLOOD:-blood}"
if ! command -v "$BLOOD" >/dev/null 2>&1 && [[ -x "$HOME/.blood/bin/blood" ]]; then
  BLOOD="$HOME/.blood/bin/blood"
fi

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT

mkdir -p "$TMPDIR/vendor" "$TMPDIR/downstream_ext"
cp -R "$ROOT/pkg/gdblood_sys" "$TMPDIR/vendor/gdblood_sys"
cp -R "$ROOT/pkg/gdblood" "$TMPDIR/vendor/gdblood"

cat > "$TMPDIR/workspace.blood" << 'EOF'
Workspace {
    members: [
        "vendor/gdblood_sys"
        "vendor/gdblood"
        "downstream_ext"
    ]
    toolchain: "0.0.22"
}
EOF

cat > "$TMPDIR/downstream_ext/package.blood" << 'EOF'
Package {
    name: "downstream_ext"
    deps: [
        Dep { name: "gdblood", allow_ffi: true }
        Dep { name: "gdblood_sys", allow_ffi: true }
    ]
}
EOF

cat > "$TMPDIR/downstream_ext/downstream_main.blood" << 'EOF'
namespace downstream_ext

pub fn check_bindings() -> bool {
    let v = gdblood.Vector2.new(3.0, 4.0)
    let len_ok = gdblood.GodotUtility.is_equal_approx(v.gd_length(), 5.0)
    let v2d = gdblood.Vector2d { x: 1.5, y: 2.5 }
    let buf: [u8; 16] = [0u8; 16]
    gdblood.encode_vector2_double64_into(mut buf, v2d)
    let out = gdblood.decode_vector2_double64(buf)
    len_ok && out.x == 1.5 && out.y == 2.5
}

pub fn check_runtime_containers() needs { gdblood_sys.GdExtensionDispatch } {
    let s = gdblood.GdStringName.from_str("Downstream")
    let _ = s.to_str()
    gdblood.GdStringName.release(move s)
    let v = gdblood.GdVariant.from_i64(42)
    let _ = v.as_i64()
    gdblood.GdVariant.release(move v)
}

test "downstream package consumes gdblood without std.Unsafe" {
    assert check_bindings()
}
EOF

(
    cd "$TMPDIR"
    "$BLOOD" check
    "$BLOOD" test
)

# Also verify one-command project scaffolding (`gdblood_cli.py new` + `build`).
SCAFFOLD_DIR="$TMPDIR/scaffold_game"
python3 "$ROOT/scripts/gdblood_cli.py" new "$SCAFFOLD_DIR" --name demo_ext --class DemoNode --parent Node2D
(
    cd "$SCAFFOLD_DIR"
    "$BLOOD" check
    "$BLOOD" test
)

echo "ok: downstream external consumption check passed"
