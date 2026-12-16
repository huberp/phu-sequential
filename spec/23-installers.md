# Installer Specification

**Status:** active.

The item numbers 7, 12 and 16 of section `S-SEQ-25` are retired. Their requirements use the
original item numbers 3, 1 and 2, respectively.

## S-SEQ-25: Installers and Distribution

### S-SEQ-2501: Scope

- An `Installer` is a software package that installs plugin files on a target system. It is responsible for installing its product files, handling its `Dependency`, and registering its removal.
- A `Dependency` is a shared runtime library that a plugin requires on the target system.
- A `PortableArchive` is a ZIP archive with plugin bundles for manual installation. It is responsible for documenting its own installation steps and compatibility limits.
- A `ProductImage` is an image file that represents the product in installer UI. The packaging inputs supply one `ProductImage` per product.

- REQ-SEQ-250023: The project MUST provide an `Installer` for every release target.
  The release targets are Windows x64 `VST3`, macOS x64 and arm64 `VST3` and
  `AU`, and Linux x64 and arm64 `VST3`.
- A Windows arm64 build preset exists. This preset alone does not make Windows
  arm64 a release target.
- REQ-SEQ-250024: The packaging logic MUST be reusable by other PHU plugins.
  Product-specific names, versions, bundles and `Dependency`s MUST stay
  separated from shared packaging logic. This spec does not require changes to
  other repositories.
- REQ-SEQ-250025: Every `Installer` MUST be built and published by the existing
  release workflow.
- REQ-SEQ-250004: The release workflow MUST replace the Windows and macOS ZIP
  releases with `Installer`s.
  The release workflow MUST retain the `PortableArchive` as a Linux fallback.
  The release workflow MUST publish the user guide with every release.
- REQ-SEQ-250005: Every `Installer` MUST build on the GitHub Actions runner of its
  own platform. Local builds support only the developer machine's platform and
  architecture. The project MUST NOT add local cross-building tooling.
- REQ-SEQ-250006: The project MUST NOT add installer-specific automated tests or
  mandatory manual installer checks. Existing plugin build and test workflows
  remain unchanged.

### S-SEQ-2502: Packaging and Installation

- The packaging uses CMake install rules and CPack where practical.
  CPack alone does not provide `Dependency` bootstrapping and does not
  guarantee correct platform-specific destinations.
- REQ-SEQ-250028: The Windows `Installer` MUST be a single executable.
- REQ-SEQ-250029: The macOS `Installer` MUST be a `.pkg` package.
- REQ-SEQ-250030: The release workflow MUST provide a DEB `Installer` for each Linux release architecture.
- REQ-SEQ-250031: The release workflow MUST provide an RPM `Installer` for each Linux release architecture.
- REQ-SEQ-250003: The Windows `Installer` MUST build in CI with tools whose terms
  permit free use for this project.
  The Windows `Installer` build MUST NOT require acceptance of a license
  agreement that demands a maintenance fee or a paid license.
  Rationale: the project is donationware. A fee-bound toolkit would block CI
  builds.
- REQ-SEQ-250008: Every `Installer` MUST install the plugin system-wide.
  The Windows `Installer` and the macOS `Installer` MUST request
  administrator privileges.
  The macOS and Linux `Installer`s MUST install complete plugin bundles.
  The Windows `Installer` MUST install the x64 plugin binary directly instead
  of the bundle:

  | Platform | Destination |
  |---|---|
  | Windows `VST3` | Standard 64-bit Common Files `VST3\PHUplugins\phu-sequential.vst3` file |
  | macOS `VST3` | `/Library/Audio/Plug-Ins/VST3/PHU/` |
  | macOS `AU` | `/Library/Audio/Plug-Ins/Components/` directly |
  | Linux DEB `VST3` | `/usr/lib/vst3/PHU/` |
  | Linux RPM `VST3` | `/usr/lib64/vst3/PHU/` |

- REQ-SEQ-250026: The Windows `Installer` MUST resolve the Windows destination through the OS.
- REQ-SEQ-250027: The Windows `Installer` MUST NOT hard-code a drive letter.
- The single-file Windows format is deprecated by Steinberg and may not work
  in all hosts.
  An `AU` destination inside a `PHU` subfolder requires a separate
  compatibility decision.
- REQ-SEQ-250009: The macOS `Installer` MUST install `VST3` and `AU` together.
  The `PortableArchive` MUST support manual per-user installation to
  `~/.vst3/PHU/` and document its compatibility limits.
