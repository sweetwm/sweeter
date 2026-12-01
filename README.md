<h1 align=center>sweeter</h1>

<div align=center>

![GitHub last commit](https://img.shields.io/github/last-commit/sweetwm/sweeter?style=for-the-badge&labelColor=181825&color=a6e3a1)
![GitHub repo size](https://img.shields.io/github/repo-size/sweetwm/sweeter?style=for-the-badge&labelColor=181825&color=d3bfe6)
![AUR Version](https://img.shields.io/aur/version/sweeter-bin?style=for-the-badge&labelColor=181825&color=b4befe)
![GitHub Repo stars](https://img.shields.io/github/stars/sweetwm/sweeter?style=for-the-badge&labelColor=181825&color=f9e2af)

Modern and lightweight graphical greeter for greetd, part of the Sweets family

[< Wiki >](https://sweetwm.org/docs/sweeter)

<a href="https://github.com/user-attachments/assets/735d11f1-9318-4c8d-87dd-20638a2eddf1" target="_blank">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://github.com/user-attachments/assets/735d11f1-9318-4c8d-87dd-20638a2eddf1" />
    <img alt="sweeter" src="https://github.com/user-attachments/assets/735d11f1-9318-4c8d-87dd-20638a2eddf1" />
  </picture>
</a>

</div>

> [!IMPORTANT]
> Sweeter is Wayland only. It runs inside a Wayland compositor such as cage
> and starts any Wayland session, not only Sweets. Xorg and X11 sessions are
> not supported yet.

## 🔥 Features

- Customizable wallpaper, blur and fonts
- Clock, avatar, session picker, user switcher and power buttons
- Sharp text at any scale
- Survives hotplug and lid changes
- Battery, Wi-Fi and keyboard layout read straight from the kernel, no daemons
- Fully usable by keyboard
- One TOML config file, also from ommand line

## Install

### Arch Linux

Install sweeter from the AUR:

```bash
# prebuilt release package
yay -S sweeter-bin

# git
yay -S sweeter-git
```

Then point greetd at it in `/etc/greetd/config.toml`:

```toml
[default_session]
command = "cage -s -- systemd-cat -t sweeter /usr/bin/sweeter"
user = "greeter"
```

---

### NixOS

Add the flake to your inputs and enable its module:

```nix
{
  inputs = {
    nixpkgs.url = "nixpkgs/nixos-26.05";
    sweeter = {
      url = "github:sweetwm/sweeter";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs = {nixpkgs, sweeter, ...}: {
    nixosConfigurations.myhost = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        ./configuration.nix
        sweeter.nixosModules.default
        {
          services.sweeter = {
            enable = true;
            settings.session.default = "sweets";
          };
        }
      ];
    };
  };
}
```

> [!IMPORTANT]
> The module sets up greetd with cage, the config, fonts and polkit for you.
> Turn off any other display manager first (SDDM, GDM, LightDM). The keyboard
> layout comes from `services.xserver.xkb`.

#### Wallpaper and avatar (optional)

Keep the files next to your config:

```text
assets/
  wallpaper.jpg
  avatars/
    alice
```

Each avatar is a PNG or JPEG named after the login, with no extension.

```nix
services.sweeter.settings = {
  background = {
    mode = "image";
    image.path = "${./assets/wallpaper.jpg}";
  };
  accounts.avatar_dir = "${./assets/avatars}";
};
```

Nix copies them to the store, where the greeter user can read them. A missing
file stops the build.

---

### From source

Needs meson, wayland, wayland-protocols, libxkbcommon, cairo, pango and libjpeg-turbo:

```bash
meson setup build --buildtype=release
meson compile -C build
sudo meson install -C build
```

---

## Usage

Sweeter runs as greetd's login screen inside a Wayland compositor such as cage.
Pick a user, type the password and press Enter.

```bash
sweeter --check                    # check the config, sessions, users and images
sweeter --preview out.png          # render the login screen to a PNG
sweeter --set clock.format=%H:%M   # override any config key for one run
```

The config lives in `/etc/sweeter/config.toml`.

[See all commands](https://sweetwm.org/docs/sweeter/usage)

---

<p align=center>
  <img width="150" src="https://github.com/user-attachments/assets/8bf2ed35-777a-4160-a67c-38ea5df59b7f" alt ="Sweets" />
</p>
