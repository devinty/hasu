# Desktop status and roadmap

## Implemented

- Asynchronous workspace open, switch and close, persistent application preferences, and one worker-owned Kernel client.
- Empty, loading, success and recoverable error states across the native QML screens.
- Question-bank browsing, filtering, local file import/export, and cancellation/progress feedback.
- Kernel-backed profiles and study-set allocation, examination delivery, answer submission, results, review, history and analytics.
- Landscape-first layouts, nested navigation, keyboard-operable controls and reduced-motion behavior.

## Planned, pending compatibility approval

- Replace full-bank question loading with bounded `question.page` requests, cursor-aware loading and Kernel-owned filters; preserve stale-request rejection and make the prefix-search contract visible in the UI.
- Add question revision viewing/editing through `question.revise` and `question.revisions`, preserving unknown fields and handling expected-revision conflicts. Deletion remains unavailable until Kernel publishes a supported operation.
- Plan a user-approved, recoverable schema-3 workspace migration and closed-workspace backup flow before adopting the new Kernel pin.
- Incrementally adopt public Motion components where they replace Desktop-owned generic animation/control code, with reduced-motion, software-rendering and performance coverage.

Desktop will not bundle question banks or certification presets, access SQLite directly, or reimplement Kernel study and scoring policies. See [INTEGRATION.md](INTEGRATION.md) for evaluated upstream commits, compatibility results, migration risks and the staged integration plan.
