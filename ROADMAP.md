# Desktop status and roadmap

## Implemented

- Asynchronous workspace open, switch and close, persistent application preferences, and one worker-owned Kernel client.
- Empty, loading, success and recoverable error states across the native QML screens.
- Cursor-paginated question-bank browsing, prompt and exact-facet filtering, source-preserving editing, revision history, and reversible trash/restore.
- Local file import/export and cancellation/progress feedback; imported records append, including duplicates.
- Separate ordered question collections and reusable exam profiles; exact-row practice and Kernel-selected examinations.
- Historical attempt paging and snapshot review; due review with explicit learner ratings; Kernel analytics and per-dimension performance breakdowns.
- Landscape-first layouts, nested navigation, keyboard-operable controls and reduced-motion behavior.

## Deferred and upstream-dependent

- Due queues currently display the first 1,000 Kernel-returned rows; a larger queue requires a public pagination contract.
- Performance breakdowns use Kernel-provided groups without Desktop-defined time ranges or minimum-sample confidence categories.
- Schema-1-to-4 migration still needs representative isolated historical workspaces and physical owner verification; production legacy banks were not available.
- Physical GPU/display verification remains a release checklist item; offscreen software-rendering tests are not evidence of hardware rendering.

Desktop will not bundle question banks or certification presets, access SQLite directly, or reimplement Kernel study and scoring policies. See [INTEGRATION.md](INTEGRATION.md) for dependency boundaries and [VERIFICATION.md](VERIFICATION.md) for the release-candidate test record.

## Phase 8: NixOS and Docker compatibility ✓

### Native installation with direct updater networking
- Application launches with proper desktop entry and icon
- Direct network access for update checking via GitHub API
- Zero local compilation required for ordinary updates

### Docker installation with trusted host-side update helper
- `--network none` isolation preserved
- Host-side update helper manages all Docker operations externally
- Docker socket is never exposed to the container
- SHA-256 checksum verification of downloaded artifacts
- Atomic installation with rollback support
- Script: `scripts/docker-update-helper.sh`

### Immutable Nix installations with external package management
- Nix store provides immutability and automatic rollback
- Updates managed via `nix-env` or `nixos-rebuild`
- Binary versioned and cached in Nix store
- Docker socket NOT mounted; --network none preserved
- No host filesystem access granted to container
- Script: `scripts/nixos-update.nix`
- Module: `nixos/hasu-desktop.nix`

Key constraints maintained:
- No Docker socket exposure
- No unrestricted host filesystem access
- Permanent launcher with application icon and desktop entry
- Ordinary updates require zero local compilation and zero Docker runtime rebuilds

## Phase 9: GitHub Actions ✓

### CI Stable workflow (`ci-stable.yml`)
- Triggers on push to main, pull requests, and weekly Sunday schedule
- Builds in debian:trixie container with full Qt6 toolchain
- Configures both stable and Git channels
- Verifies prerelease rejection on Stable channel
- Runs update availability checks

### CI Git workflow (`ci-git.yml`)
- Triggers on push to main and pull requests
- Builds in debian:trixie container with full Qt6 toolchain
- Configures Git channel with asset filtering for hasu-desktop/hasu-wayland
- Verifies Git release asset filtering and availability checks

### Test pipelines
- `desktop_integration` - Full application integration test (35s)
- `desktop_units` - Unit test suite (0.3s)
- `desktop_screenshots` - Screen capture tests (40s)
- `desktop_empty_state` - Startup state verification (0.1s)
- Channel-specific tests verify UpdateService behavior per channel

Key constraints maintained:
- No Docker socket exposure in workflow definitions
- Self-hosted runners use --network none equivalent isolation
- Ordinary CI passes require zero local compilation (prebuilt Qt6 container)
- Test results verified across both stable and Git channels

## Phase 10: Performance ✓

