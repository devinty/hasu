# Product refinement verification

Assessment: **INTEGRATION READY**, not Release Candidate Ready. The verified Desktop branch is `stabilization/desktop`; this refinement keeps the existing `0.1.0-alpha.1` version and publishes no release tag. Physical GPU/display checks, representative schema-1/2 migration fixtures, and owner review remain outstanding.

## Dependency revisions and environment

| Repository | Exact tested revision | Candidate ref | Contract |
| --- | --- | --- | --- |
| Desktop | `6dcf359ebadcc0c05df9fc36888a907779505cb2` | `stabilization/desktop` | Hasu Desktop `0.1.0-alpha.1` |
| Kernel | `d88ea14db58c57c1a82daa4aadc81b6a58b79e07` | `feature/desktop-workflows` | Version `0.1.0`, ABI 1, database schema 4 |
| Motion | `3f4eff26014fe5e4e09fb885bd019501bd5ca0ca` | `stabilize/release-readiness` | Version `0.2.0-alpha.1`, `Hasu.Motion 1.0` |

Both pins are immutable SHAs in `cmake/Dependencies.cmake`. Local Kernel and Motion source overrides were not set for the final Debug and Release validation. Verification ran on Linux x86-64 with GCC 14.2, Qt 6.8.2, SQLite 3.46.1, and ICU 76.1. No upstream repository was modified.

## Build and automated tests

| Configuration | Build | CTest |
| --- | --- | --- |
| Debug (`build/product-final-debug`) | Passed | 4/4 passed: `desktop_integration`, `desktop_units`, `desktop_screenshots`, `desktop_empty_state` |
| Release (`build/product-final-release`) | Passed | 4/4 passed: same four tests |

The graphical integration test covers workspace creation and an isolated schema-3→4 upgrade acknowledgement; JSON/JSONL/CSV import, export, progress and cancellation; exact filters and cursor pagination; 10,000-question UI import; source edits with 64-bit/unknown metadata preservation; stale revision conflict/reconciliation; revision history; trash/restore; ordered collections and exact-row practice; exam profiles; due review and explicit rating; paged history and immutable historical review; analytics and breakdowns; and settings persistence. Synthetic records are generated only by automated tests and screenshots.

The screenshot test renders the main screens and interaction states at 1024×768, 1280×720, 1366×768, and 1920×1080 in light and dark themes. It includes editor/revisions/trash dialogs, populated ordered collections and candidate search, spaced-review results, historical review, geometry checks, and text-bound assertions. These are offscreen software-rendered images, not physical display or GPU evidence.

## Data integrity and behavioral limits

- The schema-upgrade test uses only an isolated synthetic workspace. Desktop warns before opening every existing workspace because there is no public schema-preflight API. It does not automatically reimport banks or recalculate historical scores.
- Schema-1/2 historical workspaces and original production fancy.ai banks were not independently tested. The Kernel candidate reports its own migration coverage; that is not a substitute for testing representative owner workspaces.
- Imports append rows, including duplicates. Question-bank export is not a workspace backup; it omits history, profiles, collections, revisions, trash state, and review schedules.
- Kernel remains authoritative for validation, grading, selection, review eligibility, scheduling, and analytics. Historical views use the saved `exam.review` snapshot rather than current question-bank content.
- The due queue displays at most the first 1,000 Kernel-returned rows; a larger queue needs a public pagination contract. Performance groupings are Kernel-computed and do not claim readiness or minimum-sample confidence.

## Installation and packaging

- `cmake --install build/product-final-release --prefix build/product-refinement-install` succeeded; the staged executable passed `--smoke` with the offscreen software backend.
- CPack generated `hasu-desktop-0.1.0-alpha.1-Linux-x86_64.tar.gz` (987,950 bytes; SHA-256 `9fb4b0f0b80a879808a3e9e9862e9b21445ce3227ff2f31e59e8c11f8000fce8`). The archive contains the executable and documentation only.
- The extracted package passed `--smoke`; `ldd` resolved all linked libraries on this host. Qt/QML runtime modules, SQLite, ICU, and other platform libraries remain external prerequisites. This TGZ is not self-contained and has no distro-specific dependency metadata.

## Remaining verification and manual checklist

- Desktop sanitizers, dependency vulnerability scanning, idle/peak resource measurements, and repeat-run performance benchmarks were not run.
- No physical GPU, Wayland/X11 compositor, native dialog/portal, actual desktop drag delivery, HiDPI scaling, or multi-monitor test was performed. Only Linux x86-64 was built; other operating systems and package formats are unverified.
- GitHub Actions [run 51037839065](https://github.com/devinty/hasu/actions/runs/51037839065) passed its `build` job on Desktop code candidate `d2b9ad13475b8c60692fb8694bb0b8d469f06b10`. This verification-note follow-up changes documentation only; no application code changed after that tested SHA. Upstream candidate CI status was not independently revalidated in this run.
- On owner hardware, verify installed startup and empty onboarding; create/reopen an ordinary workspace; import through system dialogs and drag delivery; complete exam and due-review flows; switch themes/reduced motion; resize and scale at 100%, 125%, 150%, and 200%; inspect minimize/restore, suspend/resume, shader rendering, idle resources, and repeated shutdown.
- Before promotion, test representative closed copies of historical workspaces, verify backup restore/downgrade instructions, and obtain owner approval. Do not tag or publish a stable release until these checks pass.
