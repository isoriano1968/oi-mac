# oi-mac: OpenIndiana on Intel Macs

Drivers, packages and notes I wrote to run OpenIndiana Hipster on Intel
Macs: a Mac Pro 2013 (MacPro6,1), iMacs (iMac13,2, iMac14,1, iMac19,1)
a MacBook Pro 2017 (MacBookPro14,3) and a MacBook Pro 16" 2019
(MacBookPro16,1, a T2 Mac). Every piece is an IPS package
built from a recipe in this repository: pinned upstream sources (sha256),
a `patches/` directory, a package manifest (`.p5m`) and a license file.
The repository holds no binaries.

The GNOME desktop itself is in
[GNOME_3_for_OpenIndiana](https://github.com/isoriano1968/GNOME_3_for_OpenIndiana);
general OpenIndiana work that is meant for oi-userland and illumos-gate is
in `oi-upstream`.

## What is here

| Package | Directory | What it does |
|---|---|---|
| `driver/sensor/applesmc` | `ports/applesmc` | Apple SMC driver: temperatures and fans as illumos ksensors, `smcstat(8)`, `smcfan(8)` with an SMF service and the rights profile "Apple SMC Fan Control" (illumos issue 18700); the SMC's memory window on T2 Macs |
| `system/applesmc-fancurve` | `packages/system/applesmc-fancurve` | SMF service that raises the fan floor from the hottest memory, CPU, GPU and chipset sensors |
| `desktop/system-monitor/mac-sensors` | `ports/mac-sensors` | GTK 4 application: temperatures and fans on a drawing of the machine, fan presets |
| `driver/audio/audiohd` | `ports/audiohd-apple` | illumos audiohd with Apple CS420x GPIO (speakers), HDMI/DisplayPort output on AMD and Intel display codecs, monitor names |
| `driver/input/atopcase` | `ports/atopcase` | MacBook 2015-2017 SPI keyboard and trackpad (port of FreeBSD atopcase/intelspi) |
| `driver/input/appletb` | `ports/appletb` | Touch Bar of the MacBook Pro 2016-2017 (T1) and of the T2 Macs: keys, mode, backlight, `/dev/appletb/ctl`, `appletbctl`, an idle agent |
| `driver/graphics/applegmux` | `ports/applegmux` | Apple gmux backlight and mux state, `gmuxctl` |
| `driver/usb/applebce` | `ports/applebce` | Apple T2 Buffer Copy Engine and the virtual USB host behind it (2018-2020 T2 Macs): internal keyboard, trackpad, Touch Bar and camera as USB devices; idle devices suspended |
| `driver/audio/appleaudio` | `ports/appleaudio` | T2 Mac audio (speakers, headphones, microphones) as an audio(4I) device, PulseAudio snippet |
| `desktop/preference/mac-input` | `ports/mac-input` | Keyboard & Trackpad (Mac Input): keyboard layout, trackpad and Touch Bar settings |
| `driver/input/appletp` | `ports/appletp` | T2 Mac multitouch trackpad: tap to click, two-finger click and scrolling, palm rejection; Xorg snippet linked by an SMF service |
| `driver/graphics/usbvc` | `ports/usbvc-v4l2` | illumos usbvc with V4L2 for webcams (GStreamer, Chromium); patch 0012 keeps the T2 FaceTime camera (and its LED) off until a program streams |
| `x11/server/xorg/config/amdgpu-kms` | `packages/x11/amdgpu-kms-config` | Xorg modesetting + glamor on illumos-drm's amdgpu (Xorg on illumos does not choose it by itself) |
| `system/firmware/amdgpu-navi14` | `packages/system/amdgpu-navi14-firmware` | AMD Navi 14 (Radeon Pro 5500M) firmware from linux-firmware |
| `driver/storage/nvme`, `SUNWcs` and other osnet packages | `packages/system/osnet-apple` | illumos-gate of a hipster osnet build (line 23512 by default) with the Mac patches: USB root disk, console GPU, fonts up to 32x64, ESP fixes (0016: installboot writes only the ESP nearest the pool), BCM57766, pciehpc, Apple ANS2 NVMe |
| (patches for `bge`) | `ports/bge-57766` | Broadcom BCM57766 fixes for the iMac's Ethernet |
| (patch for `nvme`) | `notes/illumos-nvme-apple-ans2` | the Apple ANS2 SSD of T2 Macs (PCI 106b:2005): driver alias and the four quirks Linux applies |
| `system/font/console/spleen` | `packages/fonts/spleen-console` | Spleen console fonts up to 32x64 for Retina panels |
| `system/apple/hidpi` | `packages/system/apple-hidpi` | HiDPI defaults: console font, GNOME scale 2 |
| `desktop/gnome/apple-media-keys` | `packages/desktop/apple-media-keys` | GNOME media keys on Super+F7..F12 for Apple keyboards (also in GNOME_3_for_OpenIndiana) |

`notes/` holds the engineering logs: the Mac Pro 2013 (amdgpu for the
FirePro D500 on illumos-drm, power management analysis), the iMacs, the
MacBook Pro 2017, the MacBook Pro 16,1, the unified Mac graphics stack plan, and illumos fixes
found on these machines (EFI system partition on 4Kn disks, CPU start
reports, console fonts up to 32x64), each with its patch. Several of these
illumos changes are generic and will be offered to illumos-gate.

## MacBook Pro 16,1 (T2)

Since 2026-12-02 OpenIndiana boots on the MacBookPro16,1 from its internal
SSD, next to macOS and Ubuntu (`notes/macbookpro16-1/`: the image builder,
the install from Ubuntu, the status). What works:

- the internal SSD (the T2's ANS2) with the nvme patch in
  `notes/illumos-nvme-apple-ans2`;
- an accelerated GNOME desktop on the Radeon Pro 5500M (Navi 14):
  illumos-drm's amdgpu with Display Core for DCN 2.0 (branch
  `series/navi14-dc-20261202` of my illumos-drm fork), the Navi 14
  firmware, Xorg modesetting + glamor on Mesa radeonsi (OpenGL 4.6) with
  `packages/x11/amdgpu-kms-config`;
- the internal keyboard, the multitouch trackpad and the Touch Bar,
  through the T2: `ports/applebce` (the T2's Buffer Copy Engine and its
  virtual USB host controller, a USBA host driver), `ports/appletp` (the
  trackpad in multitouch mode) and `ports/appletb` (Touch Bar keys, mode
  and backlight, `appletbctl`, the Touch Bar section of Mac Input in
  `ports/mac-input`);
- the speakers and the microphones through the T2's audio function:
  `ports/appleaudio`, an audio(4I) driver, with a PulseAudio snippet;
- applesmc reads the sensors through the T2 memory window; the fan preset
  write fails with an I/O error over the T2 SMC, so the fan services stay
  off and the SMC runs the fans;
- Wi-Fi through a urtwn USB stick.

OI on the osnet 23512 line (hipster's osnet of 2026-12-01) is available:
`packages/system/osnet-apple` builds it (`OSNET_LINE=23512`, the default;
patch 0016 makes installboot write only the ESP nearest the pool), and the
Apple drivers, usbvc and audiohd are built for it.

Still open: the camera LED, the internal Wi-Fi (Broadcom BCM4364 on PCIe,
not behind the T2: it needs a FullMAC PCIe driver and Apple's firmware),
the brightness keys, and a rare T2 wedge under load (being investigated;
the Touch Bar's idle dimming is off until then).
`notes/oi-mac-known-fixes.md` lists the fixes every new Mac needs before
an image is built.

## Build

You need an OpenIndiana Hipster 2026.10 (or later) build machine.

**Components under `packages/`** use oi-userland's build system:

```bash
pfexec pkg install build-essential
git clone https://github.com/OpenIndiana/oi-userland.git ~/src/oi-userland
pkgrepo create ~/oi-repo && pkgrepo add-publisher -s ~/oi-repo oi-gnome
cp -r packages/<category>/<name> ~/src/oi-userland/components/<category>/
cd ~/src/oi-userland/components/<category>/<name>
gmake WS_REPO=$HOME/oi-repo PUBLISHER=oi-gnome publish
```

From another machine, `OI_HOST=user@buildhost tools/oi-pipeline.sh -s build,publish <category/name>`
does the same over ssh (`tools/oi-sync.sh` copies the components).

**Drivers under `ports/`** build out of tree against the pristine
illumos-gate snapshot their Makefile names (downloaded and checked by
sha256):

```bash
cd ports/applesmc
gmake && gmake check && gmake publish REPO=$HOME/oi-repo
```

`gmake check` refuses a module with a symbol the running kernel does not
export. A driver package is tied to the OS build it was built for (its
version carries the osnet build); rebuild it after a `pkg update` of the
OS.

## Install, and how to go back

Always install into a new boot environment, so the running system stays
as it is:

```bash
pfexec pkg set-publisher -g file://$HOME/oi-repo oi-gnome
pfexec beadm create mac && pfexec beadm mount mac /mnt
pfexec pkg -R /mnt install driver/sensor/applesmc desktop/system-monitor/mac-sensors
pfexec beadm umount mac && pfexec beadm activate mac
```

`driver/audio/audiohd` replaces the OS's own audiohd package: install it
with `pkg -R /mnt update driver/audio/audiohd@<version>` from the same
publisher.

**To go back:** `pfexec beadm activate <previous BE>` and reboot. Nothing
in the old boot environment changes. In the same boot environment,
`pfexec pkg uninstall <package>` removes a package; for audiohd,
`pkg update` from the openindiana.org publisher brings the stock driver
back.

## Security

- **The sources can be checked.** Upstream archives are pinned by sha256;
  every change to them is a readable patch with a header. The drivers
  that are new code (atopcase, appletb, applegmux, applesmc) are in the
  repository as source.
- **Kernel drivers run with full privileges.** Install them into a new
  boot environment and keep the old one until you trust them.
- **Fan control** writes only fan minimums. `smcfan` needs the rights
  profile "Apple SMC Fan Control"; `applesmc-fancurve` runs as an SMF
  service and gives the fans back to the SMC when it stops.
- **Mac Sensors** reads the illumos ksensors (root-only device nodes)
  through a small helper that runs with `pfexec` and the rights profile
  "Mac Sensors" (`file_dac_read`, `sys_devices`); the package adds that
  profile to "Console User", so only the console user gets it.
- **No setuid files, no new users, no network services.**
- Please report a problem as a GitHub issue; for a security problem,
  open an issue asking for a private contact first.

## Private files

Files whose name contains `.local` (for example `notes/hosts.local.md`,
which the notes refer to for machine addresses and access) are private and
never published; `.gitignore` excludes them.

## License

Each component is under its upstream license (see its `.license` file);
my own code is CDDL-1.0 unless its header says otherwise. The build
recipes follow oi-userland (CDDL).

Iggi
