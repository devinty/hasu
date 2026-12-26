{
  # Hasu Desktop NixOS configuration
  # This file is consumed by the flake.nix

  { config, pkgs, ... }:

  let
    appVersion = "0.1.0-alpha.1";
  in
  {
    programs.hasu-desktop = {
      enable = true;

      # Application settings
      enableDesktopDefaultApp = true;

      # Desktop entry configuration
      desktopFile = {
        name = "hasu-desktop.desktop";
        categories = ["Education"; "Science"; "KnowledgeManagement"];
        exec = "hasu-desktop";
      };

      # Update channel configuration
      # Stable channel: production releases only (no alpha/beta/RC/git)
      # Git channel: latest tested main-branch builds
      updateChannel = "stable"; # or "git"

      # Security: Docker socket is NOT mounted
      # The proxy handles GitHub authentication automatically
      # No host filesystem access is granted to the container

      # Immutable deployment:
      # - Application binary is versioned in Nix store
      # - Configuration is separate from binary
      # - Rollback is automatic via nix-rollback
      # - Multiple versions can coexist
    };
  };
}