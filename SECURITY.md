# Security policy

Both Blood (`0.0.22`) and `gdblood` (`0.1.0`) are experimental pre-1.0 software. Do not use `gdblood` in security-sensitive production builds. Fixes land on `main` only, without backports to older snapshots.

## Reporting a vulnerability

Report memory safety issues, bounds bugs, or Application Binary Interface (ABI) confusion bugs privately:

1. Do not open a public issue or pull request.
2. Submit the report through GitHub Security Advisories or email `deniz@den1zz.dev`.
3. Include a description, reproduction steps, affected file paths, and a minimal proof of concept if you have one.
4. Wait for review and a coordinated fix before disclosing publicly.

## Security boundaries

### C ABI layer in `pkg/gdblood_sys`

`pkg/gdblood_sys/gdextension_dispatch.c` compiles with `-std=c11 -O2 -Wall -Wextra -Werror -fPIC` in both `float_64` and `-DREAL_T_IS_DOUBLE` modes directly against Godot's official `gdextension_interface.h`. A set of 118 `_Static_assert` checks locks `sizeof`, `_Alignof`, and field `offsetof` values against `pkg/gdblood_sys/gdextension_abi.blood` and Godot's header.

- Staged registration and signal-emission buffers enforce the fixed limit `GDBLOOD_MAX_STAGED_ARGS` (`16`).
- String copies into staged buffers enforce `GDBLOOD_MAX_NAME_BYTES` (`128`) and always NUL-terminate.
- C11 `<threads.h>` `tss_create` frees per-thread caches and interned `StringName` entries on worker-thread exit.
- Slot accessors (`gdblood_sys_slot_read_*`, `gdblood_sys_slot_write_*`, `gdblood_sys_slot_copy_in`, `gdblood_sys_slot_copy_out`) copy via `memcpy` to prevent unaligned accesses.
- `scripts/check_invariants.py` forbids `std.Unsafe` across `pkg/gdblood/` and `examples/`.

### Blood `cdylib` boundary contracts

- Linker version scripts in `blood build --emit cdylib` hide all non-`@export` symbols to avoid symbol collisions with Godot or other extensions.
- Generated `@export` entry wrappers check non-optional pointer parameters for `NULL` and aliasing. The generated C11 forwarder omits nullable unused Godot callback parameters or replaces them with a non-null sentinel pointer before calling Blood.
- `extern service` functions that can return `NULL` (such as `object_cast_to` and `object_get_instance_from_id`) return `Option<std.ffi.MutPtr<u8>>` because returning `NULL` as plain `MutPtr<u8>` traps inside Blood `0.0.22` `cdylib` builds.

## Known security gaps

- Per-instance raw byte buffers returned by `gdblood_sys_mem_alloc` depend on the extension keeping field offsets in `load_state` and `store_state` aligned with `INSTANCE_BUFFER_BYTES`.
- Upstream Blood `0.0.22` marks its cryptography (`std.crypto`, `std.hash` BLAKE3, `pkg/bls`, `pkg/jwt`, `pkg/kzg`, `pkg/merkle`, `pkg/secp256k1`) and Transport Layer Security (TLS) packages as unaudited and not for production. Treat the entire toolchain as experimental.
- Generated C11 forwarders call `blood_thread_enter()` once per foreign thread before entering Blood and forward any `blood_cdylib_last_trap()` record to Godot's error console via `gdblood_sys_report_trap()`. `examples/hello_gdblood` does not yet spawn a dedicated OS worker thread in its test scene.
- Blood traps do not unwind through C++. Generated forwarders inspect `blood_cdylib_last_trap`, `blood_last_trap_code`, and `blood_last_trap_msg` automatically after callbacks.
