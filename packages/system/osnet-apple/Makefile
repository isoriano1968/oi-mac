#
# This file and its contents are supplied under the terms of the
# Common Development and Distribution License ("CDDL"), version 1.0.
# You may only use this file in accordance with the terms of version
# 1.0 of the CDDL.
#
# A full copy of the text of the CDDL should have accompanied this
# source.  A copy of the CDDL is also available via the Internet at
# http://www.illumos.org/license/CDDL.
#

#
# Copyright 2026 isoriano1968
#

# osnet-apple: the OS packages of OpenIndiana's osnet build (OSNET_VERSION)
# that carry our Apple fixes, rebuilt as a whole from the illumos-gate commit
# of that build (GATE_COMMIT) plus ../osnet-common/patches, and republished under their own
# names at OSNET_VERSION.OSNET_REV, one above OI's, for the OI-Apple
# installer, the updater and the Macs
# (notes/oi-apple-installer-eval.md, option a):
#
#   driver/usb                         0001 0002  hubd: root pool on USB
#                                      0017       usbkbm: LED output report
#                                                 with its report id (T2
#                                                 Macs' Caps Lock LED)
#                                      0018       hid: HIDIOCGRDESC, the
#                                                 report descriptor for
#                                                 userland (USB joysticks:
#                                                 libusbhid, SDL, VICE)
#                                      0020       hid: polls with the
#                                                 endpoint packet size and
#                                                 again after transfer errors
#                                      0021       xhci: address a device
#                                                 again after its port was
#                                                 reset (reconnects, cfgadm
#                                                 configure, usb_reset)
#                                      0022       usbkbm: fn layer of Apple
#                                                 keyboards (fnmode as Linux
#                                                 hid-apple: media keys on
#                                                 the F-row, fn + F-key,
#                                                 Eject)
#                                      0031       uas: USB Attached SCSI
#                                                 (usbif,class8.6.62), USB 3
#                                                 bulk streams in usba and
#                                                 xhci, xhci stops on a
#                                                 vanished controller (all
#                                                 ones), scsa2usb 512 KiB
#                                                 transfers
#                                      0032       xhci: warm reset of a USB 3
#                                                 root port stuck in
#                                                 SS.Inactive (Thunderbolt
#                                                 ports of the MacBook Pro
#                                                 16,1)
#                                      0037       usbms: the horizontal wheel
#                                                 (AC Pan) as VUID wheel 1
#   system/header/header-usb           0018       <sys/usb/clients/hid/hid.h>
#                                                 with HIDIOCGRDESC
#                                      0037       <sys/usb/clients/usbms/
#                                                 usbms.h> with the wheels
#                                      0031       <sys/usb/usbai.h> with
#                                                 USB_PROTO_MS_UAS
#   driver/audio                       0019       audio: OSS SETFRAGMENT and
#                                                 POLICY size the stream's
#                                                 buffer (PulseAudio's
#                                                 module-oss latency)
#   system/kernel/platform             0003       console on the GPU that owns
#                                                 the UEFI framebuffer (unix,
#                                                 consconfig_dacf, gfx_private)
#                                      0004       AP-start reports (unix)
#                                      0005       boot_fb: fonts up to 32x64
#                                      0014       pciehpc: slot with a stuck
#                                                 power fault detector (misc/pcie,
#                                                 Mac Pro 2013 second GPU)
#   system/boot/loader                 0006       loadfont of a known size
#   SUNWcs                             0007       installboot: ESP on 4Kn disks
#                                      0016       installboot: with several
#                                                 ESPs (Mac multi-boot) only
#                                                 the one nearest the pool;
#                                                 -n writes nothing
#                                      0027       devfsadm: /dev/vmm_kpin_test
#   system/extended-system-utilities   0008       mkfs pcfs: FAT16 on 4Kn ESPs
#   driver/network/bge                 0009-0011  BCM57766/57765 hardening
#   driver/storage/nvme                0015       Apple ANS2 (T2, 106b:2005)
#                                                 quirks: one vector, shared
#                                                 command IDs, 128-byte I/O
#                                                 SQEs, CNS 0/1 only
#                                                 (MacBook Pro 16,1); replaces
#                                                 nvme, no second driver
#   system/bhyve                       0025       virtio-gpu device: 2D
#                                                 scanouts, cursor, EDID, and
#                                                 3D through virglrenderer
#                                                 (virgl=gbm|surfaceless,
#                                                 dlopen, no dependency)
#                                      0027       vmm: VM_MAP_HOSTMEM maps
#                                                 another driver's pinned
#                                                 memory into a guest
#                                                 (DMABUF_KPIN on a dma-buf)
#                                      0028       virtio-gpu blob resources,
#                                                 context types, Venus
#                                                 (host-visible BAR 4)
#                                      0029       virtio-gpu maps SHM blobs
#                                                 (Venus rings, tmpfs files)
#                                      0035       virtio-gpu display=unix:
#                                                 (bhyve-viewer), vnc= without
#                                                 fbuf, virtio-mouse
#                                      0036       vmm: VM_MAP_HOSTMEM_VA maps
#                                                 the buffer behind a user
#                                                 mapping (DMABUF_KPIN_MMAP);
#                                                 virtio-gpu maps GL buffer
#                                                 blobs by their host mapping
#                                      0038       virtio-gpu display socket
#                                                 0666 (access by the zone
#                                                 path; bhyve-viewer helper)
#                                      0039       virtio-gpu display: all
#                                                 planes of GBM scanouts
#                                      0040       virtio-gpu EDID: common
#                                                 modes besides w x h
#                                      0041       virtio-gpu display: linear
#                                                 copies of textures without
#                                                 a format modifier
#                                      0042       virtio-gpu display: nothing
#                                                 before the viewer hello
#                                      0043       virtio-gpu display: cursor
#                                                 position, new shapes only
#                                      0044       build the hda sound device
#                                      0045       hda play=display: sound to
#                                                 the virtio-gpu viewer
#                                      0046       hda play=display holds the
#                                                 sound for a slow viewer
#                                                 (FIFO) instead of dropping
#   system/library/bhyve               0027       vm_map_hostmem()
#                                      0036       vm_map_hostmem_va()
#   system/bhyve/tests                 0027       vmm_kpin_test, hostmem_map
#                                      0029       hostmem_map: tmpfs files
#                                      0036       hostmem_map_va
#   system/kernel                      0029       tmpfs: kernel pins of
#                                                 regular files (DMABUF_KPIN,
#                                                 a pinned file cannot shrink)
#   driver/i86pc/platform              0033       asy: Intel LPSS UARTs
#                                                 (DesignWare APB), alias
#                                                 pci8086,a328 (MacBook Pro
#                                                 16,1 Bluetooth UART)
#   system/header/header-storage       0033       <sys/asy.h> with the LPSS
#                                                 registers
#   SUNWcsd                            0034       /etc/dacf.conf: bthid
#                                                 keyboard and mouse into the
#                                                 console streams
#
# Every package is the nightly's own package of the patched tree, never a
# single file.  osnet-apple.p5m (a pkgmogrify transform) lowers their
# dependencies on the other osnet packages to OI's OSNET_VERSION and ties each
# one to osnet-incorporation OSNET_VERSION (incorporate): a newer osnet build then waits for
# a rebuild here instead of silently putting the stock modules back.
#
# Pristine source: the GitHub snapshot of the commit (as ports/bge-57766).
# OI does not build that tree as it is: oi-userland's
# components/openindiana/illumos-gate adds its patches (useradd, passwd,
# DEFAULT_MAXPID, TCP buffers, gettext, ...), build settings (Perl, Python,
# boot banner), overlay files (loader branding, /etc/profile, ...) and
# publish transforms.  They are taken from oi-userland at the commit OI's
# OSNET_VERSION packages name (userland.info.git-rev, OI_USERLAND_REV), from a local
# oi-userland clone (OI_USERLAND), and applied first, then ../osnet-common/patches.
# The nightly runs with illumos.sh from the same tree plus
# ../osnet-common/osnet.env and osnet-apple.env.  Packages, nightly and
# publish are the shared recipe of ../osnet-common (as osnet-sparc); this
# file sets the x86 facts, the packages it republishes and its tests.
#
# Run on OpenIndiana with GNU make (about 45 min at -j14; an LLVM-size build
# must not run at the same time):
#   gmake prep      download, verify, extract, patch (git repo for nightly)
#   gmake resolve-image  user image of hipster at the target build, for
#                   pkgdepend resolve (also done by gmake build)
#   gmake build     nightly -> build/.../packages/i386/nightly-nd/repo.redist
#   gmake publish   the packages above, transformed, into $(REPO)
#   gmake publish-rest  the same, skipping versions already in $(REPO)
#   gmake compare   file lists against OI's own OSNET_VERSION packages
#   gmake check     userland tests of patched code (files/*_test.c)
#   gmake lint      pkglint of the transformed manifests (hipster cache)
#   gmake clean

