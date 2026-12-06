# oi-mac: OpenIndiana on Intel Macs

Drivers, packages and notes I wrote to run OpenIndiana Hipster on Intel
Macs: a Mac Pro 2013 (MacPro6,1), iMacs (iMac13,2, iMac14,1, iMac19,1)
a MacBook Pro 2017 (MacBookPro14,3, a T1 Mac) and a MacBook Pro 16" 2019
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
| `driver/audio/audiohd` | `ports/audiohd-apple` | illumos audiohd with Apple CS420x GPIO (speakers), HDMI/DisplayPort output on AMD and Intel display codecs, monitor names, MacBook Pro 14,3 CS8409 bridge (speakers, headphones, internal microphone) |
| `driver/input/atopcase` | `ports/atopcase` | MacBook 2015-2017 SPI keyboard and trackpad (port of FreeBSD atopcase/intelspi); gives the Fn state to the T1 Touch Bar |
| `driver/input/appletb` | `ports/appletb` | Touch Bar of the MacBook Pro 2016-2017 (T1) and of the T2 Macs: keys (media keys, Fn for F1-F12), mode, backlight, `/dev/appletb/ctl`, `appletbctl`, an idle agent; `appletbfb`, the T2 Touch Bar as a display drawn by the host with its digitizer, selected by `appletb-display` |
| `desktop/appletb-dock` | `ports/appletb-dock` | Draws the T2 Touch Bar from the GNOME session: OpenIndiana logo, the dock's apps, media keys; Esc and F1-F12 while Fn is held |
| `driver/graphics/applegmux` | `ports/applegmux` | Apple gmux backlight and mux state, `gmuxctl` |
| `driver/usb/applebce` | `ports/applebce` | Apple T2 Buffer Copy Engine and the virtual USB host behind it (2018-2020 T2 Macs): internal keyboard, trackpad, Touch Bar and camera as USB devices; idle devices suspended; up to four bulk IN requests in flight (camera stream) |
| `driver/audio/appleaudio` | `ports/appleaudio` | T2 Mac audio (speakers, headphones, microphones) as an audio(4I) device, PulseAudio snippet |
| `desktop/preference/mac-input` | `ports/mac-input` | Keyboard & Trackpad (Mac Input): keyboard layout, trackpad and Touch Bar settings |
| `driver/input/appletp` | `ports/appletp` | T2 Mac multitouch trackpad: tap to click, two-finger click and scrolling, palm rejection; Xorg snippet linked by an SMF service |
| `driver/graphics/usbvc` | `ports/usbvc-v4l2` | illumos usbvc with V4L2 for webcams (GStreamer, Chromium); patches 0012-0013 keep the T2 FaceTime camera (and its LED) off until a program streams; 0014-0015 bulk video streaming (the T2 FaceTime camera has no isochronous endpoint) and UVC 1.5 probe/commit |
| `driver/network/bwfm` | `ports/bwfm` | Broadcom FullMAC PCIe Wi-Fi: OpenBSD's bwfm(4) on illumos GLDv3/net80211, for the BCM4364 of the T2 Macs and the BCM43602 of the 2016-2017 MacBook Pros; `bwfm-firmware` installs the firmware from the Mac's own macOS or Linux |
| `x11/server/xorg/config/amdgpu-kms` | `packages/x11/amdgpu-kms-config` | Xorg modesetting + glamor on illumos-drm's amdgpu (Xorg on illumos does not choose it by itself) |
| `system/firmware/amdgpu-navi14` | `packages/system/amdgpu-navi14-firmware` | AMD Navi 14 (Radeon Pro 5500M) firmware from linux-firmware |
| `driver/storage/nvme`, `SUNWcs` and other osnet packages | `packages/system/osnet-apple` | illumos-gate of a hipster osnet build (line 23512 by default) with the Mac patches: USB root disk, console GPU, fonts up to 32x64, ESP fixes (0016: installboot writes only the ESP nearest the pool), BCM57766, pciehpc, Apple ANS2 NVMe; 0017 usbkbm LED report with its report id (T2 Caps Lock LED), 0018 hid report descriptor ioctl, 0019 audio OSS fragment hints, 0020 hid keeps polling after a transfer error, 0021 xhci addresses a device again after its port was reset |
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

## Support at a glance

State of 2026-12-06 on the two MacBook Pros with a Touch Bar:

