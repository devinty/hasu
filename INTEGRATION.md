# Desktop integration contract

Desktop 0.1.0-alpha.1 consumes Kernel ABI 1 and Motion module 1.0. Dependencies.cmake pins the verified Git commits. One long-lived `hasu::Client` is constructed, used, and closed exclusively on the `KernelWorker` thread. The worker checks ABI compatibility before opening a workspace and serializes workspace lifecycle and operation requests through job IDs; the GUI-facing `Workspace` only projects asynchronous state and results. Desktop makes no assumption that Kernel handles are thread-safe, and Kernel buffers are freed through the library. Phase 0 limits imports to 32 MiB and demonstrates a single-question examination.

Dependency owners propose shared contract changes in their own repositories and review them with Desktop before merge. Document compatibility and run the affected tests. Verify the new API with local overrides, update the commit pin, then rerun integration from a clean default build. A breaking update needs a new ABI or QML major and a Desktop migration. Keep mutable branches out of pins.

A new workspace opens asynchronously with no educational content. Desktop remembers the selected folder only after Kernel confirms the open and uses the Kernel workspace summary to restore the question count and last completed result. Synthetic fixtures live in tests and are absent from the production target.

Kernel ABI 1 exposes `question.list`, `question.import` and `question.export`, but no per-question update or delete operation. Desktop can browse, filter and inspect preserved records, and import/export the bank; individual question editing and deletion remain blocked until a coordinated Kernel API is available. Do not emulate those operations in Desktop.
