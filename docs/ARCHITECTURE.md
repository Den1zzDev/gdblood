# Architecture

`gdblood` mirrors the layering of `godot-rust` (`gdext`) while fitting Blood's
manifest, FFI, and ownership rules.

## Layer boundaries

```text
hello_gdblood (extension / game code)
        │
        ▼
gdblood (typed handles, registration helpers, generated Godot 4.8 bindings)
        │
        ▼
gdblood_sys (extern service GdExtensionDispatch + gdextension_dispatch.c)
        │
        ▼
Godot 4.8 C ABI (gdextension_interface.h / GDExtensionClassCreationInfo6)
```

### Why `gdblood_sys` keeps a small C11 dispatch file

Godot exposes its GDExtension API as 179 runtime function pointers returned by
`GDExtensionInterfaceGetProcAddress`, and passes 23-field structs such as
`GDExtensionClassCreationInfo6` across the C boundary.

In Blood `0.0.19`:

1. `@export` functions may only list `extern service`s without `@indirect` in
   their `needs` row, and `std.ffi.CFn<F>` exposes no call operation.
2. Blood cannot take raw function-pointer addresses of `@export` or `@c_fn`
   symbols inside Blood code to populate C callback tables (`service_wiring`
   rejects referencing them as function values).
3. Blood has no mutable globals or user-facing thread-local storage for holding
   the runtime function-pointer table returned by `get_proc_address`.
4. `blood build <pkg> --emit cdylib` only emits `@export` symbols from `<pkg>`
   itself (dependency `@export`s referenced through `extern service` fail at
   link time with `undefined symbol`), and plain Blood `pub fn`s cannot
   `provide { std.Unsafe }` outside `std`/compiler roots.
5. Blood package manifests restrict `include_dirs` to files inside the
   declaring package directory, so `pkg/gdblood_sys/godot_headers/` carries a
   verbatim copy of `third_party/godot/4.8-stable/gdextension_interface.h`.

Pure-Blood `@repr(C)` mirrors of Godot 4.8's core ABI structs live in
`pkg/gdblood_sys/gdextension_abi.blood` (`GdExtensionCallError`,
`GdExtensionInstanceBindingCallbacks`, `GdExtensionPropertyInfo`,
`GdExtensionClassCreationInfo6`, `GdExtensionClassMethodInfo`,
`GdExtensionMethodInfo`, `GdExtensionInitialization`,
`GdExtensionGodotVersion2`, `MethodArgumentMetadata`, and raw handles for
`NodePath`, `Array`, `Dictionary`, `Callable`, `Signal`, and
`Packed*Array`). Both Blood unit tests (`std.mem.size_of` / `align_of`) and C11
`sizeof`/`_Alignof`/`offsetof` `_Static_assert`s in
`pkg/gdblood_sys/gdextension_dispatch.c` lock those layouts against Godot's
official header (with `REAL_T_IS_DOUBLE` selecting `float_64` vs `double_64`
real/Variant sizes).

`gdextension_dispatch.c` loads **84 / 179** Godot `4.8` interface procs
(64 directly named `gdblood_load_symbol` calls + 20 `packed_*` operator-index
procs loaded from name tables), exposes **285** `gdblood_sys_*` symbols with
exact parity in `pkg/gdblood_sys/gdextension_interface.blood`, and compiles
with `-O2` in `pkg/gdblood_sys/package.blood`.

Compiling `pkg/gdblood_sys/gdextension_dispatch.c` against Godot's official
header guarantees exact struct layout, padding, and calling conventions while
keeping zero C++, zero `godot-cpp`, and zero game logic in C. It also hosts
the bulk `slot_copy_{in,out}` and alignment-safe `memcpy` slot/deref accessors
because Blood `0.0.19` does not yet emit dependency `@export`s in downstream
`cdylib` builds or permit `provide { std.Unsafe }` inside ordinary library
functions.

### Pointer aliasing, nullable returns, and `cdylib` entry points

Blood `cdylib` builds enforce three strict contracts at the C boundary:

- **Symbol visibility:** A linker version script hides all non-`@export`
  symbols. Extension entry points (such as `gdblood_hello_library_init`) must
  therefore be declared with `@export(...)` in Blood and forward to the C
  bootstrapper that passes callback addresses into `gdblood_sys_init`.
- **Non-null / disjoint parameters:** Generated `@export` wrappers trap
  (`assertion_failed`) if non-optional pointer parameters receive `NULL` or
  alias a writable parameter. Unused nullable Godot callback pointers (`args`
  for 0-arg calls, `ret` for `void` virtuals) are either omitted from the Blood
  `@export` signature or replaced with a non-null sentinel pointer in the
  generated C forwarder (`examples/hello_gdblood/hello_callbacks.c`).
- **Nullable pointer returns:** Returning `NULL` from an `extern service`
  function typed `-> std.ffi.MutPtr<u8>` traps inside Blood `0.0.19`
  `cdylib`s. Functions that can return `NULL` (such as `object_cast_to`,
  `object_cast_to_class_slot`, and `object_get_instance_from_id`) return
  `Option<std.ffi.MutPtr<u8>>` so `NULL` maps cleanly to `.None`.

### Zero-copy buffers, linear ownership, and instance state without `std.Unsafe`

- **Single-pointer `@ptr` buffers:** `extern service GdExtensionDispatch` uses
  `@ptr [u8]` and `@ptr mut [u8]` so Blood slices and `Bytes` pass directly to
  C without `std.Unsafe`.
- **Zero-copy strings:** Runtime, codegen, and example code slice strings via
  `let b: [u8] = s` instead of `std.bytes.of_str(s)` (`0` `of_str` calls remain),
  and decode Godot UTF-8 strings with a single `Bytes.zeroed` allocation.
- **Linear RAII handles:** `gdblood.GdRef<T>` and container wrappers
  (`GdString`, `GdVariant`, `GdArray`, `GdDictionary`, `GdPackedArray`) are
  `linear struct`s so the compiler enforces cleanup/transfer. Note that Godot
  `4.8`'s `classdb_construct_object3("RefCounted")` already starts with
  `ref_count() == 1`, so `GdRef.construct` only calls `init_ref()` when
  `ref_count() == 0`, and `gdextension_dispatch.c` resolves `mb_ref_*` lazily
  on first use because `ClassDB` may not expose `RefCounted` during
  `library_init`.
- **Per-instance state:** `gdblood_hello_create_instance` allocates a
  56-byte `@repr(C)`-matched buffer via Godot's `mem_alloc2`, checks both
  `owner` and `state_raw` for `NULL` (destroying `owner` if allocation fails),
  initializes `HelloSpinnerState`, and binds the buffer via
  `object_set_instance`. Hot paths load/store the entire state in one call via
  `gdblood_sys_slot_copy_out` / `gdblood_sys_slot_copy_in` plus Blood
  `put_u64_le`/`load_u64_le`, and `gdblood_hello_free_instance` frees it with
  `mem_free2`.

Extensions that prefer owning movable Blood values without hand-computed byte
offsets can use `gdblood.InstanceSlotTable<T>`, which provides O(1) free-list
slot reuse and a 32-bit `@overflow(wrap)` generation counter to reject stale
handles (`(generation << 32) | (index + 1)`), verified under
`@budget(max_heap_allocs: 0)`.

### Thread-local caching, dense slots, and automatic cleanup

To avoid locking, fixed-cap thrashing, and worker-thread leaks:

- `gdblood_tls_state_t` holds dynamic power-of-2 open-addressed hash tables
  for `MethodBind*` lookups (`mb_entries`: initial 1,024, max `1<<20`, 70%
  load factor) and interned `StringName`s (`sn_entries`: initial 256, max
  `1<<20`, 70% load factor), invalidated by epoch on re-init or `CORE` deinit.
- Flat dense slot arrays (`mb_slots`, `class_tag_slots`, `util_slots`,
  `builtin_slots`, max `1<<18`) back generated `ptrcall_slot_*`,
  `cast_to_class_slot`, `utility_call_begin_slot`, and `builtin_call_begin_slot`
  fast paths with direct O(1) array indexing.
