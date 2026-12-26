# Desktop architecture

Desktop links only Kernel's C ABI and Motion's public QML module. The `App` composition root owns the Qt-facing models, while `Workspace` projects lifecycle state and `KernelWorker` owns the single Kernel client on its dedicated thread. QML presents state and submits user input through those adapters. SQLite access and assessment logic stay in Kernel.

`QuestionBank` uses Kernel's cursor-paginated `question.page` operation; `question.revise`, `question.revisions`, `question.delete`, and `question.restore` own revision checks and reversible retention. `StudyCollections` keeps the ordered row identifiers returned by `study.get` as decimal strings at the QML boundary and submits exact-row practice through `exam.practice`. `HistoryModel` pages `attempt.page` summaries and requests immutable `exam.review` snapshots on demand. `DueReviews` displays `review.due`; explicit learner ratings use Kernel's `review.record`. `LearningBreakdown` only formats groups returned by `learning.breakdown`.

| Owner | Capabilities |
| --- | --- |
| Kernel | Questions, import/export, revisions, trash/restore, collections, profiles, allocation, marking, session state, persistence, grading, review schedules, concepts and analytics |
| Motion | Reusable QML controls, theme tokens, animation primitives, rendering assets and gallery |
| Desktop | Windows, routes, onboarding, file selection, Qt adapters, workspace lifecycle, dependency composition, accessible presentation, and UI-facing orchestration |

Neither library depends on the other. Fancy.ai is an optional read-only test oracle.
