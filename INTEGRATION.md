# Desktop integration contract

Desktop 0.1.0-alpha.1 consumes Kernel ABI 1 and Motion QML module 1.0. `Dependencies.cmake` pins Kernel `08b608e5feeaed35e49d11b773ed76c52cd946e8` and Motion `6068e26fa2875bafaf3e1baf3facb66119c481b6`. One long-lived `hasu::Client` is constructed, used, and closed exclusively on the `KernelWorker` thread. The worker checks ABI compatibility before opening a workspace and serializes workspace lifecycle and operation requests through job IDs; the GUI-facing `Workspace` projects asynchronous state and results. Kernel response buffers are freed through the library. Local imports are limited to 32 MiB.

Dependency owners propose shared contract changes in their own repositories and review them with Desktop before merge. Keep mutable branches out of pins. Verify candidates through `HASU_KERNEL_SOURCE` and `HASU_MOTION_SOURCE` local CMake overrides; change permanent pins only after the current pinned baseline is green and the project owner approves. A breaking update needs a new ABI or QML major and a Desktop migration.

A new workspace opens asynchronously with no educational content. Desktop remembers the selected folder only after Kernel confirms the open and uses the Kernel workspace summary to restore the question count and last completed result. Desktop owns presentation, navigation, file dialogs, and workspace lifecycle; Kernel owns storage, import interpretation, allocation, examination, scoring, review policy, and analytics. Motion is consumed only through its public QML module. Desktop never accesses SQLite or Kernel internals. Synthetic fixtures live in automated tests and are absent from the production target.

The pinned Kernel ABI exposes `question.list`, `question.import`, and `question.export`, but no per-question update or delete operation. Desktop can browse, filter, inspect preserved records, and import/export the bank; editing and deletion are unavailable and must not be emulated in Desktop.

## Evaluated upstream candidates

These are compatibility evaluations only; the permanent dependency pins remain unchanged.

| Dependency | Candidate | Contract findings |
| --- | --- | --- |
| Kernel | `devinty/hasu-kernel` `24ce48432129c61d4fc1f32ebd3b7d474ce64cc6` (`feature/storage-scalability`) | ABI 1, existing symbols/statuses/operations, and existing operation semantics are retained. Adds `question.page`, `question.revise`, and `question.revisions`; schema 1/2 workspaces upgrade transactionally to schema 3. `learning.analytics` remains the aggregate public operation; per-question evidence is maintained incrementally by Kernel. |
| Motion | `devinty/hasu-motion` `d3159efc78e771521565e80069a96c138bc43308` (`0.2.0-alpha.1`) | Keeps `Hasu.Motion 1.0`; its public contract states that the `0.1.0-alpha.1` names, properties, defaults, and theme colors remain backward-compatible. Adds public `FocusRing`, `Reveal`, `StaggerGroup`/`StaggerItem`, `ContainerTransform`, `SharedElement`, `InkHalo`, `TogglePill`, `ExpressiveText`, shader effects, and gesture components. Requires Qt `ShaderTools` and provides software-rendering fallbacks. |

The candidate Kernel `question.page` accepts `limit` (1–1000), an exclusive `after` row cursor, exact exam/section/topic/type filters, and literal prompt-prefix search. It returns ordered rows with revision, question, context, and a next cursor. Each page is its own read snapshot, so Desktop must refresh after edits and reject stale query/page completions. The existing Desktop bank adapter uses `question.list` and holds the full bank; its current local search is not the candidate's prefix-search contract. The UI must explain the prefix semantics rather than silently duplicating or changing Kernel filtering.

`question.revise` requires the row, expected revision, and a complete replacement question. Desktop must preserve unknown fields, let Kernel reject stale revisions with `HASU_CONFLICT`, and offer `question.revisions` for revision history. The candidate still has no delete operation; deletion remains blocked.

## Schema 3 migration and backup requirements

Kernel upgrades schema 1/2 workspaces to schema 3 in a transaction when opened. Schema 3 adds indexed projections and archived question revisions; migration also replays completed sessions in chronology order to rebuild learning evidence. An older Kernel rejects schema 3. Before adopting this pin, Desktop must offer an explicit, user-authorized backup of the **closed workspace directory**, verify the copy, and only then open the source with the new Kernel. If backup creation or verification fails, do not proceed with the upgrade. The user must retain the backup for rollback/downgrade because opening with an older Kernel will fail.

`question.export` is not a workspace backup: it includes current question values and context, but not attempts, profiles, review schedules, or revision history. Do not present an export as a recovery backup, and do not read SQLite to implement the copy or migration.

## Staged integration plan

1. Keep the pinned baseline green; obtain owner approval before changing either permanent pin.
2. Move bank browsing to serialized worker-owned `question.page` requests with bounded pages, cursor/query generations, cancellation, stale-response rejection, exact Kernel filters, and explicit prefix-search copy. Retain only the visible/current pages needed by the model rather than loading `question.list` for the whole workspace.
3. If question editing is approved, add an editor that sends complete preserved records with expected revisions, presents conflicts/revision history, and never offers unsupported deletion.
4. Implement the authorized closed-workspace backup gate before opening a workspace with the schema-3 Kernel; test backup failure, migration failure, successful upgrade, and refusal by the old Kernel without adding direct database access.
5. Keep analytics policy in Kernel. Validate that completion updates its evidence incrementally and that Desktop continues to display the `learning.analytics` aggregate; do not create a Desktop-side analytics cache or scoring rules.
6. Adopt Motion components incrementally where they replace generic Desktop-owned UI: first `FocusRing` and reusable entrance choreography, then evaluate `TogglePill`/`InkHalo` where appropriate. Consider shader backdrops only after profiling; avoid duplicating Motion primitives or adding effects to every screen.

## Performance and validation notes

The current full-bank request/model has memory proportional to the complete bank and creates a single serialized JSON response. A bounded page should reduce Desktop's live question-model and response memory to roughly the requested page size, at the cost of more worker requests and cursor/filter state; choose a modest default and measure page latency and resident memory on representative large test fixtures. Schema-3 indexes, revision archives, and chronological replay add disk use and first-open work. Motion shader resources and effects can consume GPU memory or add software-renderer work; use software fallbacks and profile before enabling them broadly. No performance benchmark was run as part of this compatibility evaluation.

Kernel and Motion candidates were each configured through their local override independently and together. All four Desktop tests passed in all three Release builds: `desktop_integration`, `desktop_units`, `desktop_screenshots`, and `desktop_empty_state`. The pinned Release build and the same four tests also pass. CMake emitted non-fatal Qt QML plugin-link-scope warnings; the integration test reported no QML runtime problems. These results establish compatibility for the exercised Desktop paths, not performance or migration safety on user workspaces.
