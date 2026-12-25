# Contributing

This is an independent educational reconstruction. Read the [use and safety notes](README.md#before-using-a-part) before proposing a change.

## Report a defect

Open a GitHub issue with the link and revision or download version, browser and screen size, wheel setup, component IDs and steps from a fresh load. Give the expected and observed results. Include a minimal example or a redacted screenshot when useful. For shape or fit questions, include the viewing angle, units, measurement method and uncertainty. A reflection or a part listing alone cannot establish a surface profile.

## Propose one change

1. Branch from the current public `main` in a fork or a permitted topic branch. Keep unrelated edits, generated bundles and private history out of the branch.
2. Open a focused pull request against `main`. Explain why, what changed, sources, checks, limitations and affected files or assets. Link the issue if there is one.
3. For a user-visible update, prepend a dated entry to [CHANGELOG.md](CHANGELOG.md) in the same PR once GitHub assigns its number. Follow the existing heading format with the real PR or release URL and one short plain-text paragraph. The viewer build reads these summaries. Describe additions, changes, fixes, tests and remaining limits below the summary as applicable.
4. Review the final diff, address feedback and satisfy required checks and reviews. Keep outside contributions subject to maintainer review. Never bypass protections or force-push published history.

## Evidence and safety

- Preserve IDs, units, axes, interfaces, selection links and exports. Distinguish documented dimensions and direct measurements from estimates. Cite the source and its scope. For geometry, supply matched before/after views, sections, normals and relevant gap, collision, motion and mesh checks. See [measurement guidance](docs/MEASUREMENT.md).
- In [part references](config/part-numbers.json), record number type, aliases, evidence links, confidence and applicable year, market, side or variant. Keep uncertain candidates and unknowns explicit. A kit does not identify its children. Internal IDs, 3MF identifiers, Eurocodes and fuse slots are not OE numbers. Test shared references and excluded variants.
- Do not claim verified fit, certification or safety from a reconstruction. Preserve installation and high-voltage warnings. Never use the model as a service procedure.
- Link to evidence instead of copying copyrighted meshes, manuals, photos or branding. Exclude private files, VINs, personal information, credentials and location metadata. Preserve the [MIT notice for original code](LICENSE), [third-party notices](docs/THIRD-PARTY.md) and model restrictions. No additional rights are granted here.

## Reproduce checks

Run the checks that exercise your diff and report exact commands, environment, results and omissions. Start with `git diff --check`. For C++ changes use the [build steps](README.md#build) and `ctest --test-dir build --output-on-failure`. For viewer changes follow [generation](README.md#generate-the-viewer-and-verify-the-set) and [local serving](README.md#serve-a-local-copy). With the matching stock output and server running, use a second terminal.

```sh
node viewer/stream-check.mjs http://127.0.0.1:8000/ review-model
```

Check the actual landing page, keyboard and touch paths, console errors and requests before and after selecting an unloaded part. For performance work, compare cold loads under the same network and device settings.

## Publish after merge

Maintainers verify the merged revision and publish the matching viewer to `gh-pages` by fast-forward. Review changed paths and hashes. Reuse unchanged geometry blocks and preserve versioned release files. Record the source PR, merged commit, Pages commit and deployment result in the PR. Check the served bytes and repeat the relevant browser journey on the [live viewer](https://zouvier.github.io/polestar-2/) before reporting deployment.