COMPONENT_NAME=		osnet-apple
# OSNET_LINE: the osnet build the packages are made for.  23520 is the
# default (hipster of 2026-12-07: current hipster userland requires osnet
# 23519/23520, so every Mac follows hipster with a plain pkg update);
# 23512 is hipster of 2026-12-01 (the Macs followed the official packages
# again, with userland-incorporation 35693); 23464 is the Mac Pro's build;
# 23395 is the build of the OI-Mac r1 set (the MacBook Pro 14,3, and with
# it the 16,1 until 23512), whose oi-local packages (service/hal, audiohd,
# the apple groups, userland-incorporation 35449) require 23395:
#   gmake OSNET_LINE=23395 prep build compare lint publish
# Each line has its own build directory and revision.
OSNET_LINE?=		23520
# OI's publish transforms that changed between the lines: until 23464 OI
# dropped the dependencies on the GCC compat links (oi-userland 42941cba,
# "no more GCC compat links", removed that transform for 23512).
OI_PUBLISH_OLD=		oi-publish-gcc-compat.p5m
ifeq ($(OSNET_LINE),23520)
# hipster osnet 23520 (2026-12-07): illumos-gate 86a9cb68d2, oi-userland
# 7189ce10 (osnet-incorporation's illumos-gate.info.git-rev and
# userland.info.git-rev of OI's 23520 packages of 2026-12-07 22:32; the
# first 23520 publication of 2026-12-06 had the same gate commit and
# oi-userland 3c6506e6, with the same components/openindiana/illumos-gate).
# The files patches/ touch did not change between 478432bc6f and
# 86a9cb68d2: the same patches as 23512.7.
GATE_COMMIT=		86a9cb68d293e6bd09ccd6d2a4317936f4b7ac91
GATE_SHORT=		86a9cb68d2
OSNET_VERSION=		0.5.11-2026.0.0.23520
OSNET_BRANCH=		2026.0.0.23520
# .1: first build on 23520 (patches 0001-0021);
# .2: patch 0022 (usbkbm: fn layer of Apple keyboards), driver/usb only;
# .3: 0022 takes the fn key's field at any size (the Magic Keyboard
#     declares it 7 bits wide), driver/usb only
# .4: patch 0025 (bhyve virtio-gpu), system/bhyve only; 0026 (no build
# path in kernel objects: vmm and ppt held usr/src/compat/bhyve/dev/pci/
# pcivar.h by absolute path, refused by the gate).  Patches 0023 and
# 0024 (shared with osnet-sparc: no build host name in the USDT objects, no
# build path in the .pyc files) come with the next full build; they change
# none of PACKAGES (the USDT objects and the .pyc files are in libc, nfs,
# zfs and python packages OI publishes itself).  A full build's kernel
# version string is illumos-86a9cb68d2-oi<rev> (-apple<rev> until .3).
# .5: patches 0027 (vmm VM_MAP_HOSTMEM, <sys/dmabuf_kpin.h>, vmm interface
# version 21) and 0028 (virtio-gpu blobs and Venus): system/bhyve (vmm and
# bhyve change together), system/library/bhyve (libvmmapi's
# vm_map_hostmem) and system/bhyve/tests (vmm_kpin_test, hostmem_map).
# .6: 0029 (tmpfs answers DMABUF_KPIN; virtio-gpu maps SHM blobs, the
# rings of Venus contexts), 0030 (VNC AltGr), and in 0027 (vmm: ENOTSUP
# for ENXIO and ENOSYS too; hostmem_map destroys its VM on a failure) and
# 0028 (bhyve keeps PRIV_FILE_WRITE for venus=on, XDG_RUNTIME_DIR /tmp):
# system/kernel (tmpfs; no earlier patch changes it, so it is OI's but for
# tmpfs), system/bhyve and system/bhyve/tests.  The devfsadm link of
# vmm_kpin_test (SUNWcs) and the headers (system/header: tmpnode.h,
# dmabuf_kpin.h, vmm_dev.h comments) come with the next full build.
# .7: system/kernel .6 lacked OI's x86-only etc/system.d/
# reserve_bits_for_tagged_pointers (an emit of OI's publish transforms
# missing here, now osnet-common oi-publish-i386.p5m) and was withdrawn
# before any install; 0030 is withdrawn too (bhyve's VNC server has the
# QEMU extended key event, scancodes for any guest layout; the keysym
# AltGr rules were heuristics): system/kernel and system/bhyve.
# .8: in 0029, tmpfs keeps the pages of a pin page-locked (shared) until
# the release: vmm maps them with hat_devload(), which panicked on the
# unlocked pages of .7 ("loading a mapping to an unlocked page", first
# guest-physical read of the tmpfs case of hostmem_map); kernel .7 is
# withdrawn: system/kernel.
# .9: in 0027, vm_mem_allocated() counts the host memory maps: a vcpu
# access to one took an MMIO exit instead of a nested page fault, and an
# AVX store of Venus (not decodable) aborted bhyve; test hostmem_guest
# (inst_emul) has a vcpu read and write a map: system/bhyve and
# system/bhyve/tests.
# .10: patches 0031 (uas driver, USB 3 bulk streams in usba and xhci,
# xhci stops service when its registers read as all ones, scsa2usb
# transfers up to the HCD maximum) and 0032 (xhci warm resets a USB 3 root
# port whose link is stuck in SS.Inactive: the right-hand Titan Ridge
# ports of the MacBook Pro 16,1): driver/usb and system/header/header-usb.
# The same sources as the hand-installed modules of the 16,1's test BE
# test-23520-warm1 (xhci, usba, scsa2usb; uas one fix later).
# 23520.11-.17 (system/bhyve: 0035-0045) were published from the bhyve
# viewer branch; this branch carries the same patches for the next line,
# 0044 with the .Dd context of 23543's bhyve.8 and bhyve_config.5, plus
# 0046 (hda FIFO for a slow viewer, bhyve .18).
OSNET_REV=		10
# the packages a revision republishes: those whose content it changes (the
# others stay at the revision before, which satisfies every dependency)
PUBLISH_PACKAGES=	driver/usb system/header/header-usb
COMPONENT_ARCHIVE_HASH=	\
	sha256:df3d329bb27d0af7714cbfd63d113b636bf7716591254b86b81852a6891e0be6
