# Third-party licenses

`gdblood` uses the MIT License (see [LICENSE](LICENSE)). It builds against third-party files that remain under their own licenses.

## Godot Engine headers and API dumps

These files come unmodified from Godot `4.8.stable.official.6b1d9928d`:

- `third_party/godot/4.8-stable/extension_api.json`
- `third_party/godot/4.8-stable/gdextension_interface.h`
- `third_party/godot/4.8-stable/gdextension_interface.json`
- `pkg/gdblood_sys/godot_headers/gdextension_interface.h` (verbatim copy required because Blood restricts `include_dirs` to files inside the declaring package)

The Godot Engine project distributes these files under the MIT License.

- Copyright (c) 2014-present Godot Engine contributors (listed in Godot's `AUTHORS.md`)
- Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur

## Blood compiler and standard library

`gdblood` targets Blood `0.0.19` and later and links only against Blood's standard library (`std`). It requires no external Blood packages (`pkg/*`).

This summary is not legal advice. Check the copyright headers in `third_party/godot/4.8-stable/` and your installed Blood toolchain before redistributing builds.
