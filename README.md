# 4D Draw

English | [日本語](README.ja.md)

A drawing editor and a drawing language for [4D](https://www.4d.com). People draw plans, labels and diagrams in a form. Code draws them from records. Drawings print sharp and live in your database.

![The editor](docs/manual/images/editor-en.png)

```4d
$area:=cs.Draw.Area.new()
$area.rectangle(1; 1; 3; 2).fill("#DCEBFA").stroke("#1F6FB4"; 2)
$area.text("Hello"; 1; 1.8; 3).font("Arial"; 28; "bold").justify("center")
$area.save(File("/DATA/hello.png"))
$area.close()
```

Shapes can have [styles, lines that stay attached, and colours that come from your records](docs/manual/08-styles-connectors-data.md):

![A live plan](docs/manual/images/lesson11_live.png)

A [page of a PDF](docs/manual/05-files-and-printing.md#a-pdf-page-as-background), such as an architect's plan, can lie behind the drawing.

It has all 142 commands of the 4D Draw plug-in that came with 4D 2004, so old code runs again.

## Install

Copy `Draw.bundle` to your project's `Plugins` folder, and `DrawKit.4dbase` to `Components` if you want the classes. You need 4D 21 LTS or later.

It runs on macOS (Apple silicon and Intel) and Windows x64. [Status](docs/STATUS.md) says what was tested.

## Learn

- [Tutorial project](Samples/DrawTutorial/README.md): twelve lessons to run
- [Manual](docs/manual/README.md) and [command reference](docs/manual/reference/README.md)
- [Migration guide](docs/migration/README.md) from 4D Draw 2004
- [Brochure](docs/brochure/4D-Draw-brochure.pdf), also in [Japanese](docs/brochure/4D-Draw-brochure.ja.pdf), [French](docs/brochure/4D-Draw-brochure.fr.pdf), [German](docs/brochure/4D-Draw-brochure.de.pdf) and [Spanish](docs/brochure/4D-Draw-brochure.es.pdf)

## Build on macOS

You need Xcode and CMake.

```bash
git submodule update --init
```

```bash
cmake -S Draw -B Draw/build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build Draw/build --parallel
```

```bash
ctest --test-dir Draw/build --output-on-failure
```

The plug-in is written to `Draw/Draw-test/Plugins/Draw.bundle`. Two more checks run in 4D itself: `python3 tools/run_4d_tests.py` in tool4d, and `python3 tools/run_gui_tests.py` with windows. For Windows, start with the [handover](docs/WINDOWS-HANDOVER.md).

`Draw/` is the plug-in, `Component/DrawKit` the classes, `contracts/` the commands and codes that code and manual are generated from, `DESIGN/` the specification.

## Release

The **Bump version** and **Build** workflows make releases. Read the next section before changing them.

## The 4D plug-in pipeline

Start with the canonical [agent skill](SKILL.md) and
[pipeline generation guide](docs/plugin-pipeline.md).
The historical [example](https://github.com/miyako/4d-plugin-template/tree/example)
branch is not synchronized with this contract; do not copy its release recipes.

Canonical [plugin development guidance](.github/instructions/plugin-dev.instructions.md#required-github-secrets-for-release) includes release-credential setup with the bundled user-run `scripts/set-release-secrets.sh` helper.

Canonical [native-plugin pipeline generation](docs/plugin-pipeline.md) is owned
here on `main`: tracked templates, controlled configuration, shared acceptance
helpers, and deterministic generation checks. The two release-facing actions are
**Bump version** (source-only) and **Build** (no version/tag input).
The separate **Build and Test** workflow provides unsigned checks.
Build preflights the immutable dispatch revision and version availability before
native work, and publishes `vVERSION` only after package verification.
The `example` branch remains the runnable scaffold and is updated separately;
the older `miyako-4d-plugin-tutorial` branch is historical, not a generation source.

The **Canonical checks** workflow tests/lints this source repository without
building, signing or publishing plugins.

The worked tutorial lives in [4d-plugin-example](https://github.com/miyako/4d-plugin-example)
and pins this canonical source as a submodule. See the
[repository compatibility notes](docs/plugin-pipeline.md#repository-identity-and-submodule-compatibility)
before changing repository names or consumer URLs.

## Licence

[MIT](LICENSE). Skia, Dear ImGui and the other libraries keep [their own licences](THIRD-PARTY-NOTICES). 4D is a trademark of 4D SAS.
