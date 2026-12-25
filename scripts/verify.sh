#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

echo "[1/9] Repository invariants"
python3 scripts/check_invariants.py

echo "[2/9] Compile C11 dispatch shim (float_64 & double_64) & forwarder with -Werror"
clang -std=c11 -O2 -Wall -Wextra -Werror -fPIC \
  -Ipkg/gdblood_sys \
  -Ipkg/gdblood_sys/godot_headers \
  -c pkg/gdblood_sys/gdextension_dispatch.c \
  -o /tmp/gdextension_dispatch.o
clang -std=c11 -O2 -Wall -Wextra -Werror -fPIC \
  -DREAL_T_IS_DOUBLE \
  -Ipkg/gdblood_sys \
  -Ipkg/gdblood_sys/godot_headers \
  -c pkg/gdblood_sys/gdextension_dispatch.c \
  -o /tmp/gdextension_dispatch_double.o
clang -std=c11 -O2 -Wall -Wextra -Werror -fPIC \
  -c examples/hello_gdblood/hello_callbacks.c \
  -o /tmp/hello_callbacks.o

echo "[3/9] Compile & run C11 dispatch mock tests (ASan + UBSan)"
clang -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
  -Ipkg/gdblood_sys \
  -Ipkg/gdblood_sys/godot_headers \
  pkg/gdblood_sys/gdextension_dispatch.c \
  pkg/gdblood_sys/tests/dispatch_mock_test.c \
  -lm \
  -o /tmp/gdblood_dispatch_mock_test
/tmp/gdblood_dispatch_mock_test

BLOOD="${BLOOD:-blood}"
if ! command -v "$BLOOD" >/dev/null 2>&1 && [[ -x "$HOME/.blood/bin/blood" ]]; then
  BLOOD="$HOME/.blood/bin/blood"
fi

echo "[4/9] Check generated bindings & callback forwarder for drift"
"$BLOOD" run gdblood_codegen.main -- --check third_party/godot/4.8-stable/extension_api.json pkg/gdblood/generated
"$BLOOD" run gdblood_codegen.main -- --check --emit-callbacks examples/hello_gdblood/hello_callbacks.c --prefix gdblood_hello --virtuals _ready,_process

echo "[5/9] Blood check, lint, and test"
"$BLOOD" check
"$BLOOD" lint
"$BLOOD" test

echo "[6/9] Build optimized release and real dev/debug hello_gdblood cdylibs"
mkdir -p examples/hello_gdblood/godot_project/bin
"$BLOOD" build hello_gdblood \
  --release --opt 3 --lto thin \
  --emit cdylib \
  -o examples/hello_gdblood/godot_project/bin/libhello_gdblood.so
"$BLOOD" build hello_gdblood \
  --dev \
  --emit cdylib \
  -o examples/hello_gdblood/godot_project/bin/libhello_gdblood.debug.so

echo "[7/9] Compile C11 dispatch shim with forced pthread TLS fallback (-Werror)"
clang -std=c11 -O2 -Wall -Wextra -Werror -fPIC \
  -U__STDC_NO_THREADS__ -D__STDC_NO_THREADS__=1 \
  -Ipkg/gdblood_sys \
  -Ipkg/gdblood_sys/godot_headers \
  -c pkg/gdblood_sys/gdextension_dispatch.c \
  -o /tmp/gdextension_dispatch_pthread.o

echo "[8/9] Test external downstream package consumption"
./scripts/test_downstream.sh

if [[ -n "${GODOT:-}" ]] && [[ -x "${GODOT}" ]]; then
  echo "[9/9] Run Godot 4.8 headless verifier"
  mkdir -p examples/hello_gdblood/godot_project/.godot
  if ! grep -qxF "res://hello_gdblood.gdextension" examples/hello_gdblood/godot_project/.godot/extension_list.cfg 2>/dev/null; then
    echo "res://hello_gdblood.gdextension" >> examples/hello_gdblood/godot_project/.godot/extension_list.cfg
  fi
  "$GODOT" --headless --import --path examples/hello_gdblood/godot_project
  "$GODOT" --headless --path examples/hello_gdblood/godot_project --quit-after 30
else
  echo "[9/9] Skipped Godot 4.8 headless run (set GODOT=/path/to/Godot_v4.8-stable_linux.x86_64)"
fi

echo "ok: gdblood verification gate passed"
