{
  description = "Rilfin — a native Jellyfin desktop client";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";
  };

  outputs =
    { self, nixpkgs }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAllSystems = nixpkgs.lib.genAttrs systems;
      pkgsFor = system: nixpkgs.legacyPackages.${system};
    in
    {
      packages = forAllSystems (system: {
        default = (pkgsFor system).callPackage ./package.nix { };
        rilfin = self.packages.${system}.default;
      });

      apps = forAllSystems (system: {
        default = {
          type = "app";
          program = "${self.packages.${system}.default}/bin/rilfin";
        };
      });

      devShells = forAllSystems (system: {
        default = (pkgsFor system).mkShell {
          packages = with pkgsFor system; [
            cmake
            ninja
            pkg-config
            qt6.qtbase
            qt6.qtdeclarative
            qt6.qtwayland
            qt6.qtshadertools
            qt6.qtimageformats
            qt6.qtsvg
            qt6.qtwebsockets
            kdePackages.mpvqt
            mpv
            inter
          ];

          shellHook = ''
            export QT_QPA_PLATFORM="''${QT_QPA_PLATFORM:-wayland;xcb}"
            export QSG_RHI_BACKEND="''${QSG_RHI_BACKEND:-opengl}"
            unset QT_QPA_PLATFORMTHEME
            export RILFIN_FONT_DIR="${(pkgsFor system).inter}/share/fonts/truetype"
            export QML2_IMPORT_PATH="${(pkgsFor system).qt6.qtdeclarative}/lib/qt-6/qml''${QML2_IMPORT_PATH:+:''${QML2_IMPORT_PATH}}"
          '';
        };
      });
    };
}
