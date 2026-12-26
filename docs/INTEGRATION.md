# Desktop integration contract

Desktop consumes Kernel's C ABI and Motion's public `Hasu.Motion 1.0` QML module. `cmake/Dependencies.cmake` pins Kernel `d88ea14db58c57c1a82daa4aadc81b6a58b79e07` and Motion `3f4eff26014fe5e4e09fb885bd019501bd5ca0ca`; both immutable commits are confirmed on their remote candidate refs. One long-lived `hasu::Client` is constructed, used, and closed exclusively on the `KernelWorker` thread. The worker checks ABI compatibility before opening a workspace and serializes lifecycle and operations through job IDs. Local imports are limited to 32 MiB.

A new workspace opens asynchronously with no educational content. Desktop remembers the selected folder only after Kernel confirms the open and uses Kernel's workspace summary to restore the active question count and last completed result. Desktop owns presentation, navigation, file dialogs, and workspace lifecycle; Kernel owns storage, import interpretation, allocation, examination, scoring, review policy, and analytics. Motion is consumed through its public QML module. Desktop never accesses SQLite or Kernel internals. Synthetic fixtures live only in automated tests and are absent from the production target.

## Integrated candidate contracts

| Dependency | Exact commit | Confirmed remote ref |
| --- | --- | --- |
| Kernel | `d88ea14db58c57c1a82daa4aadc81b6a58b79e07` | `feature/desktop-workflows` |
| Motion | `3f4eff26014fe5e4e09fb885bd019501bd5ca0ca` | `stabilize/release-readiness` |

The Kernel candidate retains ABI 1 and migrates schemas 1–3 atomically to schema 4. Opening an existing workspace can make it unreadable by older Hasu binaries; Desktop requires explicit confirmation and recommends a closed, full-folder backup before the first open. There is no public schema-preflight operation, so Desktop warns before opening every existing workspace database rather than inspecting it directly. Downgrade only by restoring that backup; never lower the schema version manually. Question exports omit deleted rows, revisions, sets, review schedules, attempts, and links, and are not workspace backups.

Kernel remains authoritative for import, question projections, revisions, trash/restore, ordered study-set membership, exam selection and scoring, review snapshots, analytics breakdowns, and SM-2 scheduling. Desktop uses `question.page` (limit 1–1000, exclusive row cursor, server-side prompt search and exact facets) rather than loading the full bank; `question.revise`, `question.delete`, and `question.restore` require the current revision, and conflicts must be shown for reconciliation rather than silently retried. Preserve source JSON fields, choice dictionary order, row identifiers, and 64-bit integer precision. Sets contain up to 10,000 distinct active rows in saved order; use `exam.practice` for exact-row practice. History/review and performance views use `attempt.page`, `exam.review`, and `learning.breakdown`; due queues and ratings use `review.due` and `review.record`. Progress callbacks may report zero total, may stop early, and do not guarantee a final 100% event.

Motion retains the public `Hasu.Motion 1.0` QML module contract with additive `InteractiveCard`, `StateBadge`, `SkeletonPlaceholder`, and `NavigationHost` components. Desktop adopts components when they improve selectable list items, status semantics, real loading states, or navigation; it does not add idle decorative animation. Follow the candidate's Pane sizing contract: flexible `Surface` siblings need `Layout.preferredWidth: 0` and `Layout.minimumWidth: 0`, and narrow layouts should stack. GPU shader rendering still requires physical display validation; software fallbacks do not establish hardware rendering correctness.

## Boundaries and deferred work

Desktop must not duplicate Kernel validation, selection, scoring, historical snapshot, breakdown, retention, or scheduling policies. It may format Kernel-computed results, maintain a local cursor stack for pagination, validate required editor fields for usability, and orchestrate exact-row practice. Revisions and sets are workspace-local; never infer or recreate them from exported question files.

Dependency owners propose shared contract changes in their own repositories and review them with Desktop before merge. Keep mutable branches out of permanent pins. Verify coordinated changes with `HASU_KERNEL_SOURCE` and `HASU_MOTION_SOURCE` local overrides, then pin exact reviewed commits only after the existing pinned baseline is green and the project owner approves. Breaking ABI or QML changes require a coordinated Desktop migration. See [VERIFICATION.md](VERIFICATION.md) for tested revisions, commands, results, limitations, and the manual display checklist.
