# S-SEQ-1000013: Installer Design

**Status:** local Windows packaging uses Inno Setup (D-SEQ-69), macOS packaging uses
CPack productbuild, and Linux packaging uses CPack DEB, RPM and ZIP generators.
Installer behavior has not been tested. Release integration is planned. Implements
[spec S-SEQ-25](../../spec/23-installers.md).
The spec governs behavior. Keep the packaging small and reusable for other PHU
plugins without introducing a separate framework.

## S-SEQ-1001301: Scope and Build Locations

- Use a separate CMake packaging project and platform-specific packaging files;
  do not add installer logic to the existing application build. Pass it the
  already-built bundles and release version explicitly. Separate product name,
  stable package identities and guide location from shared logic. Other
  repositories are not changed.
- Use the existing [release workflow](../../.github/workflows/release.yml) and
  its reusable platform workflows. Build Windows, macOS and Linux packages on
  their respective GitHub-hosted runners; use compatible Linux distribution
  environments on those runners. The Windows toolkit must satisfy `REQ-SEQ-250003`
  (free use, no fee-based license acceptance in CI).
- Local packaging is supported only for the host OS and architecture. Do not
  add cross-build tooling for local installer builds.
- Do not add automated installer tests, mandatory manual installer checks or a
  separate installer-test approval gate for now. Existing plugin tests and
  validation in the build workflows remain in place. Building a package is not
  proof of successful installation or host discovery.

## S-SEQ-1001302: Packaging

The separate packaging project consumes complete, already-built JUCE bundles.
The caller supplies the application build directory and builds the required
plugin targets before packaging. The Windows installer packages the x64 binary
from the bundle; use CMake install rules for staging where appropriate on other
platforms. Do not install into system plugin folders during a build. Use CPack
where appropriate.

