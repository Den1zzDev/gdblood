# Architecture

`gdblood` uses the same three-layer design as `godot-rust` (`gdext`), adapted to Blood `0.0.21` package, Foreign Function Interface (FFI), and ownership rules. Each layer keeps Godot's C Application Binary Interface (ABI) isolated from game code.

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

Godot `4.8` exposes 179 `GDExtensionInterface*` typedefs in `gdextension_interface.h` (the `GetProcAddress` loader plus 178 runtime function pointers) and passes C structs up to 160 B across the ABI. Four Blood `0.0.21` limits prevent implementing all of `gdblood_sys` in pure Blood today (upstream [`anomalyco/blood#346`](https://github.com/anomalyco/blood/issues/346) is fixed in Blood `0.0.21` by PR [`#549`](https://github.com/anomalyco/blood/pull/549), while [`anomalyco/blood#347`](https://github.com/anomalyco/blood/issues/347) remains open):

1. `@export` functions can only list `extern service` items without `@indirect` in their `needs` row, and `std.ffi.CFn<F>` exposes no call operation.
2. Blood cannot take raw function-pointer addresses of `@export` or `@c_fn` symbols to fill C callback tables, because `service_wiring` rejects them as values.
3. Blood provides no mutable global variables or user thread-local storage to hold the function pointers returned by `get_proc_address`.
4. Package manifests restrict `include_dirs` to paths inside the declaring package, so `pkg/gdblood_sys/godot_headers/gdextension_interface.h` stores a verbatim copy of `third_party/godot/4.8-stable/gdextension_interface.h`.

*(Ordinary library `pub fn` items still cannot `provide { std.Unsafe }`, so `gdblood_sys` hosts its 19 alignment-safe memory, pointer-array, and slot accessors inside `@export` roots in `pkg/gdblood_sys/gdextension_memory.blood`. With PR `#549` in Blood `0.0.21`, `blood build hello_gdblood --emit cdylib` links those dependency `@export`s internally without publishing them in the extension's dynamic symbol table, keeping `pkg/gdblood` and `examples/` completely free of `std.Unsafe`.)*

To match Godot's exact layout and calling conventions, `pkg/gdblood_sys/gdextension_dispatch.c` compiles against the official header with `-std=c11 -O3 -Wall -Wextra -fPIC` in package builds (the verification gate also compiles it with `-O2 -Werror` for both `float_64` and `REAL_T_IS_DOUBLE`). `gdextension_dispatch.h` wraps its prototypes in `#pragma GCC visibility push(hidden)` so Blood calls stay direct inside the shared object. It loads 84 of the 178 runtime procs (64 named `gdblood_load_symbol` calls and 20 `packed_*` operator-index procs). It defines 324 `gdblood_sys_*` C symbols, and `pkg/gdblood_sys/gdextension_memory.blood` provides 19 more in pure Blood; `pkg/gdblood_sys/gdextension_interface.blood` wraps them in 355 Blood declarations because some symbols have extra `@ptr` slice aliases.

## Verified `@repr(C)` ABI mirrors

`pkg/gdblood_sys/gdextension_abi.blood` defines pure-Blood `@repr(C)` mirrors for 8 core Godot structs (`GdExtensionCallError`, `GdExtensionInstanceBindingCallbacks`, `GdExtensionPropertyInfo`, `GdExtensionClassCreationInfo6`, `GdExtensionClassMethodInfo`, `GdExtensionMethodInfo`, `GdExtensionInitialization`, and `GdExtensionGodotVersion2`). It also defines `MethodArgumentMetadata` and 9 raw handle types (`RawGodotString`, `RawStringName`, `RawNodePath`, `RawArray`, `RawDictionary`, `RawCallable`, `RawSignal`, `RawPackedArray`, and `RawVariant`).

Two independent checks lock those layouts against Godot's official header:

- Blood unit tests in `pkg/gdblood_sys/gdextension_abi.blood` verify `std.mem.size_of` and `std.mem.align_of` for all 8 core structs and 9 handle types.
- 118 C11 `_Static_assert` checks in `pkg/gdblood_sys/gdextension_dispatch.c` verify `sizeof`, `_Alignof`, and every field `offsetof` on those 8 core structs plus `float_64` and `double_64` math, handle, and `Variant` sizes when compiled with or without `-DREAL_T_IS_DOUBLE`.

## Blood `cdylib` boundary contracts

Blood `cdylib` builds enforce three rules at the C boundary:

- **Symbol visibility**: The linker version script hides all symbols except `@export` items. Extension entry points such as `gdblood_hello_library_init` must use `@export(...)` in Blood and call the generated C bootstrapper, which registers callback pointers with `gdblood_sys_init`.
- **Non-null and disjoint pointers**: Generated `@export` wrappers trap with `assertion_failed` if a non-optional pointer parameter is `NULL` or aliases a writable parameter. The generated C forwarder omits unused nullable Godot pointers (`args` for 0-argument calls, `ret` for `void` virtuals) or substitutes a non-null sentinel pointer before calling Blood.
- **Nullable pointer returns**: Returning `NULL` from an `extern service` function typed `-> std.ffi.MutPtr<u8>` traps inside Blood `0.0.21` `cdylib` builds. Functions that can return `NULL` (including `object_cast_to`, `object_cast_to_class_slot`, and `object_get_instance_from_id`) return `Option<std.ffi.MutPtr<u8>>` so `NULL` maps to `.None`.

## Zero-copy buffers, linear handles, and instance state

`gdblood` avoids `std.Unsafe` and cuts unnecessary allocations using these patterns:

- **Single-pointer `@ptr` buffers**: `extern service GdExtensionDispatch` annotates slice parameters with `@ptr [u8]` and `@ptr mut [u8]` so Blood slices and `Bytes` pass to C directly.
- **Zero-copy strings**: Runtime, codegen, and example code slice strings via `let b: [u8] = s` rather than `std.bytes.of_str(s)` (`0` calls remain in `pkg/gdblood/` and `examples/`). Hot zero-argument string returns copy directly into a caller stack buffer (`ptrcall_slot_string_0_into_fast`), and cold Godot UTF-8 reads fall back to a single `Bytes.zeroed` buffer.
- **Inline handles**: `GdString`, `GdVariant`, `GdArray`, `GdDictionary`, and `GdPackedArray` are inline fixed-size `@repr(C)` byte structs (8/40/8/8/24 B, 8-byte aligned) with zero hidden heap headers; `GdRef<T>` remains a linear owning handle.
- **Linear ownership types**: `gdblood.GdRef<T>` and the container handles enforce explicit `release` or ownership transfer, so the compiler rejects leaked handles.
- **Single-crossing C fast paths**: Generated method/utility/builtin calls select direct `*_fast` C helpers when signatures match, fused `variant_load_slot_*`/`variant_store_slot_*` helpers handle property slot conversions, and direct container/signal helpers avoid temporary `Variant` handles. Staged fallback paths remain for uncommon signatures. Because Godot `4.8`'s `classdb_construct_object3("RefCounted")` starts with `ref_count() == 1`, `GdRef.construct` calls `init_ref()` only when `ref_count() == 0`. `gdextension_dispatch.c` resolves the four `mb_ref_*` method binds lazily on first use because `ClassDB` may not expose `RefCounted` during `library_init`.

For per-instance data, `gdblood_hello_create_instance` allocates a 56 B `@repr(C)`-matched buffer via Godot's `mem_alloc2`. It checks both `owner` and `state_raw` for `NULL`, destroys `owner` if allocation fails, initializes `HelloSpinnerState`, and attaches it with `object_set_instance`. `encode_into`/`decode` and `load_state`/`store_state` use stack buffers and copy all 56 B in one C call (`slot_copy_out`/`slot_copy_in`), with zero per-update heap allocation; `gdblood_hello_free_instance` frees the buffer with `mem_free2`.

If you prefer storing movable Blood values without manual byte offsets, use `gdblood.InstanceSlotTable<T>`. It reuses freed slots in O(1) via a free list and encodes handles as `(generation << 32) | (index + 1)` using a 32-bit `@overflow(wrap)` counter to reject stale handles. A `@budget(max_heap_allocs: 0)` test verifies zero allocations during steady-state reuse.

## Thread-local caches and dense slot arrays

`gdblood_tls_state_t` keeps lookup tables per thread to avoid locking, fixed-cap thrashing, and worker-thread memory leaks:

- **Dynamic hash tables**: Open-addressed power-of-2 tables store `MethodBind*` pointers (`mb_entries`, starting at 1,024 slots) and interned `StringName` values (`sn_entries`, starting at 256 slots). Both grow up to `1 << 20` entries at a 70% load factor and invalidate via an epoch counter on re-initialization or `CORE` deinitialization.
- **Dense slot arrays**: Flat arrays (`mb_slots`, `class_tag_slots`, `util_slots`, `builtin_slots`, up to `1 << 18` entries) let generated `ptrcall_slot_*`, `cast_to_class_slot`, `utility_call_begin_slot`, and `builtin_call_begin_slot` code index directly in O(1).
- **Automatic cleanup**: C11 `<threads.h>` `tss_create` registers `gdblood_tls_destructor` to free per-thread caches, interned `StringName` entries, and heap UTF-8 buffers when a worker thread exits.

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
- `gdblood_codegen --emit-callbacks` generates the extension's C11 forwarder (`examples/hello_gdblood/hello_callbacks.c`, 164 lines).

## Standalone C11 mock test suite

`pkg/gdblood_sys/tests/dispatch_mock_test.c` (1,251 lines) mocks `GDExtensionInterfaceGetProcAddress` and runs under ASan and UBSan with no Godot binary required. It calls 151 `gdblood_sys_*` C functions covering every fast path: cache growth, dense slot arrays, C11 `thrd_create`/`thrd_join` TSS teardown, metadata, casting, instance bindings, editor hooks, `PackedByteArray`, recent-name cache, string-argument/raw-math/mixed-scalar ptrcalls, utility/builtin helpers, direct array/dictionary ops, fused Variant↔slot helpers, and single-call signal emission. (The 19 alignment-safe memory/slot/deref helpers now live in `pkg/gdblood_sys/gdextension_memory.blood`.)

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

Across `pkg/gdblood/` and `examples/hello_gdblood/`, calls to `std.bytes.of_str` dropped from 591 to 0. On `e05b783`, `blood build --emit cdylib` produced byte-identical `163,416 B` binaries with default flags and `--release --opt 3 --lto thin`, while `--dev` produced `306,560 B`. With inline handles, fused property helpers, generated single-call fast paths, hidden C visibility, and the 19 pure-Blood memory/slot accessors in `gdextension_memory.blood` (linked via Blood `0.0.21` / PR `#549`), the current optimized `libhello_gdblood.so` is `333,488 B` (already stripped) with 324 C symbols plus 19 internal Blood `@export` helpers; `load_state`/`store_state` no longer allocate temporary `Bytes` buffers per update.