OI_USERLAND_REV=	7189ce10b27b05674d5305b48c665affe09d5034
# hipster's userland when OI published 23520 (2026-12-07 22:32)
USERLAND_VERSION=	0.5.11-2026.0.0.35766
OI_PUBLISH_OLD=
BUILD_DIR=		$(CURDIR)/build-23520
else ifeq ($(OSNET_LINE),23512)
# hipster osnet 23512 (2026-12-01): illumos-gate 478432bc6f, oi-userland
# f0453fca (osnet-incorporation's illumos-gate.info.git-rev and
# userland.info.git-rev).
GATE_COMMIT=		478432bc6ffb6e53c6cf827fefe887e539197106
GATE_SHORT=		478432bc6f
OSNET_VERSION=		0.5.11-2026.0.0.23512
OSNET_BRANCH=		2026.0.0.23512
# .1: first build on 23512 (patches 0001-0015); userland.info.git-rev set
# (until 23464.4 and 23395.4 it was the unexpanded "$(OI_USERLAND_REV)");
# .2: patch 0016 (installboot: ESP nearest the pool, dry run);
# .3: patch 0017 (usbkbm: LED report with its report id; was
# ports/usbkbm-ledid as a hand-copied module);
# .4: patch 0018 (hid: HIDIOCGRDESC report descriptor ioctl) and
# system/header/header-usb, which delivers its header;
# .5: patch 0019 (audio: OSS fragment hints take effect) and driver/audio;
# .6: patch 0020 (hid: input stopped after one interrupt transfer error);
# .7: patch 0021 (xhci: a device whose port was reset kept a stale slot
# address, every transfer a USB Transaction Error)
OSNET_REV=		7
COMPONENT_ARCHIVE_HASH=	\
	sha256:882534774f359f847769a4ed1eb5a49ddbf2c0ea0a09aa622dd0281dacdb774e
