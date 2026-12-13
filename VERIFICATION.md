# Phase 0 hardening verification

## Revisions under test

| Repository | Commit |
| --- | --- |
| Hasu Kernel | 08b608e5feeaed35e49d11b773ed76c52cd946e8 |
| Hasu Motion | 6068e26fa2875bafaf3e1baf3facb66119c481b6 |
| Hasu Desktop | bf63d5f12ebb7b2a0bac7f55fc5ef49b261e55ff |
| fancy.ai read-only oracle | 41c1bbcab00931171c41b68867b8605b3a85281e |

Desktop pins the two library revisions in Dependencies.cmake. The verification report is a documentation-only follow-up to the Desktop code revision. Tests ran on Debian 13 x86-64 with GCC 14.2, Qt 6.8.2 and SQLite 3.46.1.

## Results

| Check | Result |
| --- | --- |
| Kernel static and shared | 2/2 tests on each variant. The suites exercise out-of-start-order completion, equal timestamps, spaced retention, mastery streaks, adaptive priority, schema 1 upgrade, invalid arguments, malformed imports, cancellation and rollback, concurrent handles, persistence and original question values. |
| Installed Kernel | Standalone C-only CMake consumer passed against each of the static and shared installations. It found Hasu::Kernel through the installed package, included the installed header, opened an empty database and exercised the C ABI. |
| Profile validation | Invalid marking, types, blueprint counts and formats failed before saving. Invalid updates retained the last valid profile. |
| Motion | 2/2 tests. The offscreen gallery rendered a frame. The interaction test covered live palette changes, Tab focus, Space activation, spring reversal and reduced-motion changes. |
| Desktop | 3/3 tests with the GitHub dependency pins. The rendered integration imported a test-only fixture, clicked through an examination, switched to an isolated workspace and launched a fresh process to verify the original question count and stored result. |
| Combined sanitizers | Kernel 2/2, Motion 2/2 and Desktop 3/3 with AddressSanitizer, leak detection and UndefinedBehaviorSanitizer. System Qt, ICU and SQLite libraries were the distribution binaries. |
| fancy.ai | 13/13 upstream tests. The Desktop oracle compared scoring and allocation and added zero-weight groups, largest-remainder ties, zero total, zero numerical tolerance, Unicode fill text, manual grades and unordered correct choices. The original checkout stayed clean. |
| Production data | A clean pinned build with BUILD_TESTING=OFF omitted test and benchmark targets. Fixture signatures were absent from the executable. The production smoke test initialized an empty isolated workspace, and Kernel tests verified both the question bank and profile list start empty. No personal data or catalog files were added. |

Kernel schema 2 orders evidence by completion timestamp and records the actual completion sequence for ties. Schema 1 records have only their original session IDs to resolve existing timestamp ties. Desktop retains the selected workspace directory in application settings. All database access remains through Kernel's public C ABI.

## Benchmarks

See the measured results below. The benchmark uses a fresh file per size. It generates synthetic records in the test executable only and times import, planning a 30-question exam and exporting the entire bank through the C ABI. Input and database byte sizes are on disk or serialized size. Peak RSS covers the entire benchmark process, including fixture creation, parsing and result serialization. Each size is a single sample on a four-vCPU AMD EPYC sandbox with Release builds.

| Questions | Input bytes | SQLite bytes | Import ms | Start 30-item exam ms | Export ms | Peak RSS KiB |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 358,781 | 630,784 | 30.61 | 5.64 | 5.68 | 12,300 |
| 10,000 | 3,607,781 | 5,910,528 | 271.69 | 62.20 | 74.19 | 51,972 |
| 50,000 | 18,127,781 | 29,372,416 | 1,393.84 | 349.87 | 426.83 | 226,808 |

Build the Kernel target kernel_benchmark in Release mode and pass the row count and a new SQLite path. Capture peak RSS with the operating system's process resource accounting.

## GitHub Actions

- Static build, shared build, both installed-C consumer jobs, and combined sanitizer job. [Kernel CI](https://github.com/devinty/hasu-kernel/actions/runs/49160046000)
- Standalone gallery and QML interaction tests. [Motion CI](https://github.com/devinty/hasu-motion/actions/runs/49160046349)
- Clean pinned build, empty startup and cross-process workspace integration. The fancy.ai oracle was exercised locally because it uses the read-only source checkout. [Desktop CI](https://github.com/devinty/hasu/actions/runs/49160065647)

## Known limitations and untested environments

- This pass hardens existing behavior. It leaves timed and resumable exams, seeded and similarity-aware selection, full mastery and readiness policies, and full legacy workspace migration on the roadmap.
- Large imports and exports still materialize the bank, and Desktop import remains synchronous. Only the current reference flow was tested for reopening a user-selected workspace.
- Motion was tested with offscreen software Qt. Native dialogs on physical desktops, hardware shader rendering, cross-platform C packaging and ThreadSanitizer were outside this verification run.
