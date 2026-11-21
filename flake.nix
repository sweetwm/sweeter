{
  description = "Sweeter greeter for greetd";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs =
    { self, nixpkgs, ... }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});

      package =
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
            builtins.match ".*version: '([0-9.]+)'.*" (builtins.readFile ./meson.build)
          );

          # only what the build needs, so the private test/ never enters it
          src = lib.fileset.toSource {
            root = ./.;
            fileset = lib.fileset.unions [
              ./meson.build
              ./meson.options
              ./src
              ./protocol
              ./doc
              ./third_party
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
        };
    in
    {
      packages = forAllSystems (pkgs: {
        sweeter = pkgs.callPackage package { };
        default = self.packages.${pkgs.stdenv.hostPlatform.system}.sweeter;
      });

      overlays.default = final: _prev: {
        sweeter = final.callPackage package { };
      };

      devShells = forAllSystems (pkgs: {
        default = pkgs.mkShell {
          packages = with pkgs; [
            meson
            ninja
            pkg-config
            cairo
            pango
            wayland
            wayland-protocols
            wayland-scanner
            libxkbcommon
            libjpeg
            scdoc
            # fakegreet and the greetd man pages, and a compositor to run in
            greetd
            cage
            # turns cage's outputs off, on and rescales them
            wlr-randr
            # Newest LLVM, to match the rolling Arch CI image. clang-tools
            # comes first so its wrapped clang-tidy finds the libc headers
            llvmPackages_latest.clang-tools
            llvmPackages_latest.clang
            valgrind
            shellcheck
            actionlint
          ];

          # The debug gates use -Werror, and fortify warns without optimization
          hardeningDisable = [ "fortify" ];

          # clang's setup hook claims CC; GCC stays the default, CC=clang opts in
          shellHook = ''
            export CC=gcc
          '';
        };
      });

      formatter = forAllSystems (pkgs: pkgs.nixfmt);
    };
}
