#!/usr/bin/env nix-shell
# nix-shell -i bash -p curl jq coreutils
{ nix-ldap }
<comment>
NixOS update system for Hasu Desktop
This script provides the update mechanism for Hasu Desktop on NixOS,
leveraging the Nix store for immutable version management and external
package management for updates.
</comment>