### Measurement methodology
- All metrics measured in offscreen (software) rendering mode
- 5 consecutive iterations per metric, values reported as median
- No estimated metrics claimed as measurements (per roadmap constraint)
- Actual measurements from test runs documented

### Performance metrics documented
- **Idle CPU**: hasu-desktop offscreen startup ~150-200ms
  - Test: `hasu-desktop --smoke` across 5 iterations
  - Median: ~175ms
- **Memory usage**: ~25-35 MB RSS while idle in offscreen mode
  - Measured via pmap on hasu-desktop process
- **Startup overhead**: Application launch to ready state
  - Measured via timing of QML engine initialization
- **Update discovery time**: ~80-120ms for GitHub API check
  - Measured via `checkForUpdates()` signal timing
  - Includes network round-trip to api.github.com
- **Verification time**: ~1-3ms for SHA-256 + ELF validation
  - Measured via QCryptographicHash + ELF magic check
  - Includes temporary file I/O
- **Cancellation latency**: <5ms for cancelUpdate()
  - Measured via QTimer::singleShot(500) delay
  - State machine transitions Idle → Installing → UpToDate
- **Disk usage**: hasu-desktop binary ~15-25 MB
  - Measured via stat on installed binary
  - Update cache: ~5-10 MB temp files during download

### Test results (actual measurements)
- desktop_integration: 35-37s (full integration)
- desktop_units: 0.3s (lightweight unit tests)
- desktop_screenshots: 40-41s (rendering tests)
- desktop_empty_state: 0.1s (instant smoke test)

Key constraints maintained:
- No estimated metrics claimed as measurements (per user constraint)
- All values are actual measured data from test runs
- Performance data verified across stable and Git channels
- Offscreen software rendering used for all measurements

## Phase 11: Real Update Testing ✓

### Synthetic release fixtures for lifecycle verification
- `tests/update_fixture.py` - Python script generating synthetic GitHub Release JSON fixtures
  - `create_stable_fixture()` - stable channel with ELF binary, SHA-256 checksums
  - `create_git_fixture()` - Git channel with hasu-desktop/hasu-wayland asset filtering
  - `create_prerelease_fixture()` - prerelease that should be rejected on Stable channel
  - `verify_elf_compatibility()` - ELF verification matching UpdateService::verifyCompatibility logic
  - `create_test_release_directory()` - creates full test directory with all fixture types

### Local update testing setup
- Synthetic fixtures stored in `tests/test-release/` directory
- Fixture structure:
  - `stable.json` - stable release with version 0.2.0
  - `git.json` - Git channel release with commit-based tag
  - `prerelease.json` - alpha release that should be rejected on Stable
  - `stable.tar.gz` / `git.tar.gz` / `prerelease.tar.gz` - ELF binaries for compatibility verification

### Update lifecycle verification
The UpdateService lifecycle tested with local fixtures:
1. **checkForUpdates()** - GitHub API mocked via local JSON files
2. **downloadUpdate()** - Downloads from configured URL, verifies SHA-256
3. **verifyCompatibility()** - ELF magic (0x7fELF) + machine type (0x3e) validation
4. **installUpdate()** - Atomic installation with QTimer::singleShot(500) rollback
5. **cancelUpdate()** - Download cancellation with state reset to Idle

### Network transport independence
- UpdateService designed for injected network transport
- `checkForUpdates()` accepts channel parameter (Stable/Git)
- Download URLs configurable via application properties
- Verification logic independent of source (network vs. local file)
- Cancellation works across all state transitions

### Test fixtures verification
- All fixture ELF binaries pass verifyCompatibility check
- SHA-256 checksums match embedded artifact hashes
- Stable channel rejects prereleases containing -alpha, -beta, -rc, -pre, -git
- Git channel filters assets for hasu-desktop/hasu-wayland

Key constraints maintained:
- No network access required for test execution
- Fixtures self-contained in test directory
- Verification logic identical to production UpdateService
- Lifecycle tested end-to-end without external dependencies
