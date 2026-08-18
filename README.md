# <p align="center">dArkOS Ultralight</p>

### <p align="center">A stripped-down Debian image builder for RK3326 handhelds — a minimal base OS for fullscreen applications.</p>

This project started life as [dArkOS](https://github.com/christianhaitian/dArkOS) by christianhaitian (itself a Debian rebuild of [ArkOS](https://github.com/christianhaitian/arkos/wiki)). It has been reduced to a minimal, application-agnostic base OS: the whole retro-gaming stack has been removed, and what remains boots straight into a single fullscreen application of your choosing.

## What this image is

A small Debian (trixie) arm64 image for RK3326 devices that boots to a multi-user console, brings up audio/MIDI and networking, and starts whatever binary sits in the application slot at `/usr/local/bin/app`. The image ships a placeholder there — you replace that one file with your own binary.

The base OS carries no application branding of its own: no logo, no product name on the panel, no application-specific paths or data folders. Deploying an application is a file copy and a service restart.

### Kept
- Kernel + device tree for RK3326 (g350, rg351mp, rgb10, a10mini)
- U-Boot
- ALSA + audio drivers, `.asoundrc` routing, USB DAC support
- Display / DRM (KMS) drivers
- evdev input drivers
- WiFi firmware (rtl8723ds + `firmware-mediatek`, for USB dongles — the G350 has no onboard WiFi) and NetworkManager
- systemd (stripped down) + SSH (enabled)

### Added
- **Application slot**: `app.service` starts `/usr/local/bin/app` at boot, as the `ark` user, with the `video`/`input`/`audio` groups. The image ships a placeholder there; replace it with your own fullscreen application (cross-compiled — no toolchain ships on-device).
- Audio/MIDI runtime: `libasound2`, `alsa-utils`, `libsdl2-2.0-0`
- **USB-C deploy link** (g350): `usbnet.service` brings up a CDC-ECM gadget at boot — device is `192.168.7.1`, `ssh ark@192.168.7.1` (password `ark`). The port has one role per boot: `usbmode.sh host|gadget` switches between the deploy link (default) and USB host mode (drives / MIDI keyboards / WiFi dongles), or copy `rk3326-g350-linux.dtb.host` / `.gadget` over `rk3326-g350-linux.dtb` on the BOOT partition from any computer.
- **Boot splash**: U-Boot shows `logo.bmp` from the BOOT partition (replace that file to brand the very first frame), then `bootsplash.service` fills an unbranded grey loading bar on the framebuffer as systemd boots, until the application takes the screen. The kernel console lives on serial (ttyFIQ0) only — no boot text or kernel errors ever draw over the UI.

### Removed
- EmulationStation, RetroArch + all emulator cores, every standalone emulator
- PortMaster, OGage daemon, Kodi
- Game scraper / metadata services, ES theme system
- Mesa / OpenGL ES (libMali) stack
- ROM folder structure (the third partition is now a generic `APPDATA` partition mounted at `/data`, left empty for the application to lay out)
- Gaming-specific systemd services and the OTA updater
- 32-bit (armhf) userspace (was only for 32-bit ports)

## Building

Suggested environment: Ubuntu 24.04 or newer. WSL is not supported (no chroot). The build makes heavy use of `sudo`; passwordless sudo is recommended (`./FreeSudo.sh` or a sudoers `NOPASSWD` line).

Build for a device with `make <target>`:

```
make g350
make rg351mp
make rgb10
make a10mini
```

**Notes**
- To build on a different Debian release, change `DEBIAN_CODE_NAME` in the Makefile or pass `DEBIAN_CODE_NAME=<release>` to `make`.
- The third partition is created empty and converted to exfat and mounted at `/data` on first boot (alongside rootfs expansion) — app data lives there, readable by any computer via an SD reader.

## First boot

Flash the image to an SD card, insert, power on. First boot expands the rootfs and converts the data partition to exfat, reboots itself once, then starts `/usr/local/bin/app` (the placeholder, until you deploy your own). No keyboard or login is ever needed on the device — its screen belongs to the application.

## Connecting (SSH over the USB-C cable)

The image boots with the USB-C port in **gadget** mode: plug it into a Mac/PC and the device shows up as a network interface named "g350 Console" while it **charges over the same cable**.

One-time Mac setup: System Settings → Network → g350 Console → Details → TCP/IP → Configure IPv4 **Manually**, IP `192.168.7.2`, mask `255.255.255.0`, no router.

Then, from the Mac:

```
ssh ark@192.168.7.1        # password: ark — typed on the Mac, never on the handheld
ssh-copy-id ark@192.168.7.1   # optional, once: no password ever again
```

## Deploying an application

Cross-compile for `aarch64-unknown-linux-gnu`, then:

```
scp your-app ark@192.168.7.1:/tmp/app
ssh ark@192.168.7.1 'sudo mv /tmp/app /usr/local/bin/app && sudo chmod 755 /usr/local/bin/app && sudo systemctl restart app'
```

Follow its logs with `journalctl -u app -f`. The unit and the placeholder live in `app/` in this repo; application data belongs on `/data`.

## USB-C roles

The port does one role per boot (single PHY, no OTG negotiation on this board):

| Mode | What works | Power |
|------|-----------|-------|
| `gadget` (default) | SSH/deploy link at 192.168.7.1 | device **charges** from the cable |
| `host` | USB drives, class-compliant USB-MIDI keyboards, WiFi dongles | device **powers** the peripherals from its battery |

Switch with `usbmode.sh host` / `usbmode.sh gadget` on the device (reboots to apply), or from any computer by copying `rk3326-g350-linux.dtb.host` or `.gadget` over `rk3326-g350-linux.dtb` on the FAT32 `BOOT` partition. Don't plug the device into a computer while in host mode — two hosts, no link, no charge.

# Credits and Thanks
Built on the work of [ArkOS](https://github.com/christianhaitian/arkos/wiki) and dArkOS by christianhaitian and contributors.
