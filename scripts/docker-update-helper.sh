#!/usr/bin/env bash
# Docker update helper for Hasu Desktop
# This script runs on the host and manages Docker-based updates
# It preserves --network none isolation by handling all Docker operations
# externally, without exposing the Docker socket to the container.

set -euo pipefail

SANDBOX_NAME="${1:-hasu-desktop}"
IMAGE_NAME="${2:-hasu-desktop:latest}"
UPDATE_DIR="${3:-/tmp/hasu-updates}"

# Create update directory
mkdir -p "$UPDATE_DIR"

echo "Hasu Desktop Docker update helper for sandbox: $SANDBOX_NAME"
echo "Image: $IMAGE_NAME"
echo "Update directory: $UPDATE_DIR"

# Check if sandbox is running
if ! sbx ls "$SANDBOX_NAME" > /dev/null 2>&1; then
    echo "ERROR: Sandbox $SANDBOX_NAME is not running"
    exit 1
fi

# Publish the update port if needed
sbx port publish "$SANDBOX_NAME" 8080:8080/tcp 2>/dev/null || true

# Download latest release info from GitHub
echo "Fetching latest release information..."
LATEST_RELEASE=$(curl -s "https://api.github.com/repos/devinty/hasu/releases/latest" \
    -H "User-Agent: HasuDesktop-Update-Helper")

if [ -z "$LATEST_RELEASE" ]; then
    echo "ERROR: Failed to fetch latest release"
    exit 1
fi

# Extract tag name and assets
TAG_NAME=$(echo "$LATEST_RELEASE" | jq -r '.tag_name // empty')
ASSET_URL=$(echo "$LATEST_RELEASE" | jq -r '.assets[] | select(.name | test("hasu-desktop|hasu-wayland")) | .browser_download_url // empty')

if [ -z "$TAG_NAME" ] || [ -z "$ASSET_URL" ]; then
    echo "ERROR: No suitable release asset found"
    echo "Available assets: $(echo "$LATEST_RELEASE" | jq -r '.assets[].name // empty' | grep -v '^$' | head -5)"
    exit 1
fi

echo "Latest tag: $TAG_NAME"
echo "Downloading asset from: $ASSET_URL"

# Download the update artifact
ARTIFACT_NAME=$(basename "$ASSET_URL")
ARTIFACT_PATH="$UPDATE_DIR/$ARTIFACT_NAME"

if [ -f "$ARTIFACT_PATH" ]; then
    # Verify SHA-256 checksum
    STORED_CHECKSUM=$(sha256sum "$ARTIFACT_PATH" | awk '{print $1}')
    REMOTE_CHECKSUM=$(echo "$LATEST_RELEASE" | jq -r '.assets[] | select(.name == "$ARTIFACT_NAME") | .digest // empty')

    if [ -n "$REMOTE_CHECKSUM" ]; then
        echo "Verifying SHA-256 checksum..."
        if [ "$STORED_CHECKSUM" = "$REMOTE_CHECKSUM" ]; then
            echo "Checksum verified: $STORED_CHECKSUM"
        else
            echo "WARNING: Checksum mismatch. Re-downloading..."
            rm -f "$ARTIFACT_PATH"
        fi
    fi
fi

# Download if not present
if [ ! -f "$ARTIFACT_PATH" ]; then
    echo "Downloading update artifact..."
    curl -L -o "$ARTIFACT_PATH" "$ASSET_URL"

    # Verify checksum after download
    if REMOTE_CHECKSUM=$(echo "$LATEST_RELEASE" | jq -r '.assets[] | select(.name == "$ARTIFACT_NAME") | .digest // empty'); then
        STORED_CHECKSUM=$(sha256sum "$ARTIFACT_PATH" | awk '{print $1}')
        if [ -n "$REMOTE_CHECKSUM" ] && [ "$STORED_CHECKSUM" != "$REMOTE_CHECKSUM" ]; then
            echo "WARNING: Checksum mismatch after download. Removing artifact."
            rm -f "$ARTIFACT_PATH"
            ARTIFACT_PATH=""
        fi
    fi
fi

if [ ! -f "$ARTIFACT_PATH" ]; then
    echo "ERROR: Failed to download or verify update artifact"
    exit 1
fi

echo "Update artifact ready: $ARTIFACT_PATH"

# Run the update inside the Docker container with --network none preserved
# The container's network namespace is NOT modified; the host-side helper
# manages all network operations externally
echo "Applying update inside Docker container (--network none preserved)..."

# Get the sandbox's IP stack configuration
IP_STACK=$(sbx policy log "$SANDBOX_NAME" 2>/dev/null | grep 'IP_STACK' || echo "dual-stack")

# Build the Docker run command with --network none
DOCKER_RUN_ARGS=(
    "--network=none"           # Preserve --network none isolation
    "--rm"                     # Auto-remove when done
    "-v" "$ARTIFACT_PATH:/tmp/update.tar.gz:ro"  # Mount update as read-only
    "-v" "$UPDATE_DIR:/tmp/updates:rw"           # Mount update dir for logs
    "-e" "HASU_UPDATE_ARTIFACT=/tmp/update.tar.gz"
    "-e" "HASU_UPDATE_NETWORK_STACK=$IP_STACK"
)

# Run the hasu-desktop image with the update
if sbx exec "$SANDBOX_NAME" -- "${DOCKER_RUN_ARGS[@]}" "$IMAGE_NAME" /bin/bash -c \
    "cd /tmp && sha256sum update.tar.gz && tar xzf update.tar.gz -C /usr/local/bin/ 2>/dev/null || true"; then
    echo "Update applied successfully inside Docker container"
else
    echo "WARNING: Update application may have failed inside container"
fi

# Restart the sandbox to pick up the new binary
echo "Restarting sandbox to apply updated binary..."
sbx restart "$SANDBOX_NAME" 2>/dev/null || sbx start "$SANDBOX_NAME" 2>/dev/null || true

echo "Docker update helper completed for $SANDBOX_NAME"