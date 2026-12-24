# Third-party licenses

`gdblood` uses the MIT License (see [LICENSE](LICENSE)) for its source code and documentation. It also includes project artwork and builds against third-party files with their own terms.

## Mascot artwork

- `assets/gdblood.svg`
- `examples/hello_gdblood/godot_project/icon.svg` (verbatim copy)

Copyright (c) 2026 **Elül (Eylül)**, licensed under **CC BY-NC-ND 4.0** (not MIT). **Den1zz** (`deniz@den1zz.dev`) is her authorized point of contact for permissions and enforcement correspondence. See [assets/LICENSE.md](assets/LICENSE.md) for full license terms, attribution to the upstream **Godot Engine logo** by **Andrea Calabró** (`CC BY 4.0`), modification notes, and the Godot Foundation Trademark Policy notice.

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

`gdblood` targets Blood `0.0.20` and later and links only against Blood's standard library (`std`). It requires no external Blood packages (`pkg/*`).

This summary is not legal advice. Check the copyright headers in `third_party/godot/4.8-stable/` and your installed Blood toolchain before redistributing builds.
