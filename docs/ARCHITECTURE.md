# Architecture

`gdblood` uses the same three-layer design as `godot-rust` (`gdext`), adapted to Blood `0.0.22` package, Foreign Function Interface (FFI), and ownership rules. Each layer keeps Godot's C Application Binary Interface (ABI) isolated from game code.

## Layer boundaries

The diagram shows how calls flow from an extension into Godot `4.8` without `godot-cpp` or any C++ code.

```text
hello_gdblood (extension and game code)
        |
        v
gdblood (typed handles, registration APIs, generated Godot 4.8 bindings)
        |
        v
gdblood_sys (extern service GdExtensionDispatch and gdextension_dispatch.c)
        |
        v
Godot 4.8 C ABI (gdextension_interface.h and GDExtensionClassCreationInfo6)
```

## Why `gdblood_sys` keeps a C11 dispatch file

Godot `4.8` exposes 179 `GDExtensionInterface*` typedefs in `gdextension_interface.h` (the `GetProcAddress` loader plus 178 runtime function pointers) and passes C structs up to 160 B across the ABI. Four Blood `0.0.22` limits prevent implementing all of `gdblood_sys` in pure Blood today (upstream [`anomalyco/blood#346`](https://github.com/anomalyco/blood/issues/346) is fixed in Blood `0.0.21` by PR [`#549`](https://github.com/anomalyco/blood/pull/549), while [`anomalyco/blood#347`](https://github.com/anomalyco/blood/issues/347) remains open):

1. `@export` functions can only list `extern service` items without `@indirect` in their `needs` row, and `std.ffi.CFn<F>` exposes no call operation.
2. Blood cannot take raw function-pointer addresses of `@export` or `@c_fn` symbols to fill C callback tables, because `service_wiring` rejects them as values.
3. Blood provides no mutable global variables or user thread-local storage to hold the function pointers returned by `get_proc_address`.
4. Package manifests restrict `include_dirs` to paths inside the declaring package, so `pkg/gdblood_sys/godot_headers/gdextension_interface.h` stores a verbatim copy of `third_party/godot/4.8-stable/gdextension_interface.h`.

*(Alignment-safe memory, pointer-array, and slot accessors live in `pkg/gdblood_sys/gdextension_dispatch.c` rather than pure Blood using `std.Unsafe`: Blood `0.0.22` forbids external dependencies from holding `.Unsafe`, so keeping them in C11 lets downstream apps depend on `gdblood` without triggering `service_wiring` rejections.)*

To match Godot's exact layout and calling conventions, `pkg/gdblood_sys/gdextension_dispatch.c` compiles against the official header with `-std=c11 -O3 -Wall -Wextra -fPIC` in package builds (the verification gate also compiles it with `-O2 -Werror` for `float_64`, `REAL_T_IS_DOUBLE`, and forced pthread TLS fallback). `gdextension_dispatch.h` wraps its prototypes in `#pragma GCC visibility push(hidden)` on GCC/Clang (and guards `_Thread_local` / visibility for MSVC) so Blood calls stay direct inside the shared object. It loads 84 of the 178 runtime procs (64 named `gdblood_load_symbol` calls and 20 `packed_*` operator-index procs). It defines 363 unique `gdblood_sys_*` C symbols; `pkg/gdblood_sys/gdextension_interface.blood` wraps them in 396 `extern service` Blood declarations because some symbols have extra `@ptr` slice aliases.

## Verified `@repr(C)` ABI mirrors

`pkg/gdblood_sys/gdextension_abi.blood` defines pure-Blood `@repr(C)` mirrors for 8 core Godot structs (`GdExtensionCallError`, `GdExtensionInstanceBindingCallbacks`, `GdExtensionPropertyInfo`, `GdExtensionClassCreationInfo6`, `GdExtensionClassMethodInfo`, `GdExtensionMethodInfo`, `GdExtensionInitialization`, and `GdExtensionGodotVersion2`). It also defines `MethodArgumentMetadata` and 9 raw handle types (`RawGodotString`, `RawStringName`, `RawNodePath`, `RawArray`, `RawDictionary`, `RawCallable`, `RawSignal`, `RawPackedArray`, and `RawVariant`).

Two independent checks lock those layouts against Godot's official header:

- Blood unit tests in `pkg/gdblood_sys/gdextension_abi.blood` verify `std.mem.size_of` and `std.mem.align_of` for all 8 core structs and 9 handle types.
- 118 C11 `_Static_assert` checks in `pkg/gdblood_sys/gdextension_dispatch.c` verify `sizeof`, `_Alignof`, and every field `offsetof` on those 8 core structs plus `float_64` and `double_64` math, handle, and `Variant` sizes when compiled with or without `-DREAL_T_IS_DOUBLE`.

## Blood `cdylib` boundary contracts

Blood `cdylib` builds enforce three rules at the C boundary:

- **Symbol visibility**: The linker version script hides all symbols except `@export` items. Extension entry points such as `gdblood_hello_library_init` must use `@export(...)` in Blood and call the generated C bootstrapper, which registers callback pointers with `gdblood_sys_init`.
- **Non-null and disjoint pointers**: Generated `@export` wrappers trap with `assertion_failed` if a non-optional pointer parameter is `NULL` or aliases a writable parameter. The generated C forwarder omits unused nullable Godot pointers (`args` for 0-argument calls, `ret` for `void` virtuals) or substitutes a non-null sentinel pointer before calling Blood.
- **Nullable pointer returns**: Returning `NULL` from an `extern service` function typed `-> std.ffi.MutPtr<u8>` traps inside Blood `0.0.22` `cdylib` builds. Functions that can return `NULL` (including `object_cast_to`, `object_cast_to_class_slot`, and `object_get_instance_from_id`) return `Option<std.ffi.MutPtr<u8>>` so `NULL` maps to `.None`.

## Zero-copy buffers, linear handles, and instance state

`gdblood` avoids `std.Unsafe` and cuts unnecessary allocations using these patterns:

- **Single-pointer `@ptr` buffers**: `extern service GdExtensionDispatch` annotates slice parameters with `@ptr [u8]` and `@ptr mut [u8]` so Blood slices and `Bytes` pass to C directly.
- **Zero-copy strings**: Runtime, codegen, and example code slice strings via `let b: [u8] = s` rather than `std.bytes.of_str(s)` (`0` calls remain in `pkg/gdblood/` and `examples/`). Hot zero-argument string returns copy directly into a caller stack buffer (`ptrcall_slot_string_0_into_fast`), and cold Godot UTF-8 reads fall back to a single `Bytes.zeroed` buffer.
- **Inline handles**: `GdString`, `GdVariant`, `GdArray`, `GdDictionary`, and `GdPackedArray` are inline fixed-size `@repr(C)` byte structs (8/40/8/8/24 B, 8-byte aligned) with zero hidden heap headers; `GdRef<T>` remains a linear owning handle.
- **Pure-Blood math & utilities**: `pkg/gdblood/godot_math.blood` implements all 167 emitted const math methods (`Vector2`, `Rect2`, `Vector3`, `Transform2D`, `Quaternion`, `Color`) and 68 of 102 `GodotUtility` functions in pure Blood with `@inline` and zero `needs { GdExtensionDispatch }`, eliminating 128-byte stack buffer marshaling and C-ABI crossings for math-heavy gameplay code.
- **Linear ownership types**: `gdblood.GdRef<T>` and the container handles enforce explicit `release` or ownership transfer, so the compiler rejects leaked handles.
- **Single-crossing C fast paths**: Generated method/utility/builtin calls select direct `*_fast` C helpers when signatures match, fused `variant_load_slot_*`/`variant_store_slot_*` helpers handle property slot conversions, fused `ptr_array_read_{f64,i64,ptr}` helpers cut callback argument reads from two crossings to one, and direct container/signal helpers avoid temporary `Variant` handles. Staged fallback paths remain for uncommon signatures. Because Godot `4.8`'s `classdb_construct_object3("RefCounted")` starts with `ref_count() == 1`, `GdRef.construct` calls `init_ref()` only when `ref_count() == 0`. `gdextension_dispatch.c` resolves the four `mb_ref_*` method binds lazily on first use because `ClassDB` may not expose `RefCounted` during `library_init`.

For per-instance data, `gdblood_hello_create_instance` allocates a 56 B `@repr(C)`-matched buffer via Godot's `mem_alloc2`. It checks both `owner` and `state_raw` for `NULL`, destroys `owner` if allocation fails, initializes `HelloSpinnerState`, and attaches it with `object_set_instance`. `encode_into`/`decode` and `load_state`/`store_state` use stack buffers and copy all 56 B in one C call (`slot_copy_out`/`slot_copy_in`), with zero per-update heap allocation; `gdblood_hello_free_instance` frees the buffer with `mem_free2`.

If you prefer storing movable Blood values without manual byte offsets, use `gdblood.InstanceSlotTable<T>`. It reuses freed slots in O(1) via a free list and encodes handles as `(generation << 32) | (index + 1)` using a 32-bit `@overflow(wrap)` counter to reject stale handles. A `@budget(max_heap_allocs: 0)` test verifies zero allocations during steady-state reuse.

## Thread-local caches and dense slot arrays

`gdblood_tls_state_t` keeps lookup tables per thread to avoid locking, fixed-cap thrashing, and worker-thread memory leaks:

- **Dynamic hash tables**: Open-addressed power-of-2 tables store `MethodBind*` pointers (`mb_entries`, starting at 1,024 slots) and interned `StringName` values (`sn_entries`, starting at 256 slots). Both grow up to `1 << 20` entries at a 70% load factor and invalidate via an epoch counter on re-initialization or `CORE` deinitialization.
- **Dense slot arrays**: Flat arrays (`mb_slots`, `class_tag_slots`, `util_slots`, `builtin_slots`, up to `1 << 18` entries) let generated `ptrcall_slot_*`, `cast_to_class_slot`, `utility_call_begin_slot`, and `builtin_call_begin_slot` code index directly in O(1).
- **Automatic cleanup**: Uses C11 `<threads.h>` `tss_create` when available, with POSIX `pthread_key_create` fallback (for toolchains without `<threads.h>` such as Apple Clang/macOS) and Win32 `FlsAlloc` fallback on Windows to free per-thread caches, interned `StringName` entries, and heap UTF-8 buffers when a worker thread exits. `gdblood_sys_tls_cleanup_mode()` reports the active backend.

## Staged registration, signals, and dispatch calls

To avoid building raw `const uint8_t **` or `const void **` arrays in Blood, `gdextension_dispatch.c` exposes `_Thread_local` begin, add, and commit functions:

- **Class registration and metadata**: `register_class_ex` (with `icon_path`), `prop_list_*`, `method_spec_begin`, `method_spec_set_return_class`, `method_spec_set_return_metadata`, `method_spec_set_last_arg_metadata`, `method_spec_add_arg`, `method_spec_add_arg_ex`, `method_spec_add_default_*`, `method_spec_commit`, and `register_property_ex` (with `prop_class_name`).
- **Signals**: `signal_spec_begin`, `signal_spec_add_arg`, `signal_spec_add_arg_ex`, `signal_spec_commit`, `emit_signal_begin`, `emit_signal_push_*` (including `nil`, `StringName`, `NodePath`, `Rid`, raw bytes, and raw `Variant`), and `emit_signal_commit`. Starting a new `emit_signal_begin` frees any uncommitted `Variant` values.
- **Calls and return buffers**: `ptrcall_begin`, `ptrcall_begin_slot`, `ptrcall_push_*`, `ptrcall_commit_*`, single-call `ptrcall_slot_*` functions, `varcall_*`, `utility_call_begin_slot`, `builtin_call_begin_slot`, and `builtin_call_begin_bytes`, paired with `_Thread_local` return buffers (`last_f32`, `last_utf8_len`, `last_utf8_copy`).

All staged buffers stop at `GDBLOOD_MAX_STAGED_ARGS` (`16`) and `GDBLOOD_MAX_NAME_BYTES` (`128`). Overflows, null `MethodBind*` pointers, and truncated strings record an error and return an error status rather than dropping data.

## Extended callbacks and initialization checks

During `gdblood_sys_init`, the dispatch layer validates every required function pointer plus `String` and `StringName` destructors before returning `1`. It caches destructors, `from_type`/`to_type` converters, and default/copy constructors for all 38 non-nil Variant types (`i = 1..38`, since `GDEXTENSION_VARIANT_TYPE_VARIANT_MAX` is `39` and `0` is `Nil`).

- `gdblood_sys_is_single_precision`, `gdblood_sys_real_size`, and `gdblood_sys_variant_size` let extensions confirm compiled ABI precision during `on_init`.
- `gdblood_sys_register_class` and `gdblood_sys_register_class_ex` leave `create_instance_func` set to `NULL` for `is_virtual` and `is_abstract` classes and guard `free_instance_func` to match.
- `gdblood_sys_set_extended_callbacks` and lifecycle setters bind `property_can_revert`, `property_get_revert`, `to_string`, `reference`, `unreference`, `method_ptrcall`, `recreate_instance`, property lists, and `validate_property`.
- `gdblood_trampoline_method_call` copies `r_error->argument` and `r_error->expected` populated by `gdblood_sys_set_call_error`.
- `gdblood_codegen --emit-callbacks` generates the extension's C11 forwarder (`examples/hello_gdblood/hello_callbacks.c`, 311 lines), supporting `:ret` return-value virtuals, optional `--virtual-with-data`, once-per-thread `blood_thread_enter()` registration, and `blood_cdylib_last_trap()` -> `gdblood_sys_report_trap()` error forwarding into Godot.

## Standalone C11 mock test suite

`pkg/gdblood_sys/tests/dispatch_mock_test.c` mocks `GDExtensionInterfaceGetProcAddress` and runs under ASan and UBSan with no Godot binary required. It covers cache growth, dense slot arrays, alignment-safe memory/slot/deref helpers, C11 `thrd_create`/`thrd_join` TSS teardown, metadata, casting, instance bindings, editor hooks, `PackedByteArray`, recent-name cache, string-argument/raw-math/mixed-scalar ptrcalls, utility/builtin helpers, direct array/dictionary ops, fused Variant↔slot helpers, and single-call signal emission.

`scripts/check_invariants.py` confirms generated file banners and checks that callback `typedef` and `extern` declarations in `examples/hello_gdblood/hello_callbacks.c` match `pkg/gdblood_sys/gdextension_dispatch.h`.

## Internal C11 and codegen microbenchmarks

These measurements track internal `gdblood` changes between commits [`e05b783`](https://git.cafe/den1zz/gdblood/commit/e05b783) and [`698f09a`](https://git.cafe/den1zz/gdblood/commit/698f09a) using 7-trial medians on Linux `x86_64` with Blood `0.0.19` and Clang `23.1.7`. The `e05b783 (-O2)` column isolates C compiler optimization from growable caches and dense slot arrays.

| Benchmark | `e05b783` | `e05b783` (`-O2`) | `698f09a` | Delta vs shipped | Details |
| --- | ---: | ---: | ---: | ---: | --- |
| C11 `mb_1500` | 2,269.0 ns | 1,870.5 ns | 14.9 ns | **152.7x faster** | Past 512 cap; 691,600 to 0 fallbacks |
| C11 `sn_256` | 132.0 ns | 82.1 ns | 7.7 ns | **17.1x faster** | Past 64 cap; growable cache |
| C11 `ptrcall_void_f64` | 24.2 ns | 11.5 ns | 2.8 ns | **8.7x faster** | Dense slot array (4.2x vs `-O2`) |
| C11 `mb_hit` (50 warm) | 23.3 ns | 11.0 ns | 11.5 ns | **2.0x faster** | Gain from C `-O2` |
| C11 `state_rw` (6 fields) | 11.9 ns | 9.0 ns | 8.8 ns | **1.35x faster** | Bulk `slot_copy_out` and `slot_copy_in` |
| `InstanceSlotTable<i64>` | not measured | 18.61 ms | 0.29 ms | **64.2x faster** | 4,096 slots, 20,000 churns (`--release --opt 3`) |
| Codegen wall time | 26.8 ms | not measured | 29.2 ms | **4.5x lines/s** | 1,799 to 8,841 lines (+8.8% ms) |
| `libhello_gdblood.so` size | 163.4 KB | not measured | 277.2 KB | +69.6% | 28 to 84 procs, 148 to 285 symbols |

Across `pkg/gdblood/` and `examples/hello_gdblood/`, calls to `std.bytes.of_str` dropped from 591 to 0. On `e05b783`, `blood build --emit cdylib` produced byte-identical `163,416 B` binaries with default flags and `--release --opt 3 --lto thin`, while `--dev` produced `306,560 B`. With inline handles, fused property helpers, generated single-call fast paths, hidden C visibility, and the 19 alignment-safe memory/slot accessors in `gdextension_dispatch.c`, `load_state`/`store_state` no longer allocate temporary `Bytes` buffers per update and the package stays usable as an external dependency on Blood `0.0.22` (which rejects `std.Unsafe` in external packages).

### Pure-Blood & SIMD codegen optimization pass (Blood `0.0.22`)

Measured on Linux `x86_64` (AMD Ryzen AI MAX+ 395) with `blood profile --release` (median of 6 + 1 warmup) for `gdblood_codegen.main` and a 4M-iteration C11 microbenchmark for `gdextension_dispatch.c`:

| Benchmark | Before | After | Change | Details |
| --- | ---: | ---: | ---: | --- |
| `gdblood_codegen.main` wall time | `37.82 ms` | **`9.68 ms`** | **3.91x faster** (`-74.41%`) | AVX2 `u8x32` JSON span scanner (`fast_json_scanner.blood`) |
| `gdblood_codegen.main` cycles | `126.96M` | **`40.80M`** | **`-67.87%`** | Skips non-allowlisted classes & builtins with 0 AST allocs |
| `gdblood_codegen.main` instructions | `310.06M` | **`102.65M`** | **`-66.89%`** | Direct slice `key_eq`, fewer `std.json.Cursor` skips |
| `gdblood_codegen.main` heap allocs | `40.9K` | **`12.7K`** | **`-28,229` allocs** | RSS `18.6 MiB` -> `10.3 MiB` (`-44.6%`) |
| C11 `ptrcall_void_string_name` (8 names) | `29.61 ms` (`7.40 ns/op`) | **`23.88 ms` (`5.97 ns/op`)** | **`-19.4%`** | 32-slot direct-mapped `64B` recent-name cache + inline `g_tls` |
| C11 `emit_signal_f64_i64_fast` | `48.29 ms` (`12.07 ns/op`) | **`43.48 ms` (`10.87 ns/op`)** | **`-10.0%`** | Inline `g_tls` + `gdblood_destroy_variant_local` (no trailing `memset`) |
| C11 `sn_equals` (8 names) | `16.91 ms` (`4.23 ns/op`) | **`16.10 ms` (`4.03 ns/op`)** | **`-4.8%`** | `uint64_t` raw handle comparison + 1-cache-line slots |
| `libhello_gdblood.so` size | `316K` | **`315K`** (`322,136 B`) | `-1K` | `--release --opt 3 --lto thin` |