OI_USERLAND_REV=	f0453fcac9c78997b37c7213123490ac423f58d4
# hipster's userland when OI published 23512 (2026-12-01 22:31)
USERLAND_VERSION=	0.5.11-2026.0.0.35687
OI_PUBLISH_OLD=
BUILD_DIR=		$(CURDIR)/build-23512
else ifeq ($(OSNET_LINE),23464)
# hipster osnet 23464 (2026-11-27): illumos-gate e01c3f9b46, oi-userland
# 6945a247 (osnet-incorporation's illumos-gate.info.git-rev and
# userland.info.git-rev).
GATE_COMMIT=		e01c3f9b46a15b85e34bcc4c9d7fb31fb1f350ca
GATE_SHORT=		e01c3f9b46
OSNET_VERSION=		0.5.11-2026.0.0.23464
OSNET_BRANCH=		2026.0.0.23464
# .1: first build on 23464 (patches 0001-0014); .2: dependencies resolved
# against an image of the target build (RESOLVE_IMAGE), not the build host;
# .3: patch 0015 (ANS2 NVMe) and driver/storage/nvme; .4: 0015 with the
# alias pciex106b,2005 (the ANS2's class is 0x018002, not NVMe's)
OSNET_REV=		4
COMPONENT_ARCHIVE_HASH=	\
	sha256:5e9cbe14e35bd81195bbefcaf68c5584927701f8f94c265444c22020178edde4
