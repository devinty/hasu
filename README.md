# Hasu Desktop

Hasu Desktop is a native Qt/QML offline study application built on Hasu Kernel and Hasu Motion. On first launch, onboarding offers the application data folder as a suggested empty workspace; you can choose another folder or pass `--workspace FOLDER`. Desktop remembers the selected folder only after Kernel confirms it opened.

## Quick Start

### From Source (CMake)
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/hasu-desktop
```

## Build Options

To stage an installation or create a Linux tarball:
```bash
cmake --install build --prefix /path/to/stage
# or
cpack --config build/CPackConfig.cmake -G TGZ -B build
```

Requires Qt 6.8.2 with Quick, Quick Controls, Shader Tools and matching QML runtime modules including Dialogs. The Settings screen reports the release string from `cmake/VERSION.cmake`. Kernel's build uses SQLite 3.46.1, nlohmann/json 3.11.3 and ICU 76.1; Desktop does not access SQLite directly. Default builds fetch the exact commits pinned in `cmake/Dependencies.cmake`. For local dependency development, use `-DHASU_KERNEL_SOURCE=/path/to/hasu-kernel` and `-DHASU_MOTION_SOURCE=/path/to/hasu-motion`. Optional `-DHASU_FANCY_REFERENCE=/path/to/fancy.ai` enables a read-only test oracle.

See [integration contract](docs/INTEGRATION.md), [architecture](docs/ARCHITECTURE.md), [roadmap](docs/ROADMAP.md), [extraction report](docs/EXTRACTION.md), and [verification](docs/VERIFICATION.md). MIT licensed.
