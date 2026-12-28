# Dependency notes

The vehicle reference was constructed procedurally from the [documented dimensions and illustrations](SOURCES.md). No Polestar engineering files, third-party car meshes or copies of the brochures are in this package. Model names identify the subject. This project is independent of Polestar, Brembo and the wheel suppliers.

## Hosted exterior

The hosted viewer streams adapted third-party exterior surfaces and appearance data with permission to show the assembled car. The same exterior stays linked to existing parts and assemblies across tools. These assets are separate from the procedural model and are absent from the source package, standalone viewer and exports. The [MIT license](../LICENSE) for the original software grants no rights to these assets.

## Bundled components

- The optional local Apple silicon build incorporates unmodified [Manifold 4.0.0](https://github.com/elalish/manifold/tree/v4.0.0) under [Apache 2.0](licenses/Manifold-Apache-2.0.txt) and [nlohmann/json 3.12.0](https://github.com/nlohmann/json/tree/v3.12.0) under [MIT](licenses/nlohmann-json-MIT.txt). It links to system Zlib, libc++ and libSystem. The published release includes source and models. No compiled CLI binary is distributed.
- The offline inspector embeds a bundled, minified build of [Three.js 0.188.0](https://github.com/mrdoob/three.js/tree/r188) and its loaders and controls. The [MIT notice](licenses/Three-MIT.txt) is also included in the HTML itself.

- The closure and control animations use a local bundle of [Anime.js 4.5.0](https://github.com/juliangarnier/anime/tree/v4.5.0). Its [MIT license](licenses/Animejs-MIT.md) accompanies the source.

## Build and verification tools

The streamed preview builder uses the MIT-licensed meshoptimizer simplifier by Arseny Kapoulkine included in the pinned Three.js package. It runs locally during packaging. The preview contains reduced geometry derived from this project's model.

CMake resolves pinned source archives for the two C++ dependencies. The optional native CAD build links to an installed [Open CASCADE](https://dev.opencascade.org/project/licensing) 7.9.3. The Apple silicon bootstrap downloads a checksum-pinned micromamba archive and installs a local conda-forge package and dependencies. Those libraries and installers are excluded from this delivery.

The viewer build and tests use the packages recorded in [package-lock.json](../viewer/package-lock.json), plus a local Chrome browser. The QA scripts use [these Python packages](../tools/requirements-qa.txt). Blender and PrusaSlicer were used for rendering and print simulation. The original tools, browser, Python environments, installers, Node modules and their caches are excluded.
