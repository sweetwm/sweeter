{
  lib,
  stdenv,
  meson,
  ninja,
  pkg-config,
  wayland-scanner,
  scdoc,
  versionCheckHook,
  wayland,
  wayland-protocols,
  libxkbcommon,
  cairo,
  pango,
  libjpeg,
}:
stdenv.mkDerivation {
  pname = "sweeter";
  version = builtins.head (
    builtins.match ".*version: '([0-9.]+)'.*" (builtins.readFile ../meson.build)
  );

  # only what the build needs, so the private test/ never enters it
  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../meson.build
      ../meson.options
      ../src
      ../protocol
      ../doc
      ../third_party
    ];
  };

  strictDeps = true;
  depsBuildBuild = [ pkg-config ];
  nativeBuildInputs = [
    meson
    ninja
    pkg-config
    wayland-scanner
    scdoc
  ];
  buildInputs = [
    wayland
    wayland-protocols
    libxkbcommon
    cairo
    pango
    libjpeg
  ];

  nativeInstallCheckInputs = [ versionCheckHook ];
  doInstallCheck = true;

  meta = {
    description = "Greeter for greetd";
    homepage = "https://github.com/sweetwm/sweeter";
    license = lib.licenses.gpl3Plus;
    mainProgram = "sweeter";
    platforms = lib.platforms.linux;
  };
}