# oi-userland commit of OI's own build (its packages'
# userland.info.git-rev); https://github.com/OpenIndiana/oi-userland
OI_USERLAND_REV=	6945a2472e3145430bd4e37193e4eddfcfd70928
# the userland hipster had when OI built OSNET_VERSION (RESOLVE_IMAGE)
USERLAND_VERSION=	0.5.11-2026.0.0.35657
BUILD_DIR=		$(CURDIR)/build
else ifeq ($(OSNET_LINE),23395)
# hipster osnet 23395: illumos-gate 586678ac1b, oi-userland 221d36b0.
GATE_COMMIT=		586678ac1bcbd77644a6ec4dac7f79d676cfb4ec
GATE_SHORT=		586678ac1b
OSNET_VERSION=		0.5.11-2026.0.0.23395
OSNET_BRANCH=		2026.0.0.23395
# .1 r1, .2 patch 0012, .3 patch 0013 (loader and SUNWcs only on the r1
# media); .4: patches 0014 and 0015 (ANS2 NVMe, with the alias
# pciex106b,2005), driver/storage/nvme, dependencies resolved against an
# image of 23395 + userland 35449; .5: patch 0016 (installboot: ESP
# nearest the pool, dry run)
OSNET_REV=		5
COMPONENT_ARCHIVE_HASH=	\
	sha256:ad278ac9dcb58e92e0a441a5a302c25692ca4c1ee435d7464b79858c04e40acf
OI_USERLAND_REV=	221d36b0d4eb91c42667184ce7f76b06806f84dd
USERLAND_VERSION=	0.5.11-2026.0.0.35449
BUILD_DIR=		$(CURDIR)/build-23395
else
$(error OSNET_LINE must be 23520, 23512, 23464 or 23395)
endif

# The shared recipe (../osnet-common): download, OI's recipe, patches and
# nightly (osnet-prep.mk), OI's publish step (oi-publish.mk), the build
# settings (osnet.env, then osnet-apple.env).
OSNET_COMMON=		../osnet-common
GATE_REMOTE=		https://github.com/illumos/illumos-gate
# x86 builds upstream illumos-gate as it is
UPSTREAM_COMMIT=	$(GATE_COMMIT)
OI_USERLAND?=		$(HOME)/src/oi-userland
ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives
OSNET_JOBS?=		14

