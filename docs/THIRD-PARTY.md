# Dependency notes

The project team built this independent reconstruction using [published dimensions and illustrations](SOURCES.md). Model names identify the subject. This project is independent of Polestar, Brembo and the wheel suppliers. The package contains no Polestar engineering files or brochure copies.

<a id="hosted-exterior"></a>

## Project exterior

The project team created the exterior surfaces and appearance data. The [descriptor and four packed blocks](../viewer/project-exterior/) supply the same exterior to the hosted and offline viewers and the parked GLB. The solids, drawings and display print use that shape with the [limits of each format](VERIFICATION.md#stock-assembly-and-display-print).

The [MIT license](../LICENSE) covers original software only. The [model-use notice](MODEL-USE.txt) applies to these model assets and print files. No commercial use of those assets is authorized. Names, logos and vehicle designs remain subject to the rights of their respective owners.

## Bundled components

- The optional local Apple silicon build incorporates unmodified [Manifold 4.0.0](https://github.com/elalish/manifold/tree/v4.0.0) under [Apache 2.0](licenses/Manifold-Apache-2.0.txt) and [nlohmann/json 3.12.0](https://github.com/nlohmann/json/tree/v3.12.0) under [MIT](licenses/nlohmann-json-MIT.txt). It links to system Zlib, libc++ and libSystem. No compiled CLI binary is distributed.
- The offline inspector embeds a bundled, minified build of [Three.js 0.188.0](https://github.com/mrdoob/three.js/tree/r188) and its loaders and controls. The [MIT notice](licenses/Three-MIT.txt) is also included in the HTML itself.
- The closure and control animations use a local bundle of [Anime.js 4.5.0](https://github.com/juliangarnier/anime/tree/v4.5.0). Its [MIT license](licenses/Animejs-MIT.md) accompanies the source.

## Build and verification tools

The viewer build uses the MIT-licensed meshoptimizer simplifier by Arseny Kapoulkine included in the pinned Three.js package. It runs locally during packaging.

CMake resolves pinned source archives for the two C++ dependencies. The optional native CAD build links to an installed [Open CASCADE](https://dev.opencascade.org/project/licensing) 7.9.3. The Apple silicon bootstrap downloads a checksum-pinned micromamba archive and installs a local conda-forge package and dependencies. Those libraries and installers are excluded from this delivery.

The viewer build and tests use the packages recorded in [package-lock.json](../viewer/package-lock.json), plus a local Chrome browser. The QA scripts use [these Python packages](../tools/requirements-qa.txt). Earlier studies used Blender for rendering and PrusaSlicer for print simulation. The original tools, browser, Python environments, installers, Node modules and their caches are excluded.
