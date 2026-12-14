{
  lib,
  stdenv,
  cmake,
  ninja,
  pkg-config,
  qt6,
  kdePackages,
  mpv,
  inter,
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "rilfin";
  version = "0.1.0";

  src = lib.cleanSourceWith {
    src = ./.;
    filter = path: type:
      !(builtins.elem (baseNameOf path) [
        "build"
        "result"
        "result-bin"
        "__pycache__"
      ]) && lib.cleanSourceFilter path type;
  };

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    qt6.wrapQtAppsHook
  ];

  buildInputs = [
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

  cmakeFlags = [
    "-DCMAKE_BUILD_TYPE=Release"
  ];

  qtWrapperArgs = [
    "--set-default" "QT_QPA_PLATFORM" "wayland;xcb"
    "--set-default" "QSG_RHI_BACKEND" "opengl"
    "--unset" "QT_QPA_PLATFORMTHEME"
    "--set-default" "RILFIN_FONT_DIR" "${inter}/share/fonts/truetype"
    "--prefix" "QML2_IMPORT_PATH" ":" "${qt6.qtdeclarative}/lib/qt-6/qml"
    "--prefix" "QML2_IMPORT_PATH" ":" "${placeholder "out"}/lib/qt-6/qml"
  ];

  meta = {
    description = "Native Jellyfin desktop client built with Qt Quick and libmpv";
    homepage = "https://github.com/robbsbro69/rilfin";
    license = lib.licenses.gpl3Plus;
    mainProgram = "rilfin";
    platforms = lib.platforms.linux;
  };
})
