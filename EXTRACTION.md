# Hasu Phase 0 extraction report

The read-only audit used fancy.ai commit 41c1bbcab00931171c41b68867b8605b3a85281e, branch ai/question-bank-storage. Hasu starts with empty SQLite workspaces and zero predefined question banks or profiles. No fancy.ai questions, profile presets, personal records, fonts, artwork or UI were imported.

## Inventory and disposition

| Fancy.ai source | Behavior and dependencies | Disposition |
| --- | --- | --- |
| Import.js and docs/import.md | JSON objects, arrays, nested collections, JSON Lines and CSV. Case/punctuation-insensitive fields, choice IDs and answer aliases, typed grading, incomplete keys and metadata hints. QML received normalized values. | Rewrite native parsing and keep original input records plus scoring projections. Supported response kinds include choice, true/false, numerical, fill and descriptive. Some legacy alias and malformed-input behaviors still need parity coverage. |
| Practice.js, ExamProfiles.mjs and SectionTiming.js | Marking includes exact sets, numeric tolerances, case-insensitive fill, pending descriptive grades, per-item maximum/deduction, blank marks and profile partial credit. Profiles own basis-point shares, module quotas, timing, navigation and feedback rules. | Retain core marking and quota calculations by porting to C++. Store native and portable profiles. Timing, navigation rules, feedback phases and regrading remain unported. |
| SetAllocation.mjs, SetSelection.mjs, Classification.mjs | Classification keys, blueprint buckets, seeded/mixed selection and duplicate-aware quotas. Similarity uses normalized terms, overlap, answer compatibility, polarity and numeric qualifiers. Built-in provider matching is tightly coupled to registry data. | Refactor to generic user-specified filters and weighted buckets. Exclude built-in provider registry and certification-specific mappings. Seeded selection, ordering variants and similarity exclusion still require native parity. |
| Learning.mjs, AnswerHistory.js, StudyIndex.mjs, LearningWorker.mjs | Scope history to current exams and revisions, compute exact and confirmed concept groups, confidence calibration, mastery, readiness and retention. Adaptive selection uses priorities and weighted buckets. QML workers receive batched projections. | Reimplement immutable attempt responses, exact duplicate lookup, explicit concept pairs, confidence bins, basic recent correctness, two-success evidence and same-row retention. Full mastery policy, distinct concept variants, readiness and weighted adaptive modes remain unported. |
| SpacedReview.js | SM-2 with a four-button rating scale, ten-minute retry and local calendar days. The archive retains current review schedule rather than all prior review ratings. | Port the recurrence with UTC 24-hour days. The UTC choice avoids platform time-zone dependencies and can differ from the original across daylight-saving boundaries. |
| Backend.cpp, QuestionRevision.mjs, QuestionHealth.mjs, BulkEdit.js | Schema 5 SQLite bank, reviews, answer records/events, audit, portable backups and search. Revision and health tools consume the bank, metadata and answer history. The UI still reconstructs compatibility payloads. | Rewrite the storage boundary around one kernel-owned SQLite database. Import user question files only. Full workspace migration, history merges, revision audit and editing, health heuristics and indexed views remain unported. |
| QML screens, theme, assets, networking and packaging | Main.qml coordinates app state, UI-driven grading and checkpoints. Existing visuals and provider integrations are application-specific. | Write new desktop and Motion foundations. Omit old UI, assets, provider suggestions and source packaging. |

## Storage migration audit

Schema 5 stores ordered question JSON in bank_questions, library metadata in library_snapshot, detailed reviews in reviews, review schedules in review_queue, answer history in answer_archive/answer_record/answer_event, and edits in bulk_edit_log and question_revision. Active checkpoints still use attempt.json. Legacy library and history files can remain as recovery copies. The code upgrades transactional schemas and verifies migration rows, digests and integrity. Existing tests cover schema upgrades and duplicate/missing IDs, persistent review data and failed/cancelled operations.

