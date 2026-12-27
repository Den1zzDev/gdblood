#!/usr/bin/env bash
set -euo pipefail

# Reproducible benchmark harness for gdblood (release cdylib size, codegen timing,
# and optional headless Godot 4.8 HelloSpinner simulation checksum/timing).

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BLOOD="${BLOOD:-blood}"
if ! command -v "$BLOOD" >/dev/null 2>&1 && [[ -x "$HOME/.blood/bin/blood" ]]; then
  BLOOD="$HOME/.blood/bin/blood"
fi

echo "== Toolchain =="
"$BLOOD" --version
clang --version | head -n 1

echo "== Build release hello_gdblood cdylib =="
mkdir -p examples/hello_gdblood/godot_project/bin
"$BLOOD" build hello_gdblood --release --opt 3 --lto thin --emit cdylib \
  -o examples/hello_gdblood/godot_project/bin/libhello_gdblood.so
ls -lh examples/hello_gdblood/godot_project/bin/libhello_gdblood.so
wc -c examples/hello_gdblood/godot_project/bin/libhello_gdblood.so

echo "== Codegen timing (default allowlist, --check, 3 runs) =="
for i in 1 2 3; do
    python3 -c '
import subprocess, time, sys
run_idx = sys.argv[1]
t0 = time.perf_counter()
subprocess.run(sys.argv[2:], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
dt = (time.perf_counter() - t0) * 1000.0
print(f"  run {run_idx}: {dt:.2f} ms")
' "$i" "$BLOOD" run gdblood_codegen.main -- --check third_party/godot/4.8-stable/extension_api.json pkg/gdblood/generated
done

if [[ -n "${GODOT:-}" ]] && [[ -x "${GODOT}" ]]; then
  echo "== Headless Godot 4.8 verification & sim_step benchmark =="
  "$GODOT" --headless --path examples/hello_gdblood/godot_project --quit-after 30
  bench_script="$(mktemp --suffix=.gd)"
  trap 'rm -f "$bench_script"' EXIT
  cat > "$bench_script" << 'GDSCRIPT'
extends SceneTree
func _init():
	var s = ClassDB.instantiate("HelloSpinner")
	var t0 = Time.get_ticks_usec()
	var checksum = 0.0
	for i in range(200):
		checksum += s.call("sim_step", 10000)
	var dt_ms = float(Time.get_ticks_usec() - t0) / 1000.0
	print("GDBLOOD_BENCH: 200x sim_step(10000) total=%.3f ms avg=%.4f ms/call checksum=%.14f" % [dt_ms, dt_ms / 200.0, checksum])
	s.free()
	quit(0)
GDSCRIPT
  "$GODOT" --headless --path examples/hello_gdblood/godot_project --script "$bench_script"
else
  echo "== Skipped Godot benchmark (set GODOT=/path/to/Godot_v4.8-stable_linux.x86_64) =="
fi
