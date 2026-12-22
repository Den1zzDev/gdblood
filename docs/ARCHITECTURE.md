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
   their `needs` row.
2. Blood cannot take raw function-pointer addresses of `@export` symbols inside
   Blood code to populate C callback tables.
3. Blood package manifests restrict `include_dirs` to files inside the
   declaring package directory, so `pkg/gdblood_sys/godot_headers/` carries a
   verbatim copy of `third_party/godot/4.8-stable/gdextension_interface.h`.

Compiling `pkg/gdblood_sys/gdextension_dispatch.c` against Godot's official
header guarantees exact struct layout, padding, and calling conventions while
keeping zero C++, zero `godot-cpp`, and zero game logic in C.

### Pointer aliasing and `cdylib` entry points

Blood `cdylib` builds enforce two strict contracts at the C boundary:

- **Symbol visibility:** A linker version script hides all non-`@export`
  symbols. Extension entry points (such as `gdblood_hello_library_init`) must
  therefore be declared with `@export(...)` in Blood and forward to the C
  bootstrapper that passes callback addresses into `gdblood_sys_init`.
- **Non-null / disjoint parameters:** Generated `@export` wrappers trap
  (`assertion_failed`) if non-optional pointer parameters receive `NULL` or
  alias a writable parameter. Unused nullable Godot callback pointers (`args`
  for 0-arg calls, `ret` for `void` virtuals) are either omitted from the Blood
  `@export` signature or replaced with a non-null sentinel pointer in the C
  forwarder (`examples/hello_gdblood/hello_callbacks.c`).

### Instance state without `std.Unsafe`

Blood forbids mutable globals and restricts `std.Unsafe` to `std`/compiler
realms. Per-instance state for Godot nodes lives in memory allocated via
Godot's `mem_alloc2` / `mem_free2`:

- `gdblood_hello_create_instance` allocates a fixed-layout buffer, stores the
  owning `Node2D` pointer, initializes `HelloSpinnerState`, and binds the
  buffer via `object_set_instance`.
- `gdblood_sys_slot_{read,write}_{ptr,f64,i64,u8}` perform alignment-safe
  `memcpy` loads/stores so extension code stays free of `std.Unsafe`.
- `gdblood_hello_free_instance` releases the buffer with `mem_free2`.

### Staged registration and signal emission

To avoid constructing raw `const uint8_t **` and `const void **` arrays in
Blood, `gdextension_dispatch.c` provides staged begin/add/commit APIs for:

- ClassDB method registration (`method_spec_begin`, `method_spec_add_arg`,
  `method_spec_commit`)
- ClassDB signal registration (`signal_spec_begin`, `signal_spec_add_arg`,
  `signal_spec_commit`)
- Signal emission (`emit_signal_begin`, `emit_signal_push_*`,
  `emit_signal_commit`)

All staged buffers are bounded by `GDBLOOD_MAX_STAGED_ARGS` (`16`).