# ../osnet-common/patches is the shared series: every patch applies on x86 (osnet-sparc
# takes the arch-neutral ones from here).
OSNET_PATCHES=		$(sort $(wildcard $(OSNET_COMMON)/patches/*.patch))

PACKAGES=	driver/usb system/kernel/platform system/boot/loader SUNWcs \
		system/extended-system-utilities driver/network/bge \
		driver/storage/nvme system/header/header-usb driver/audio \
		system/bhyve system/library/bhyve system/bhyve/tests \
		system/kernel driver/i86pc/platform SUNWcsd \
		system/header/header-storage
REQUIRED_PACKAGES=	$(PACKAGES)
# The role of this recipe: republish the packages a revision changes over
# OI's own build (oi-publish.mk; every package by default: a new
# OSNET_LINE, a first revision).  osnet-sparc publishes "all".
PUBLISH_PACKAGES?=	$(PACKAGES)

# The image pkgdepend resolves against: OI's osnet-incorporation
# OSNET_VERSION (our packages sit on top of OI's build) and the userland
# hipster had when OI built it, plus RESOLVE_PKGS (osnet-prep.mk).  The
# build host's own image is another OS build (23464.1 required zlib 1.3.2
# where OI's 23464 requires 1.4).
HIPSTER=		https://pkg.openindiana.org/hipster
RESOLVE_INCORPORATIONS=	\
	consolidation/osnet/osnet-incorporation@$(OSNET_VERSION) \
	consolidation/userland/userland-incorporation@$(USERLAND_VERSION)

REPO?=			$(HOME)/oi-local-repo
PUBLISHER=		oi-local
LINT_CACHE?=		$(HOME)/src/lint-cache-hipster

include $(OSNET_COMMON)/osnet-prep.mk
include $(OSNET_COMMON)/oi-publish.mk

# Same paths and dependencies as OI's own OSNET_VERSION packages (a difference means
# the build or the transforms differ from OI's), apart from the incorporate
# dependency osnet-apple.p5m adds.
PATHS=	sed -n 's/.* path=\([^ ]*\).*/\1/p' | LC_ALL=C sort -u
DEPS=	sed -n '/^depend /{/type=incorporate/d;s/:[0-9TZ]*\( \|$$\)/\1/g;p;}' | \
	tr ' ' '\n' | sed -n 's/^fmri=//p' | LC_ALL=C sort -u
compare: $(BUILD_DIR)/.transformed
	for p in $(PUBLISH_PACKAGES); do \
		n=`echo $$p | sed 's,/,%2F,g'`; m=`ls $(MANIFESTS)/$$n@*.p5m`; \
		stock=`sed -n 's,.*name=pkg.fmri value=pkg://$(PUBLISHER)/\(.*\)\.$(OSNET_REV):.*,\1,p' $$m`; \
		/usr/bin/pkg contents -m -r pkg://openindiana.org/$$stock \
		    > $(BUILD_DIR)/stock.p5m; \
		echo "== $$p (against $$stock)"; \
		cat $(BUILD_DIR)/stock.p5m | $(PATHS) > $(BUILD_DIR)/stock.paths; \
		cat $$m | $(PATHS) > $(BUILD_DIR)/ours.paths; \
		diff $(BUILD_DIR)/stock.paths $(BUILD_DIR)/ours.paths; \
		cat $(BUILD_DIR)/stock.p5m | $(DEPS) > $(BUILD_DIR)/stock.deps; \
		cat $$m | $(DEPS) > $(BUILD_DIR)/ours.deps; \
		diff $(BUILD_DIR)/stock.deps $(BUILD_DIR)/ours.deps; \
	done; true


# Userland tests of patched kernel code, taken from the patched tree (no
# nightly needed, only gmake prep): the nvme alias for the ANS2, and
# nvme_ans2_test.c, which runs nvme_next_cid()
# and NVME_SQ_ENTRY() of patch 0015 through the command ID ring and the
# submission queue stride of an ANS2 I/O queue and of other controllers;
# usbkbm_fn_test.c, which runs the Apple fn layer of patch 0022 (the report
# format read through the real hidparser.c from the descriptor, report
# unpacking, translation in every fnmode, release with the pressed station)
# on the descriptor and reports of the Magic Keyboard with Numeric Keypad.
NVME_SRC=	$(SRC_DIR)/usr/src/uts/common/io/nvme
USBKBM_C=	$(SRC_DIR)/usr/src/uts/common/io/usb/clients/usbkbm/usbkbm.c
USBKBM_H=	$(SRC_DIR)/usr/src/uts/common/sys/usb/clients/usbkbm/usbkbm.h
USB_SYS=	$(SRC_DIR)/usr/src/uts/common/sys/usb
HIDPARSER_C=	$(SRC_DIR)/usr/src/uts/common/io/usb/clients/hidparser/hidparser.c
TEST_DIR=	$(BUILD_DIR)/test
TEST_CC=	/usr/gcc/10/bin/gcc -m64 -O2 -std=gnu99 -Wall -Wextra -Werror \
		-Wno-unused-parameter
# hidparser.c as it is, kernel style: only errors stop the test
HP_CC=		/usr/gcc/10/bin/gcc -m64 -O2 -std=gnu99 -w
check: $(BUILD_DIR)/.patched
	rm -rf $(TEST_DIR)
	mkdir -p $(TEST_DIR)
	/usr/bin/nawk '/^static uint16_t$$/ { h = $$0; next } \
	    h != "" && /^nvme_next_cid\(/ { p = 1; print h } { h = "" } \
	    p { print } p && /^}/ { p = 0 }' \
	    $(NVME_SRC)/nvme.c > $(TEST_DIR)/next_cid.inc
	/usr/bin/sed -n '/^#define[	 ]*NVME_SQ_ENTRY/,/^$$/p' \
	    $(NVME_SRC)/nvme_var.h > $(TEST_DIR)/sq_entry.inc
	test -s $(TEST_DIR)/next_cid.inc && test -s $(TEST_DIR)/sq_entry.inc
	# the ANS2 (class 0x018002) binds by its ID
	grep -q 'alias=pciex106b,2005' \
	    $(SRC_DIR)/usr/src/pkg/manifests/driver-storage-nvme.p5m
	cd $(TEST_DIR) && $(TEST_CC) -I. -o nvme_ans2_test \
	    $(CURDIR)/files/nvme_ans2_test.c && ./nvme_ans2_test
	# usbkbm (0022): the Apple fn layer, the report format read by the
	# patched usbkbm.c through the real hidparser.c from the Magic
	# Keyboard's report descriptor, unpack and translation run on its reports
	/usr/bin/sed -n \
	    -e '/^\/\* Modifier key masks/,/^#define[	 ]*USB_ERRORROLLOVER/p' \
	    -e '/^#define[	 ]*USB_KBD_BOOT_PROTOCOL_PACKET_SIZE/p' \
	    -e '/^#define[	 ]*USBKBM_MAXPKTSIZE/p' \
	    -e '/^typedef struct usbkbm_fn_key {/,/^#define[	 ]*USBKBM_FN_FKEY/p' \
	    $(USBKBM_H) > $(TEST_DIR)/usbkbm_defs.inc
	/usr/bin/sed -n '/^#define[	 ]*USB_APPLE_VID/,/^int[	 ]*usbkbm_apple_fnmode/p' \
	    $(USBKBM_C) > $(TEST_DIR)/fn_tables.inc
	/usr/bin/nawk '/^static [a-z_]+$$/ { h = $$0; next } \
	    h != "" && /^usbkbm_(get_input_format|unpack_usb_packet|is_modkey|report_field|fn_init|fn_xlate)\(/ \
	    { p = 1; print h } { h = "" } p { print } p && /^}/ { p = 0 }' \
	    $(USBKBM_C) > $(TEST_DIR)/fn_funcs.inc
	test `grep -c '^usbkbm_' $(TEST_DIR)/fn_funcs.inc` -eq 6
	test -s $(TEST_DIR)/usbkbm_defs.inc && test -s $(TEST_DIR)/fn_tables.inc
	mkdir -p $(TEST_DIR)/sys/usb/usba $(TEST_DIR)/sys/usb/clients/hid \
	    $(TEST_DIR)/sys/usb/clients/hidparser
	for h in usba.h usbai.h usba/usbai_version.h usba/usbai_private.h; do \
		cp files/usbkbm_test_usba.h $(TEST_DIR)/sys/usb/$$h || exit 1; \
	done
	cp $(USB_SYS)/clients/hid/hid.h $(TEST_DIR)/sys/usb/clients/hid/
	cp $(USB_SYS)/clients/hidparser/*.h $(TEST_DIR)/sys/usb/clients/hidparser/
	cd $(TEST_DIR) && $(HP_CC) -I. -D_init=hidparser_init_ \
	    -D_fini=hidparser_fini_ -D_info=hidparser_info_ -c -o hidparser.o \
	    $(HIDPARSER_C)
	cd $(TEST_DIR) && $(TEST_CC) -I. -o usbkbm_fn_test \
	    $(CURDIR)/files/usbkbm_fn_test.c hidparser.o && ./usbkbm_fn_test

.PHONY: check compare
