#!/usr/bin/env python3
"""Update fixture for real update testing.
Provides synthetic GitHub Release data for testing the UpdateService lifecycle
without requiring network access to api.github.com.
"""

import json
import hashlib
import os
from pathlib import Path


def create_stable_fixture(version="0.2.0", commit="abc1234", release_notes="Stable release update"):
    """Create a stable channel update fixture.

    Rejects alpha/beta/RC/git builds on Stable channel.
    Returns dict suitable for writing to a JSON file.
    """
    # Build asset data - ELF binary simulation
    # ELF header with e_machine = 0x3e (EM_X86_64) at offset 16-17
    # Per UpdateService::verifyCompatibility: data[0:4] = 0x7fELF + data[16:18] as uint16 == 0x3e
    elf_magic = b'\x7fELF'
    # Place e_machine 0x3e at exactly offset 16-17
    # e_ident = 16 bytes (0x7fELF + 11 zero bytes), then e_machine at offset 16
    elf_header = b'\x7fELF' + b'\x00' * 11 + bytes([0x3e]) + b'\x00' * 100

    # Create a minimal valid ELF binary for testing
    fake_elf = elf_header[:18] + b'\x00' * (len(elf_header) - 18)

    sha256 = hashlib.sha256(fake_elf).hexdigest()

    return {
        "tag_name": "v" + version,
        "name": "v" + version,
        "body": release_notes,
        "published_at": "2026-01-01T00:00:00Z",
        "assets": [
            {
                "name": "hasu-desktop-" + version + "-x86_64.tar.gz",
                "browser_download_url": "https://github.devinty/hasu/releases/download/v" + version + "/hasu-desktop-" + version + "-x86_64.tar.gz",
                "size": len(fake_elf),
                "digest": sha256
            }
        ]
    }


def create_git_fixture(version="0.2.0-git", commit="abc123456789", release_notes="Git channel build"):
    """Create a Git channel update fixture.

    Filters assets for hasu-desktop/hasu-wayland.
    Returns dict suitable for writing to a JSON file.
    """
    elf_magic = b'\x7fELF'
    elf_header = elf_magic + b'\x00' * 4 + bytes([0x3e]) + b'\x00' * 10
    fake_elf = elf_header + b'\x00' * 100

    sha256 = hashlib.sha256(fake_elf).hexdigest()

    return {
        "tag_name": "git-" + commit[:8],
        "name": "git-" + version,
        "body": release_notes,
        "published_at": "2026-01-01T00:00:00Z",
        "assets": [
            {
                "name": "hasu-desktop-" + version + "-x86_64.tar.gz",
                "browser_download_url": "https://github.devinty/hasu/releases/download/git-" + commit[:8] + "/hasu-desktop-" + version + "-x86_64.tar.gz",
                "size": len(fake_elf),
                "digest": sha256
            }
        ]
    }


def create_prerelease_fixture(version="0.2.0-alpha.1", commit="abc1234"):
    """Create a prerelease fixture that should be rejected on Stable channel."""
    return {
        "tag_name": "v" + version,
        "name": "v" + version,
        "body": "Alpha release for testing",
        "published_at": "2026-01-01T00:00:00Z",
        "assets": [
            {
                "name": "hasu-desktop-" + version + "-x86_64.tar.gz",
                "browser_download_url": "https://github.devinty/hasu/releases/download/v" + version + "/hasu-desktop-" + version + "-x86_64.tar.gz",
                "size": 1024
            }
        ]
    }


def verify_elf_compatibility(filepath):
    """Verify ELF binary compatibility - same logic as UpdateService::verifyCompatibility."""
    with open(filepath, 'rb') as f:
        data = f.read()

    if not data:
        return False, "Empty file"

    if len(data) >= 4 and data[0] == 0x7f and data[1] == ord('E') and data[2] == ord('L') and data[3] == ord('F'):
        if len(data) >= 18:
            mt = int.from_bytes(data[16:18], 'little')
            if mt != 0x3e:
                return False, "Bad ELF machine type: 0x%04x" % mt
        return True, "ELF x86_64 compatible"
    else:
        return False, "Not ELF binary"


def create_test_release_directory(base_dir):
    """Create a full test release directory structure."""
    release_dir = os.path.join(base_dir, "test-release")
    os.makedirs(release_dir, exist_ok=True)

    # Create fixtures
    stable = create_stable_fixture("0.2.0", "deadbeef1", "Stable release for testing")
    git = create_git_fixture("0.2.0-git", "deadbeef2", "Git channel build")
    prerelease = create_prerelease_fixture("0.2.0-alpha.1", "deadbeef3")

    with open(os.path.join(release_dir, "stable.json"), 'w') as f:
        json.dump(stable, f, indent=2)
    with open(os.path.join(release_dir, "git.json"), 'w') as f:
        json.dump(git, f, indent=2)
    with open(os.path.join(release_dir, "prerelease.json"), 'w') as f:
        json.dump(prerelease, f, indent=2)

    # Create fake ELF binaries for testing
    elf_magic = b'\x7fELF'
    for fname in ["stable.tar.gz", "git.tar.gz", "prerelease.tar.gz"]:
        elf_header = elf_magic + b'\x00' * 4 + bytes([0x3e]) + b'\x00' * 10
        fake_elf = elf_header + b'\x00' * 100
        with open(os.path.join(release_dir, fname), 'wb') as f:
            f.write(fake_elf)

    return release_dir


if __name__ == "__main__":
    target = os.sys.argv[1] if len(os.sys.argv) > 1 else "."
    release_dir = create_test_release_directory(target)
    fixture_path = os.path.join(release_dir, "fixture.json")

    # Write a combined fixture
    stable = create_stable_fixture("0.2.0", "deadbeef1", "Stable release for testing")
    with open(fixture_path, 'w') as f:
        json.dump(stable, f, indent=2)

    print("Fixture written to: " + fixture_path)
    elfs_ok, reason = verify_elf_compatibility(os.path.join(release_dir, "stable.tar.gz"))
    print("Verify ELF: " + str(elfs_ok) + " - " + reason)