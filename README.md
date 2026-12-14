# Hasu Desktop

Hasu Desktop is a native Qt/QML study application built on Hasu Kernel and Hasu Motion. It creates an empty workspace in the application data folder by default, or you can choose a folder in the app or pass `--workspace FOLDER`; the selected folder is remembered after Kernel confirms it opened.

Browse, filter and inspect a question bank; import local JSON, JSON Lines or CSV files and export a portable JSON bank; create and save study-set configurations; take Kernel-selected examinations; and review results, recorded attempts and Kernel-provided learning analytics. Settings persist theme, reduced-motion preference, onboarding state and workspace selection. Question editing and deletion are not available with the pinned Kernel ABI; Desktop does not emulate those operations. Production builds contain no bundled questions or certification presets.

    cmake -S . -B build -G Ninja
    cmake --build build
    ctest --test-dir build --output-on-failure
    ./build/hasu-desktop

Requires Qt 6.8.2 with Quick, Quick Controls, Shader Tools and matching QML runtime modules including Dialogs. Kernel's build uses SQLite 3.46.1, nlohmann/json 3.11.3 and ICU 76.1; Desktop does not access SQLite directly. Default builds fetch the commits pinned in `Dependencies.cmake`. For local dependency development, use `-DHASU_KERNEL_SOURCE=/path/to/hasu-kernel` and `-DHASU_MOTION_SOURCE=/path/to/hasu-motion`. Optional `-DHASU_FANCY_REFERENCE=/path/to/fancy.ai` enables a read-only test oracle.

See [integration contract](INTEGRATION.md), [roadmap](ROADMAP.md), [extraction report](EXTRACTION.md), and [hardening verification](VERIFICATION.md). MIT licensed.