- REQ-SEQ-250010: Reinstall and upgrade MUST replace the product's installer-owned
  files. The replacement MUST NOT leave duplicates or obsolete files.
- REQ-SEQ-250011: Removal MUST remove only the product's installed files and
  metadata. Removal MUST NOT remove other PHU products, shared `Dependency`s,
  or user presets and data.
  The Windows `Installer` MUST provide an uninstaller. Linux removal MUST use
  the package manager. The macOS removal documentation MUST cover the product
  bundles and the package receipt. The macOS documentation MUST NOT claim that
  receipt removal deletes files.
- REQ-SEQ-250001: An `Installer` with a final page MUST show the `DonationUrl` as a clickable link on that page.
  An `Installer` without a final page MUST print the `DonationUrl` in its final output.
  The `DonationUrl` link MUST NOT block, delay or change the installation
  result. The `Installer` MUST NOT require a donation.
  The `DonationUrl` is defined in S-SEQ-1401 (`UI`).

### S-SEQ-2503: Dependencies and Compatibility

- REQ-SEQ-250013: The Windows `Installer` MUST bundle the official Microsoft
  Visual C++ x64 redistributable so installation works offline.
  The build MUST verify the bundled download. The build MUST check the
  redistributable version against the compiler runtime requirement. The
  project MUST keep the bundled redistributable version current.
  Redistribution MUST respect Microsoft's redistribution terms.
- REQ-SEQ-250014: The Windows `Installer` MUST check for an installed compatible
  runtime at least as recent as the MSVC build tools.
  The Windows `Installer` MUST install the bundled runtime only if the check
  fails. The Windows `Installer` MUST NOT downgrade a shared runtime. The
  Windows `Installer` MUST NOT uninstall a shared runtime.
- REQ-SEQ-250015: The Windows `Installer` MUST show the plugin, destination and
  `Dependency` status before installation. The page MUST provide Install and
  Cancel controls.
  The Windows `Installer` MUST cancel the plugin installation when the user
  declines a required `Dependency`. The Windows `Installer` MUST present a
  final summary including `Dependency` status.
  The macOS `Installer` MUST use the native installer summary including
  `Dependency` status. Linux MUST use the package manager's native
  confirmation and result reporting. Linux dependency prompts and final
  summaries vary by frontend and are not guaranteed.
- REQ-SEQ-250002: The Windows `Installer` MUST display the `ProductImage` on the
  page shown before installation starts. The Windows `Installer` MUST display
  the `ProductImage` on the final summary page.
- REQ-SEQ-250017: The Windows `Installer` MUST report `Dependency` installation
  failures explicitly. The Windows `Installer` MUST report reboot requirements
  explicitly. The Windows `Installer` MUST NOT report a usable installation
  when a required runtime is unavailable.
- REQ-SEQ-250018: Linux DEB and RPM packages MUST declare dependency metadata for
  the actual runtime libraries. Package managers may require network access to
  obtain missing dependencies.
  The Linux packages MUST target current Debian stable, Ubuntu LTS and Fedora
  on both supported architectures where those distributions support them. The
  Linux packages MUST build against compatible distribution baselines. Other
  distributions are best-effort through the `PortableArchive`.
- REQ-SEQ-250019: The Windows `Installer` MUST be published unsigned initially.
  macOS packages MUST be published unsigned and non-notarized initially.
  The release documentation MUST explain SmartScreen and Gatekeeper
  limitations. The release documentation MUST provide safe user instructions.
  The project MUST NOT promise warning-free installation.

### S-SEQ-2504: Existing Installations and Releases

- REQ-SEQ-250020: The `Installer` MUST NOT automatically detect or remove legacy
  manual copies. The release documentation MUST document manual identification
  and removal of old copies. The release documentation MUST warn about
  duplicate plugin discovery.
- REQ-SEQ-250021: Release assets MUST identify product, version, OS, architecture
  and package format. Release assets MUST preserve release and prerelease
  identity in naming and package metadata.
  The packaging MUST reject unsupported version mappings instead of silently
  mislabeling a package.
- REQ-SEQ-250022: Packaging and publication MUST fail when a required build or
  installer asset is missing. Packaging and publication MUST fail when a
  packaging command fails.
- A successful build does not prove that an `Installer` or plugin works in a
  host.

References: [VST3 locations](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Locations+Format/Plugin+Locations.html),
[Microsoft VC++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist),
[CPack productbuild](https://cmake.org/cmake/help/latest/cpack_gen/productbuild.html),
[Apple Developer ID](https://developer.apple.com/developer-id/).