The local Windows packaging entry point is `packaging/CMakeLists.txt` and its
`installer-windows-x64` preset. It accepts `PHU_PLUGIN_BUILD`,
`PHU_RELEASE_TAG`, `PHU_REDIST` and `PHU_PRODUCT_IMAGE`; it reads the VST3
bundle and compiler metadata from the application build, checks the plugin
version and pinned runtime, and invokes the Inno Setup command-line compiler
with product data passed as defines. See the
[build instructions](../../README.md#local-windows-installer).
No application CMake files or release workflows are changed.

On Windows, the installer checks the runtime registry to decide whether to offer
the redistributable. Before installing, it independently verifies the versions
of the x64 runtime DLLs on the target system; consent alone does not satisfy
this check.

For CMake-based packaging, reuse the existing OS, architecture and build-type
preset mixins where practical. Add opt-in installer configure/build presets only
where they simplify local and runner builds; avoid duplicating application settings.
Use separate build directories when packaging configuration or Linux baselines
would otherwise conflict. Keep ordinary application presets unchanged. CPack
package presets are optional: they require preset schema version 6 or later
(the current file uses version 5), so upgrade the schema only if useful.
Presets must not imply support for local cross-building.

| Platform | Package | Installed bundles |
|---|---|---|
| Windows x64 | Inno Setup `.exe`, containing the plugin and VC++ runtime | Common Files `VST3\PHUplugins\phu-sequential.vst3` |
| macOS x64, arm64 | CPack productbuild `.pkg` | `/Library/Audio/Plug-Ins/VST3/PHU/` and `/Library/Audio/Plug-Ins/Components/` |
| Linux x64, arm64 | CPack DEB and RPM, plus portable ZIP | DEB: `/usr/lib/vst3/PHU/`; RPM: `/usr/lib64/vst3/PHU/` |

**Windows.** Build one installer executable with Inno Setup 6.6 (D-SEQ-69); keep
custom UI and logic minimal. Resolve 64-bit Common Files through
Windows. The flat single-file VST3 format is deprecated by Steinberg and may not
be recognized by all hosts; bundle resources are not installed. Bundle the
official x64 VC++ redistributable for offline installation,
pin and verify its download, and check its version against the compiler's runtime
requirement. Detect an existing compatible or newer runtime through the
`VisualStudio\14.0\VC\Runtimes\x64` registry values. If the runtime is missing or
too old, ask permission before installing it; declining cancels the plugin
installation. Report runtime failures and reboot requirements, and include the
dependency outcome in the final summary. Do not uninstall a shared runtime.
The introductory page identifies the plugin and destination, shows the
runtime status and the `ProductImage` (REQ-SEQ-250002), and provides Install and
Cancel controls. The final page shows the donation link (REQ-SEQ-250001) and the
`ProductImage`.
Use a stable `AppId` so reinstall and upgrade replace the product's installer-
owned files, and let the toolkit manage product files and uninstall registration.

**macOS.** Install both formats together using stable package identities and
bundle replacement semantics. The local packaging presets verify both bundles'
versions and architectures and require a native host; Rosetta-based x64
packaging on Apple Silicon is not supported. A required CPack component carries
both bundles with a component plist that disables relocation and uses atomic
bundle replacement. Its receipt identifier is
`com.phuplugins.phu-sequential.plugins`. A custom distribution template adds
the native conclusion, which identifies the formats and states that no
additional dependencies were installed. See the
[local build and removal instructions](../../README.md#local-macos-installer).
Forgetting a receipt does not remove files.

**Linux.** Build against compatible Debian stable, Ubuntu LTS and Fedora
baselines for each supported architecture. Use distribution tooling to derive
dependencies from the built plugin and include necessary dynamically loaded
libraries. Produce the portable ZIP from a documented compatible baseline;
document manual installation to `~/.vst3/PHU/` and its compatibility limits.
The native packaging presets select DEB on Debian/Ubuntu or RPM on Fedora and
also produce a ZIP. `dpkg-shlibdeps` and RPM automatic dependency generation
cover linked libraries; the product data lists JUCE's dynamically loaded X11
libraries separately. Input validation checks the ELF architecture and VST3
manifest version. Asset names include the distribution and version used for
the build. The portable release baseline is Ubuntu 24.04 LTS. See the
[local instructions](../../README.md#local-linux-installer-and-portable-zip).
Package managers handle installation, removal, dependencies and their own UI.

All installers are initially unsigned, and macOS packages are not notarized.
Document SmartScreen and Gatekeeper limitations and safe user instructions.

**Donation link (spec REQ-SEQ-250001, D-SEQ-67).** `packaging/CMakeLists.txt` extracts the URL from `constants::donation::url` in `lib/sequencing/Constants.h` (file(STRINGS) + regex) and passes it to the packaging scripts. Windows Inno Setup uses a link on the final page. macOS productbuild uses a link in the custom conclusion HTML. Linux DEB/RPM packages print the URL to stdout after installation; failures of this print never fail the installation. The Linux portable ZIP includes the URL in its installation instructions.

## S-SEQ-1001303: Lifecycle and Existing Copies

Reinstall and upgrade replace the product's installer-owned files without
duplicates or obsolete files. Removal must preserve presets, other products and
shared dependencies. Fail clearly on conflicts and errors.

Do not detect or remove legacy manual copies automatically. Document how to
identify and remove them manually and warn about duplicate discovery.

## S-SEQ-1001304: Versioning and Release Workflow

Use the release tag for plugin and package identity. Accept `vM.m.p` and
`vM.m.p-rcN`, with no leading zeroes except `0`, `M` and `m` in 0..255,
`p` in 0..64, and `N` in 1..998. Reject unsupported tags before packaging.
For Windows, set Inno Setup's `AppVersion` and `VersionInfoProductTextVersion`
to the release tag without its leading `v`, including `-rcN` when present.
This preserves prerelease identity in the installed application's version
metadata and the installer's textual product version. Set the numeric
`VersionInfoVersion` and `VersionInfoProductVersion` to `M.m.p.N` for an RC
and `M.m.p.999` for a final release. The installer records this numeric
version in product-owned, system-wide installation metadata after a successful
install. Its setup script compares the incoming version with the recorded
version and rejects downgrades; matching versions permit reinstall. If an
installer-owned installation exists but its recorded version is missing or
invalid, report the error rather than assuming an upgrade. Uninstall removes
the product-owned version metadata.

Use the numeric mapping `M.m.(p*1000+N)` for an RC and
`M.m.(p*1000+999)` for a final release for the macOS receipt, and
`M.m.p~rcN` / `M.m.p` for Linux. Preserve the full tag in asset names and
user-visible release information; use `M.m.p` as the JUCE plugin version.
Keep package upgrade identities stable across releases.

The existing release workflow orchestrates the platform builds, guide generation
and publication. Extend the existing reusable build workflows with opt-in
packaging; ordinary CI remains independent of packaging tools. Upload uniquely
named assets per OS, architecture, format and Linux baseline. Publish only after
the required build jobs succeed and all expected assets exist. Publish the PDF
guide as a separate release asset or otherwise make it readily accessible.
Pass release inputs as data and grant write permissions only where needed.

## S-SEQ-1001305: Windows Installer Toolkit

The Windows toolkit is Inno Setup 6.6 (D-SEQ-69, `REQ-SEQ-250003`). Its source and official
binaries are free under the [Inno Setup License](https://jrsoftware.org/isinfo.php)
for commercial and non-commercial products. Building an installer requires no
EULA acceptance, in CI or elsewhere.

- Since Inno Setup 6.5.0, the authors request that commercial users purchase a
  support license. The request is not a condition of the license; donationware
  alone creates no obligation. Treating the request as binding is a maintainer
  decision, not a licensing requirement.
- Pin the toolkit version; recheck its terms when upgrading. An Inno Setup 7
  release is announced; review its license before adopting it.
- The produced installer carries no additional toolkit redistribution
  obligations. The VC++ redistributable has separate Microsoft redistribution
  terms. This summary is not legal advice.

The previous design used WiX 7.0.1 (MS-RL source, OSMF binary EULA). It was
replaced because official WiX v6 and later binaries require EULA acceptance in
CI and a maintenance fee at or above US$10,000 annual revenue, which
`REQ-SEQ-250003` rules out. The WiX packaging sources under `packaging/windows/`
were removed by the toolkit switch. Inno Setup
was chosen over NSIS 3.13 (zlib license, also obligation-free) for lower
scripting maintenance: registry version checks, redist chaining with reboot
handling, custom first and final pages and the donation link map to compact,
readable Pascal Script. The MSI layer is dropped with the toolkit; the stable
`AppId` replaces the WiX bundle and MSI upgrade identities, and Windows version
metadata and downgrade handling use the scheme in S-SEQ-1001304.

References: [Inno Setup](https://jrsoftware.org/),
[Inno Setup license](https://jrsoftware.org/isinfo.php),
[Inno Setup AppVersion](https://jrsoftware.org/ishelp/topic_setup_appversion.htm),
[Inno Setup VersionInfoProductTextVersion](https://jrsoftware.org/ishelp/topic_setup_versioninfoproducttextversion.htm),
[Inno Setup VersionInfoVersion](https://jrsoftware.org/ishelp/topic_setup_versioninfoversion.htm),
[Inno Setup 6.5.0 announcement](https://groups.google.com/g/innosetup-announce/c/xFoxpW036-w),
[VST3 locations](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Locations+Format/Plugin+Locations.html),
[Microsoft runtime deployment](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files).
