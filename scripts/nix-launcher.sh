#!/usr/bin/env nix-shell
# nix-shell -i bash -p curl jq coreutils
{ nix-ldap }
<comment>
NixOS/Docker update system launcher for Hasu Desktop
This script provides the launcher mechanism for Hasu Desktop updates across
different deployment modes: native, Docker, and NixOS.
</comment>