- C11 `<threads.h>` `tss_create` registers a destructor that frees worker
  thread caches, interned `StringName`s, and `last_utf8_heap` automatically on
  thread exit.

### Staged registration, signal emission, and generic `ptrcall`

To avoid constructing raw `const uint8_t **` and `const void **` arrays (or
taking stack field addresses) in Blood, `gdextension_dispatch.c` provides
`_Thread_local` staged begin/add/commit APIs for:

- ClassDB registration and metadata (`register_class_ex` with `icon_path`,
  `prop_list_*`, `method_spec_begin`, `method_spec_set_return_class`,
  `method_spec_set_{return,last_arg}_metadata`, `method_spec_add_arg[_ex]`,
  `method_spec_add_default_*`, `method_spec_commit`, `register_property_ex`
  with `prop_class_name`)
- ClassDB signal registration (`signal_spec_begin`, `signal_spec_add_arg[_ex]`,
  `signal_spec_commit`)
- Signal emission (`emit_signal_begin`, `emit_signal_push_*` incl. `nil`,
  `StringName`, `NodePath`, `Rid`, raw bytes, and raw `Variant`,
  `emit_signal_commit`), freeing uncommitted `Variant`s when a new `begin` starts
- Generic `ptrcall`, `varcall`, utility, and builtin dispatch
  (`ptrcall_begin[_slot]`, `ptrcall_push_*`, `ptrcall_commit_*`,
  `ptrcall_slot_*` single-call fast paths, `varcall_*`,
  `utility_call_begin_slot`, `builtin_call_begin_{slot,bytes}`) plus
  `_Thread_local` return buffers (`last_f32`, `last_utf8_len`, `last_utf8_copy`)

All staged buffers are bounded by `GDBLOOD_MAX_STAGED_ARGS` (`16`) and
`GDBLOOD_MAX_NAME_BYTES` (`128`); overflows, null `MethodBind*`s, and
truncations record an error and return an error status instead of silently
dropping data.

### Extended callbacks, ABI checks, and generated forwarder

- `gdblood_sys_init` validates required proc addresses plus destructors before
  returning `1`, caches all 39 Variant destructors, default/copy constructors,
  and converters, and resolves `mb_ref_*` lazily.
- `_Static_assert` checks pin `sizeof`, `_Alignof`, and `offsetof` on all 8
  core ABI structs plus `float_64` and `double_64` math/`Variant` sizes.
- `gdblood_sys_is_single_precision()`, `real_size()`, and `variant_size()` let
  extensions verify the compiled ABI precision at init time.
- `gdblood_sys_register_class[_ex]` leaves `create_instance_func` `NULL` for
  `is_virtual` and `is_abstract` classes and guards `free_instance_func`
  symmetrically.
- `gdblood_sys_set_extended_callbacks` and lifecycle setters wire
  `property_can_revert`, `property_get_revert`, `to_string`, `reference`,
  `unreference`, `method_ptrcall`, `recreate_instance`, property lists, and
  `validate_property`.
- `gdblood_trampoline_method_call` propagates `r_error->argument` and
  `r_error->expected` set via `gdblood_sys_set_call_error`.
- `gdblood_codegen --emit-callbacks` generates the C11 forwarder
  (`examples/hello_gdblood/hello_callbacks.c`).

### Standalone C mock tests

`pkg/gdblood_sys/tests/dispatch_mock_test.c` mocks
`GDExtensionInterfaceGetProcAddress` (exercising **89** `gdblood_sys_*`
functions including cache growth, dense slots, C11 `thrd_create`/`thrd_join`
TSS teardown, metadata, casting, bindings, editor hooks, `PackedByteArray`, and
bulk `slot_copy_{in,out}`) under ASan and UBSan without requiring a Godot
binary. `scripts/check_invariants.py` checks generated file banners as well as
both callback `typedef` and `extern` declaration parity between
`gdextension_dispatch.h` and `examples/hello_gdblood/hello_callbacks.c`.
