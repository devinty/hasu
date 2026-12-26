{
  description = "Hasu Desktop - cross-platform offline-first study application";

  inputs = {
    nixpkgs = {
      url = "github:nixos/nixpkgs/nixos-26.11";
      outputs = ["x86_64-linux"];
    };
    hasu-desktop = {
      url = "github:devinty/hasu";
    };
  };

  outputs = { nixpkgs, hasu-desktop }@inputs:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
    in
    {
      packages = {
        default = pkgs.hasu-desktop;
        hasu-desktop = pkgs.hasu-desktop;
      };

      apps = {
        default = pkgs.hasu-desktop;
        hasu-desktop = pkgs.hasu-desktop;
      };

      devShells = {
        default = pkgs.mkShell {
          buildInputs = with pkgs; [
            gcc
            cmake
            ninja
            qt6
            qt6-quickcontrols2
            sqlite
            nlohmann-json
            icu
          ];
        };
      };

      checks = {
        default = nixpkgs.lib.evalNixFile "./flake.nix" { };
        hasu-desktop-build = nixpkgs.lib.evalNixFile "./flake.nix" { };
      };

      nixosModules = {
        default = nixpkgs.lib.nixosModule null;
        hasu-desktop = let
          system = "x86_64-linux";
        in
          { config, pkgs, ... }:
          let
            appVersion = "0.1.0-alpha.1";
          in
          {
            programs.hasu-desktop = {
              enable = false;
              enableDesktopDefaultApp = false;
              updateChannel = "stable";

              enableDesktopDefaultApp = false;

              desktopFile = {
                name = "hasu-desktop.desktop";
                categories = ["Education"; "Science"; "KnowledgeManagement"];
                exec = "hasu-desktop";
              };
            };
          };
    };
}