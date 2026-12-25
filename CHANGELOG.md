# Changelog

Entries are newest first. Dates use UTC. Viewer updates can ship independently of model downloads.

## 2026-12-25 · [PR #1](https://github.com/zouvier/polestar-2/pull/1)

Browse Parts by category, see examples and filter by reference status. Use Reset filters to search the whole vehicle.

### Added

- A category guide with examples from the selected model, linked lists for corroborated references, unverified candidates and unidentified components, and a separate optional kit list.
- A viewer summary from this changelog, a [contributor guide](CONTRIBUTING.md) and a pull request template.

### Changed

- Search within a category and assembly or look up a complete ID or reference across the vehicle. Results show sources, number types, applicability and confidence where available.
- Pages of up to 35 results replace the expanding list. The CSV still covers the selected configuration.

### Fixed

- A search that returns nothing inside a filter can now retry across the vehicle without losing the query.

**Tests.** Chrome desktop and emulated touch checks covered the guide, keyboard navigation, combined filters, paging, normalized numbers, optional kits, unloaded part inspection, isolation, CSV and an exact STL comparison. The stock model has 5,380 IDs across 61 categories. One ID has a corroborated reference, six have candidates and 5,373 are unidentified.

**Known limitations.** References do not verify fit. This update changes no measurements, model geometry or archived downloads. Phone checks used browser emulation.

## 2026-12-25 · [v2.0.0](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0)

The model release includes the C++ generator, offline viewer, separate parts, drawings and print files.

**Tests and limits.** See the [verification record](docs/VERIFICATION.md) for digital checks. Physical fit and safety remain unverified. The archived viewer predates the [lighter online preview and reference search](https://github.com/zouvier/polestar-2/commit/55421bdd8cdf036676d344ff32659b93cd09c3f6).
