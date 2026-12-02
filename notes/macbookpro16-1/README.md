# OpenIndiana on the MacBook Pro 16" 2019 (MacBookPro16,1)

i9 (Coffee Lake), Radeon Pro 5500M (Navi 14), Apple T2, 1 TB internal SSD
(the T2's ANS2 NVMe). Dual boot with macOS and Ubuntu on the internal SSD.

## Status (2026-12-02)

| What | State |
|---|---|
| Boot from the internal SSD | **works**: OI's loader from its own ESP partition (boot picker) or Ubuntu's GRUB, root pool on the ANS2 (`notes/illumos-nvme-apple-ans2`) |
| Console | EFI framebuffer, text console in Spleen 16x32 (224x70), as on the 14,3 |
| Graphics | framebuffer only, no acceleration: Navi 14 (gfx10) is not ported to illumos yet |
| Network | Wi-Fi through a urtwn USB stick; the internal BCM4364 has no illumos driver |
| Internal keyboard, trackpad, Touch Bar, sound, camera | not yet: they sit behind the T2's BCE (virtual USB host controller), which needs a driver of its own; that port is next (`notes/macbookpro16-1-t2-bce.md`). Until then: USB keyboard and mouse |
| SMC (temperatures) | applesmc 0.5.11-2026.0.0.6 with the T2 memory window (`ports/applesmc`, patch 0004) |
| Fans | left to the SMC: the fan preset write fails with an I/O error over the T2 SMC, so `svc:/system/applesmc-fan` and `svc:/system/applesmc-fancurve` are off |

## How it was installed

There was no OI installer for it: the internal keyboard does not work, and
the stock nvme does not see the SSD. So the root is made from packages on
an OI build machine and received on the Mac from Ubuntu:

1. **Phase 1 (OI build machine):** `mk-mbp16-be.sh` makes the boot
   environment from packages only (`mbp16-packages.txt`: the OI-Mac r1 set
   of the 14,3 plus the rebuilt `driver/storage/nvme` and applesmc) on a
   pool in a sparse file, writes the configuration in `be-config/`, and
   sends the pool as one `zfs send -R` stream:

   ```
   pfexec env USERNAME=<user> KEY=<file.pub> OI_LOCAL=<url> AMIX=<url> \
       ksh93 mk-mbp16-be.sh notes/macbookpro16-1 <outdir>
   ```

   Before the first run, make the boot picker icon:
   `python3 mk-volumeicon.py <openindiana.png> be-config/esp/.VolumeIcon.icns`
   (the logo is `boot/openindiana.png` of `system/boot/loader`; it needs
   Pillow). The icon is not in git, as no binary is.

2. **Phase 2 (Ubuntu on the Mac):** `README.phase2`: partitions next to
   macOS and Ubuntu, a pool with only the 27 features this illumos knows,
   `zfs receive`, the loader on its own FAT32 partition (4096-byte sectors:
   512 MiB) and in Ubuntu's ESP, a GRUB entry (`be-config/40_custom.openindiana`).

What the builder writes into the image (nothing else is copied in):

- `be-config/etc/svc/profile/site/macbookpro16-1.xml`: NWAM, ssh, gdm off
  until the first login, applesmc-fan and applesmc-fancurve off, the
  console keymap;
- `be-config/boot/conf.d/zz-macbookpro16-1`: text console with Spleen
  16x32 (32x64 was too big for the 3072x1920 panel);
- `be-config/etc/dumpadm.conf`, the node name, hosts, time zone;
- the user, as the OI installer makes it, with no password and expired:
  the first console login asks for one. Root is a role without a password
  until it is set.

First-boot notes (QEMU test, then the Mac): the first boot imports all SMF
manifests and rebuilds `/dev`; NWAM may need `svcadm restart nwam` for a
NIC that appeared in the same boot; hal may need `svcadm clear hal`.

## Notes

- `notes/macbookpro16-1-plan.md`: the plan (target, driver order).
- `notes/macbookpro16-1-prep.md`: the driver designs made before the
  machine was here (ANS2 quirks, the SMC memory window, the BCE), and the
  phase 1 results.
- `notes/macbookpro16-1-t2-bce.md`: the T2 BCE protocol, the illumos design
  of the keyboard/trackpad driver and its first run on the Mac.

The Linux t2linux drivers (GPL-2) are used as the description of the
hardware only. The illumos code (applesmc patch 0004, the nvme patch, the
coming BCE driver) is my own and under the CDDL; no GPL code is copied.
