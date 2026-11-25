{
  config,
  lib,
  pkgs,
  ...
}:
let
  cfg = config.services.sweeter;
  tomlFormat = pkgs.formats.toml { };
  # NixOS keeps the session files here, not in /run/current-system/sw/share
  dataDirs = "${config.services.displayManager.sessionData.desktops}/share";
  settingsFile = tomlFormat.generate "sweeter.toml" cfg.settings;
  # checked as the greeter would read it: its sessions, and the power
  # commands on the system's PATH
  configFile = pkgs.runCommand "sweeter-config.toml" { } ''
    export XDG_DATA_DIRS=${dataDirs} PATH=${config.system.path}/bin
    ${lib.getExe cfg.package} --check --config ${settingsFile}
    cp ${settingsFile} $out
  '';
  stateDir = cfg.settings.state.dir or "/var/cache/sweeter";
  greeter = config.services.greetd.settings.default_session.user;
  # cage takes its keymap from these alone, so the password is typed in the
  # system's layout
  xkb = config.services.xserver.xkb;
  xkbEnv = lib.filterAttrs (_: value: value != "") {
    XKB_DEFAULT_LAYOUT = xkb.layout;
    XKB_DEFAULT_VARIANT = xkb.variant;
    XKB_DEFAULT_OPTIONS = xkb.options;
    XKB_DEFAULT_MODEL = xkb.model;
  };
  # NixOS always has logind; this skips libseat's seatd probe and its log
  seatEnv = lib.optionalAttrs (!config.services.seatd.enable) { LIBSEAT_BACKEND = "logind"; };
in
{
  options.services.sweeter = {
    enable = lib.mkEnableOption "Sweeter, a graphical greeter, as greetd's login screen in cage";

    package = lib.mkOption {
      type = lib.types.package;
      default = pkgs.callPackage ./package.nix { };
      defaultText = lib.literalExpression "pkgs.callPackage ./nix/package.nix { }";
      description = "The Sweeter package to use.";
    };

    settings = lib.mkOption {
      inherit (tomlFormat) type;
      default = { };
      example = lib.literalExpression ''
        {
          session.default = "sweets";
          output.main = "DP-1";
          background = {
            mode = "image";
            image.path = "''${./wallpaper.jpg}";
          };
        }
      '';
      description = ''
        Sweeter's configuration, written to /etc/sweeter/config.toml and
        checked at build time with `sweeter --check`. See sweeter(5).
      '';
    };

    extraArgs = lib.mkOption {
      type = lib.types.listOf lib.types.str;
      default = [ ];
      example = [
        "--set"
        "clock.format=%H:%M:%S"
      ];
      description = "Extra command-line arguments for sweeter.";
    };

    environment = lib.mkOption {
      type = lib.types.attrsOf lib.types.str;
      default = { };
      example = {
        WLR_NO_HARDWARE_CURSORS = "1";
      };
      description = ''
        Environment variables for cage and the greeter. The keyboard comes
        from services.xserver.xkb as XKB_DEFAULT_* variables, and
        LIBSEAT_BACKEND is logind unless services.seatd is enabled; one set
        here wins.
      '';
    };

    fontPackages = lib.mkOption {
      type = lib.types.listOf lib.types.package;
      default = [ pkgs.inter ];
      defaultText = lib.literalExpression "[ pkgs.inter ]";
      description = ''
        Fonts added to fonts.packages for the greeter. The default theme
        asks for Inter; set to [ ] to add none.
      '';
    };
  };

  config = lib.mkIf cfg.enable {
    services.greetd = {
      enable = true;
      settings.default_session.command = lib.escapeShellArgs (
        [ "env" ]
        ++ lib.mapAttrsToList (name: value: "${name}=${value}") (
          { XDG_DATA_DIRS = "/etc/sweeter/sessions"; } // seatEnv // xkbEnv // cfg.environment
        )
        ++ [
          (lib.getExe pkgs.cage)
          "-s"
          "--"
          # the greeter's output goes to the VT behind cage, this puts it in the journal
          "${config.systemd.package}/bin/systemd-cat"
          "-t"
          "sweeter"
          (lib.getExe cfg.package)
        ]
        ++ cfg.extraArgs
      );
    };

    environment.etc."sweeter/config.toml".source = configFile;
    # greetd keeps its command until a reboot, so it names this link, which
    # every switch moves to the new sessions
    environment.etc."sweeter/sessions".source = dataDirs;
    environment.systemPackages = [ cfg.package ];
    fonts.packages = cfg.fontPackages;

    # the remembered user and session and the background cache
    systemd.tmpfiles.rules = lib.optional (
      stateDir != ""
    ) "d ${stateDir} 0700 ${greeter} ${greeter} - -";

    # logind lets the greeter's seat power off through polkit
    security.polkit.enable = lib.mkDefault true;
  };
}