The unfinished work is removal of full compatibility reconstruction and a migration path for the remaining checkpoint state. Hasu does not open or modify a fancy.ai database. It rejects databases carrying another application/schema identity and uses one SQLite authority. The Phase 0 importer records unknown question fields and repeated source IDs without overwriting or rekeying. It keeps derived representations for marking. Portable bank exports carry inherited context and preserve original question values. No legacy attempts or checkpoints are migrated by this foundation.

## Performance and technical debt

The fancy.ai storage report measured about 5.35 seconds and 34 MiB peak RSS for streamed migration and search at 100,000 rows. The compatibility path at that size measured about 574 MiB peak RSS, and the first search took about 702 ms. The ordered projection scan and downstream materialization dominated. The learning worker improved incremental per-exam analysis, but policy and bank changes still rebuild broadly. The documented timing and memory samples describe the original app and are not Hasu benchmarks.

Hasu currently materializes banks and analytics inputs, scans history for adaptive ordering, and checks cancellation at discrete database boundaries. Allocator buckets scan the candidate pool and use linear duplicate-ID lookup. Desktop imports synchronously, so a large file can temporarily block rendering. Kernel needs paged import/export and indexed evidence before taking on large workspaces. Review schedules store only their current state. Exact relationships currently use literal prompt/scenario content and explicit link pairs do not aggregate mastery. Portable profile matching currently uses exact labels. Numeric parsing and some legacy aliases need further edge-case parity.

Motion contains generic QML components, tokens, a reusable spring, an original SVG resource, and GLSL compiled by Qt Shader Tools. Native specialized rendering, JS choreography, full container transformations and GPU effect validation are later work. Desktop has floating navigation and an empty state. Its reference exam runs one item at a time and the workspace lasts for the process lifetime.

## Verification

- Fancy.ai passed all 13 tests, including the 11 headless logic and storage tests and the two offscreen startup and gallery smoke tests. The verification build directory was outside the source checkout.
- Kernel static and shared builds passed the headless C contract test. The fixture tests cancellation rollback, persistent attempts, five response kinds, partial credit, weighted selection, confidence, review, explicit concepts, duplicate ordering, portable profile selection, JSON Lines, CSV and lossless re-import of imported record values.
- Motion built independently and rendered a gallery frame with offscreen software Qt. GPU rendering was not exercised.
- Desktop built with both local overrides and from a clean FetchContent build against the exact commits in local Git mirrors. The rendered QML integration test imported a test-only fixture, clicked through an examination, and verified the persisted result through the adapter. The separate empty-startup test passed.
- The optional oracle compares ordinary and profile marking, including partial credit, typed grading, pending answers, blank and checked-blank handling, per-item deductions, section totals and weighted, equal, manual and ranged quota rounding against the original JavaScript. It does not establish parity for full seeded selection, similarity, timing or study workflows.
- CMake dependency graphs independently configure Kernel without Qt and Motion without Kernel. Desktop holds its dependencies at pinned commits. Fancy.ai Git status stayed clean and its audited HEAD remained unchanged.

## Licensing and coordination

Fancy.ai is MIT licensed and its notice travels with adapted kernel algorithms. Fancy.ai asset licenses and attribution files are outside this extraction because their assets were excluded. SQLite is public domain, nlohmann/json is MIT and ICU has its own Unicode notices. Qt and Shader Tools retain their upstream terms. Packaging has to include applicable notices for any redistributed dependencies.

Kernel owns scoring, selection, learning and persistence and should port the remaining parity cases using only synthetic fixtures. Motion owns gallery, component and accessibility expansion. Desktop owns asynchronous import, workspace UI and continued pinned integration. Each repository documents its own API and change coordination. Consumer-facing changes need review before merge and should be exercised with local overrides before pins are updated.

## Publication status

GitHub rejected the workflow-containing commits because the sandbox credential lacks the workflow scope. The full CI configurations are committed locally. Until the dependency commits are published, a remote-only Desktop build cannot retrieve its pins. Local overrides and Git fetches from the local copies allow independent verification without changing the dependency revisions.
