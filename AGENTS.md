# Hasu Desktop instructions

Own Qt/QML presentation, navigation, workspace lifecycle, file dialogs, pinning and the Qt adapter. Consume Kernel's C ABI and Motion's public QML API. Prohibited dependencies include SQLite in Desktop, kernel internals and duplicated assessment logic. Work within this repository.

Run a pinned build and verify empty startup and the import-to-result flow. Keep synthetic fixtures exclusively in automated tests. Use local overrides for coordinated changes and follow docs/INTEGRATION.md before updating dependency pins. Never ship question banks or presets.
