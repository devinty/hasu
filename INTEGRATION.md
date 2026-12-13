# Desktop integration contract

Desktop 0.1.0-alpha.1 consumes Kernel ABI 1 and Motion module 1.0. Dependencies.cmake pins the verified Git commits. The adapter checks ABI before opening a workspace and frees kernel buffers through the library. It is used on its owning GUI thread. Phase 0 limits imports to 32 MiB and demonstrates a single-question examination.

Dependency owners propose shared contract changes in their own repositories and review them with Desktop before merge. Document compatibility and run the affected tests. Verify the new API with local overrides, update the commit pin, then rerun integration from a clean default build. A breaking update needs a new ABI or QML major and a Desktop migration. Keep mutable branches out of pins.

A new workspace opens with no educational content. Desktop remembers the selected folder and uses the Kernel workspace summary to restore the question count and last completed result. Synthetic fixtures live in tests and are absent from the production target.
