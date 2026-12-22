# Changelog

All notable changes to `gdblood` will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.1.0] - 2026-12-23

### Added
- **Godot 4.8 API dumps (`third_party/godot/4.8-stable/`):** Added unmodified `extension_api.json`, `gdextension_interface.h`, and `gdextension_interface.json` from `4.8.stable.official.6b1d9928d`.
- **`gdblood_sys` package:** Added a minimal C11 dispatch layer over `GDExtensionClassCreationInfo6`, `extern service GdExtensionDispatch`, ABI discriminants (`VariantType`, `InitializationLevel`, `CallErrorType`), staged registration/signal-emission APIs, and alignment-safe slot accessors for Godot-allocated instance buffers.
- **`gdblood_codegen` package:** Added a Blood CLI using `std.json.Cursor` that parses all 10 top-level sections of `extension_api.json` (1,069 classes, 38 builtins, 22 global enums, 42 singletons, 114 utility functions) and emits allowlisted global enums, `@repr(C)` math structs, and typed class method bindings.
- **`gdblood` package:** Added `Gd<T>`, `InstanceSlotTable<T>`, `Variant` readers/writers, `ClassRegistration` helpers, Godot logging wrappers, and generated bindings for Godot 4.8 (`Object`, `Node`, `CanvasItem`, `Node2D`, `Node3D`, `Engine`, core math builtins, and core global enums).
- **`examples/hello_gdblood` demo:** Added a runnable Godot 4.8 GDExtension registering `HelloSpinner` (`Node2D`) with `_ready`, `_process` (using generated `Node2D.set_rotation`), exported property `spin_speed`, callable method `spin_burst(multiplier)`, signal `burst_triggered`, and a headless verification script (`main_verifier.gd`).
- **Open-source repository structure and docs:** Added `LICENSE`, `NOTICE`, `THIRD_PARTY_LICENSES.md`, `CODE_OF_CONDUCT.md`, `CONTRIBUTING.md`, `SECURITY.md`, `AGENTS.md`, `docs/ARCHITECTURE.md`, `docs/CODEGEN.md`, `.editorconfig`, `scripts/check_invariants.py`, and `.github/` templates and CI workflow.