| | MacBook Pro 16,1 (2019, T2) | MacBook Pro 14,3 (2017, T1) |
|---|---|---|
| Boot from the internal SSD | yes (ANS2 NVMe patch) | yes (4Kn NVMe) |
| Graphics | accelerated: Radeon Pro 5500M (Navi 14), amdgpu + glamor | see `notes/macbookpro-2017-drivers.md` |
| Keyboard | yes (T2, `applebce`) | yes (`atopcase`) |
| Trackpad | yes, multitouch (`appletp`) | yes (`atopcase`) |
| Touch Bar | yes: keys, Fn, backlight; host-drawn dock (`appletbfb`, `appletb-dock`) | volume/media keys yes; Esc and Fn + F1-F12 not yet confirmed |
| Audio | speakers, headphones, microphones (`appleaudio`) | open (CS8409 codec, see the notes) |
| Internal Wi-Fi | yes: BCM4364, `bwfm`, WPA2 2.4/5 GHz, the default link | yes: BCM43602, `bwfm` with a user-supplied NVRAM file, about 5 MB/s |
| Camera | fix installed (bulk streaming), frame test pending | yes (`usbvc`, V4L2) |
| Sensors, fans | sensors yes; fan writes fail on the T2 SMC | `applesmc` (see the notes) |
| Touch ID | **no** | **no** |

**Touch ID is not supported, and will not be.** The fingerprint sensor
belongs to the Secure Enclave in the T1 or T2 chip, and Apple offers no
way for another operating system to use it.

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
- the internal keyboard (with the Caps Lock LED, osnet-apple 0017), the
  multitouch trackpad (with "disable while typing") and the Touch Bar,
  through the T2: `ports/applebce` (the T2's Buffer Copy Engine and its
  virtual USB host controller, a USBA host driver), `ports/appletp` (the
  trackpad in multitouch mode, `appletpctl`) and `ports/appletb` (Touch
  Bar keys, Fn, mode and backlight, `appletbctl`, the Touch Bar section
  of Mac Input in `ports/mac-input`). The Touch Bar can also be drawn by
  the host: `appletbfb` (in `ports/appletb`) drives its display and
  digitizer, and `ports/appletb-dock` shows the OpenIndiana logo, the
  dock's apps and the media keys on it;
- the speakers, the headphones and the microphones through the T2's
  audio function: `ports/appleaudio`, an audio(4I) driver, with a
  PulseAudio snippet. Since appleaudio 23512.4 the engine is started and
  stopped from a task queue, never from the audio framework's soft
  interrupt; this was the T2 hang at the login screen
  (`notes/macbookpro16-1-t2-bce.md`);
- the internal Wi-Fi, a Broadcom BCM4364 on PCIe: `ports/bwfm`, WPA2 on
  2.4 and 5 GHz, the Mac's default Wi-Fi link
  (`notes/mbp16-bcm4364-wifi.md`). The firmware is the Mac's own:
  `bwfm-firmware` copies it from the Mac's macOS or Linux installation;
  none is shipped;
- the FaceTime HD camera: it streams over bulk, not isochronous;
  usbvc-v4l2 patches 0014-0015 and applebce 23512.8 (four bulk IN
  requests in flight, as the reference driver) are installed; the frame
  test is still pending;
- applesmc reads the sensors through the T2 memory window.

OI on the osnet 23512 line (hipster's osnet of 2026-12-01) is available:
`packages/system/osnet-apple` builds it (`OSNET_LINE=23512`, the default,
up to 23512.7 with patches 0016-0021), and the Apple drivers, usbvc,
audiohd and bwfm are built for it.

Still open: fan writes on the T2 SMC (the fan preset write fails with an
I/O error, so the fan services stay off and the SMC runs the fans), the
camera frame test, the brightness keys, suspend and resume, and the
Touch ID sensor (not supported, see above).
`notes/oi-mac-known-fixes.md` lists the fixes every new Mac needs before
an image is built.

## MacBook Pro 14,3 (2017, T1)

OpenIndiana runs from the internal 4Kn NVMe SSD
(`notes/macbookpro-2017-drivers.md`). What works:

- the keyboard and the trackpad over SPI: `ports/atopcase`;
- the Touch Bar on the T1: `ports/appletb` 23512.6 binds the iBridge's
  Touch Bar interface and is its keyboard, as on the T2 (F10-F12 become
  Mute, Volume Down, Volume Up); `atopcase` 23512.2 gives it the Fn
  state, so Fn held shows F1-F12. The volume and media keys work
  (2026-12-06); Esc and Fn + F1-F12 are not yet confirmed. The T1 had
  been in recovery mode (its firmware files on the EFI system partition
  were lost with a whole-disk install) and had to be restored once from
  macOS, booted from an external SSD;
- the internal Wi-Fi, a Broadcom BCM43602: `ports/bwfm` with
  `bwfm_nvram_mode = 6`, about 5 MB/s. The 43602 keeps its board data in
  its SROM, and its FullMAC firmware (`brcmfmac43602-pcie.bin`, from
  linux-firmware) needs an NVRAM text file as well. Mode 6 takes an NVRAM
  file that the user supplies as
  `/kernel/firmware/bwfm/brcmfmac43602-pcie.txt` and puts the chip's own
  MAC address into it; no such file is in this repository. An NVRAM built
  from the chip's SROM alone (modes 7 and 8) is in progress, so that no
  outside file is needed;
- the FaceTime camera through usbvc (V4L2). Graphics (two GPUs behind
  the gmux), sound, the SMC and the gmux are covered in the notes.

Not supported: Touch ID (see above).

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
