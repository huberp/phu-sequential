# phu-sequential

A VST3 MIDI effect arpeggiator sequencer. See [spec/README.md](spec/README.md) for the complete specification.

**Using the plugin?** Read the [User Guide](docs/USER_GUIDE.md) (also shipped as `USER_GUIDE.pdf` in every release zip).

## Prerequisites

- CMake 3.31.6 or later
- C++20 compatible compiler (GCC, Clang, or MSVC)
- For Linux: X11 development libraries (see `scripts/install-linux-deps.sh`)
- For macOS: Xcode Command Line Tools
- For Windows: Visual Studio 2022 with C++ workload

Windows installer builds use Inno Setup 6.6, which is free to use for this
project (see [D-SEQ-69](docs/architecture/10-design-decisions.md) and the
[installer design](docs/architecture/13-installers.md#135-windows-installer-toolkit)
for licensing notes and redistribution obligations). Installer release
integration is not yet implemented.

## Configure

```bash
# Linux x64
cmake --preset linux-x64-vst3-release

# macOS ARM64 (Apple Silicon)
cmake --preset macos-arm64-release

# Windows x64
cmake --preset windows-x64-vst3-release
```

## Build

```bash
# Linux x64
cmake --build --preset linux-x64-vst3-release-build

# macOS ARM64
cmake --build --preset macos-arm64-release-build

# Windows x64
cmake --build --preset windows-x64-vst3-release-build
```

### Local Windows installer

The separate packaging project requires the Windows x64 Release plugin build,
Inno Setup 6.6, and the pinned
Microsoft x64 redistributable. Download the
[redistributable](https://download.visualstudio.microsoft.com/download/pr/78d061c5-9ef3-42ab-98ed-3309d1095dc4/9C02C9ED120F671B900E6B9471D890E3B2414117A7E53F4AE2E855466FA2B7C9/VC_redist.x64.exe);
the build checks its SHA-256, Microsoft signature and version.
The installer uses the default editor screenshot as its product image; set
`PHU_PRODUCT_IMAGE` to a PNG or BMP to use another image. If Inno Setup is not
installed in its usual location or on `PATH`, set `ISCC_EXECUTABLE` to `ISCC.exe`.

```powershell
cmake -S packaging --preset installer-windows-x64 `
  "-DPHU_RELEASE_TAG=v1.0.0" "-DPHU_REDIST=C:\path\to\VC_redist.x64.exe"
cmake --build build\installer-windows-x64 --config Release
```

For example, append `"-DISCC_EXECUTABLE=C:\path\to\ISCC.exe"` to the configure
command when using a portable Inno Setup installation.
The release tag's numeric version must match the built plugin. The output is
`build\installer-windows-x64\phu-sequential-v1.0.0-windows-x64.exe`.
This is a local unsigned build, not a published release. It does not remove
older manually installed copies; remove unwanted duplicates yourself.
It installs a single VST3 file under `VST3\PHUplugins`; Steinberg has deprecated
this format, so some hosts may not recognize it.
Before distribution, fulfill the Microsoft redistribution obligations
described in the installer design.

### Local macOS installer

On a native Apple Silicon Mac, build both Release plugin formats first, then
configure and build the package:

```bash
cmake --preset macos-arm64-release
cmake --build --preset macos-arm64-release-build
cmake -S packaging --preset installer-macos-arm64 -DPHU_RELEASE_TAG=v1.0.0
cmake --build build/installer-macos-arm64 --config Release --target installer
```

For an Intel Mac, substitute `macos-x64-release`,
`macos-x64-release-build`, `installer-macos-x64` and
`build/installer-macos-x64`, respectively. Packaging checks that both bundles
match the tag's numeric plugin version and the native architecture. Rosetta
cross-packaging is not supported. The output is, for example,
`build/installer-macos-arm64/phu-sequential-v1.0.0-macos-arm64.pkg`.

The package is unsigned and not notarized. Gatekeeper may block it or the
plugin. Obtain it from a trusted source and verify it before using the macOS
Privacy & Security controls to allow it; do not disable Gatekeeper globally.
The installer does not find or remove older manually installed copies; inspect
your system and user plugin folders and remove unwanted duplicates yourself,
or hosts may discover the plugin more than once.

To remove this installer-owned version, remove only these two exact bundles,
then forget its receipt:

```bash
sudo rm -rf "/Library/Audio/Plug-Ins/VST3/PHU/phu-sequential.vst3"
sudo rm -rf "/Library/Audio/Plug-Ins/Components/phu-sequential.component"
sudo pkgutil --forget com.phuplugins.phu-sequential.plugins
```

Forgetting the receipt does not delete files. These commands do not remove user
presets, shared dependencies, other products or separately installed copies.

### Local Linux installer and portable ZIP

Build on a native x64 or arm64 Debian, Ubuntu or Fedora system with the plugin
build prerequisites, CMake 3.31.6 or later and the distribution packaging tools
(`binutils` plus `dpkg-dev` on Debian/Ubuntu or `rpm-build` on Fedora). For release-compatible
assets, build the plugin and package on the target distribution's compatible
baseline; the portable ZIP baseline is Ubuntu 24.04 LTS. A package made on a
newer distribution may require newer libraries and may not run on older ones.

On x64, build the Release plugin and package it with:

```bash
cmake --preset linux-x64-vst3-release
cmake --build --preset linux-x64-vst3-release-build
cmake -S packaging --preset installer-linux-x64 -DPHU_RELEASE_TAG=v1.0.0
cmake --build build/installer-linux-x64 --target installer
```

For arm64, replace `x64` with `arm64` in these commands. Packaging verifies the
bundle architecture and numeric version. The output directory contains a DEB
on Debian/Ubuntu or an RPM on Fedora, plus a portable ZIP. Each filename
includes the release tag, architecture and build distribution/version.

Install the package with your distribution's package manager and remove
`phu-sequential` with that manager. For the ZIP, follow its `INSTALL.txt` to
copy the complete bundle to `~/.vst3/PHU/`. Existing manual copies are not
removed automatically; inspect and remove unwanted duplicates yourself to
avoid duplicate discovery. The ZIP does not install system dependencies and
its compatibility outside the build baseline is best-effort.

## Test

```bash
# Run Catch2 tests for the core library
cmake --build --preset linux-x64-vst3-release-build --target SequentialCoreTests

# Run all tests (no ctest presets exist; use --test-dir)
ctest --test-dir build/linux-x64-vst3-release --output-on-failure
```

### Host trace (debugging timing issues in a DAW)

Configure with `-DPHU_ENABLE_HOST_TRACE=ON` and rebuild the plugin with:

```bash
# Configures windows release build with host trace file the build as usual
cmake --preset windows-x64-vst3-release -DPHU_ENABLE_HOST_TRACE=ON
```

Each plugin instance then writes
`<Documents>/phu-sequential/host-traces/trace-<date>-<time>.txt`. Replay a trace and get a readable report
(`<trace>.report.txt`) with:

```bash
PHU_HOST_TRACE_FILE=/path/to/trace.txt ./SequentialAdapterTests "[.host-trace-replay]"
```

See [docs/architecture/06-juce-adapter.md](docs/architecture/06-juce-adapter.md) S-SEQ-1000608.

## Linux-Specific Setup

If you're on Linux, first install the required dependencies:

```bash
sudo bash scripts/install-linux-deps.sh
```

This installs JUCE build requirements: X11 libraries, ALSA, Jack, FreeType, and Fontconfig.

## Project Layout

- `lib/` — Reusable core library without JUCE (SequentialCoreLib)
- `src/` — JUCE plugin adapter (phu-sequential VST3/AU)
- `tests/` — Catch2 tests for the core library
- `cmake/` — Build configuration (JUCE, Catch2, compiler flags)
- `.github/workflows/` — CI on Windows, macOS, Linux

## Documentation

- `spec/arp-spec.md` — Complete plugin specification
- `docs/architecture.md` — Code architecture and module organization
