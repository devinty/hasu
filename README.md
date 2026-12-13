# Hasu Desktop

Hasu is a Qt/QML reference application for Hasu Kernel and Hasu Motion. It opens a persistent workspace in your application data folder by default. Choose a workspace folder in the app or use --workspace FOLDER. Your chosen folder opens again on restart. Import a local question JSON, JSON Lines or CSV file to run a one-question examination and see calculated results.

    cmake -S . -B build -G Ninja
    cmake --build build
    ctest --test-dir build --output-on-failure
    ./build/hasu-desktop

Requires Qt 6.8.2 with Quick, Quick Controls, Shader Tools and matching QML runtime modules including Dialogs, plus SQLite 3.46.1, nlohmann/json 3.11.3 and ICU 76.1. Default builds fetch pinned commits. Use -DHASU_KERNEL_SOURCE=/path/to/hasu-kernel and -DHASU_MOTION_SOURCE=/path/to/hasu-motion for local development. Optional -DHASU_FANCY_REFERENCE=/path/to/fancy.ai enables a read-only test oracle.

See [integration contract](INTEGRATION.md), [extraction report](EXTRACTION.md), and [hardening verification](VERIFICATION.md). MIT licensed. Production builds contain no questions or profiles.
