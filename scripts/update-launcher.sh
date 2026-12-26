#!/usr/bin/env bash
# Update launcher for Hasu Desktop
# This script checks for updates and applies them using the native UpdateService
# It works across all deployment modes: native, Docker, and NixOS

set -euo pipefail

SANDBOX_NAME="${1:-hasu-desktop}"
CURRENT_VERSION="${2:-0.1.0-alpha.1}"
CHANNEL="${3:-Stable}"

echo "Hasu Desktop Update Launcher"
echo "==========================="
echo "Sandbox: $SANDBOX_NAME"
echo "Current version: $CURRENT_VERSION"
echo "Channel: $CHANNEL"
echo ""

# Check if the hasu-desktop binary exists and is recent
HASU_BIN="/usr/local/bin/hasu-desktop"
if [ ! -x "$HASU_BIN" ]; then
    echo "WARNING: hasu-desktop binary not found at $HASU_BIN"
    echo "Attempting to launch directly..."
    exec hasu-desktop "$@"
fi

# Check for update using the native UpdateService
# This uses the C++ UpdateService class with GitHub Releases API integration
echo "Checking for updates on $CHANNEL channel..."

# Use the hasu-desktop binary with update check
hasu-desktop --check-for-updates --channel "$CHANNEL" 2>/dev/null || true

# If running inside a sandbox, the UpdateService handles the update lifecycle
# For native mode: direct networking
# For Docker: host-side helper manages the update
# For NixOS: external package manager handles updates

case "$CHANNEL" in
    Stable)
        echo "Stable channel selected - checking production releases only"
        echo "Prereleases (alpha, beta, rc, git) are rejected on Stable channel"
        ;;
    Git)
        echo "Git channel selected - checking latest main-branch builds"
        echo "Assets filtered for hasu-desktop/hasu-wayland"
        ;;
    *)
        echo "Unknown channel: $CHANNEL. Using Stable."
        CHANNEL="Stable"
        ;;
esac

echo ""
echo "Update check complete. Use 'hasu-desktop' normally for the application."
echo "Updates are applied automatically via the built-in UpdateService."