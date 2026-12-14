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

# osnet-sparc: the whole osnet of OpenIndiana SPARC on the same osnet line
# as x86 (OSNET_LINE, today hipster 23520 = illumos-gate 86a9cb68d2), built
# on the T4 (the SPARC build master) and published to its oi-local.
#
# Upstream illumos-gate no longer builds SPARC.  Klaus Ziegler keeps the
# SPARC port as a series on top of upstream (github.com/klausz65/
# illumos-gate, master); his master of 2026-12-09 (GATE_COMMIT) is
# upstream 86a9cb68d2 (UPSTREAM_COMMIT, the gate of OI's x86 23520) plus
# 194 SPARC commits, so x86 and SPARC share one gate.  Hipster's own SPARC
# osnet is still 0.5.11-2025.0.0.21764 (31d3d510d0, Dec 2025): unlike x86
# (../osnet-apple republishes a few packages over OI's build) every osnet
# package is ours here.
#
# The tree, in this order (gmake prep; each step one git commit, so `git
# log` in the build tree shows what the packages carry):
#   1. pristine: the GitHub snapshot of GATE_COMMIT (sha256 checked)
#   2. OI's recipe for the same build: oi-userland's
#      components/openindiana/illumos-gate patches at OI_USERLAND_REV,
#      applied as OI applies them (failed hunks dropped: the useradd.8
#      hunks of its 0002, exactly as on x86)
#   3. OVERLAY_PATCHES: the shared series ../osnet-common/patches, all but
#      the x86-only ones, which touch only i86pc/i386 code and the loader
#      SPARC does not build: 0003 0004 0005 0006 0007 0016
#   4. HAL_PATCHES: ../../../ports/hal-ntfs (x86 republishes service/hal
#      from them; here they are part of the build)
#   5. patches/: the SPARC series and fixes not (yet) in Klaus's tree or
#      upstream (see patches/ and the plan for their upstream status)
# Every patch of 3-5 must apply; nothing is resolved automatically.
# Download, patching, nightly and publish are the shared recipe of
# ../osnet-common (osnet-prep.mk, oi-publish.mk, osnet.env), the same as
# ../osnet-apple; this file sets the SPARC facts.
#
# Run on OpenIndiana SPARC with GNU make, inside the T4's build BE
# (sparc-build-chroot.sh does the chroot):
#   gmake prep           download, verify, extract, patch (git repo)
#   gmake resolve-image  user image of hipster SPARC at USERLAND_VERSION
#   gmake build          nightly -> build-LINE/.../packages/sparc/nightly-nd/repo.redist
#   gmake publish        every package OI publishes, through OI's publish
#                        transforms and osnet-sparc.p5m, into REPO (default:
#                        the staging repository, never oi-local directly)
#   gmake publish-rest   the same, skipping versions already in REPO
#   gmake lint | clean

COMPONENT_NAME=		osnet-sparc
OSNET_LINE?=		23520
ifeq ($(OSNET_LINE),23520)
# hipster osnet 23520 (2026-12-07): illumos-gate 86a9cb68d2, oi-userland
# 7189ce10, as ../osnet-apple
UPSTREAM_COMMIT=	86a9cb68d293e6bd09ccd6d2a4317936f4b7ac91
GATE_REMOTE=		https://github.com/klausz65/illumos-gate
# klausz65/illumos-gate master of 2026-12-09 19:22 UTC: 86a9cb68d2 + 194
GATE_COMMIT=		a52449e9fdd751653b6a597b38bc86ea9ca04832
GATE_SHORT=		a52449e9fd
COMPONENT_ARCHIVE_HASH=	\
	sha256:6e9f55a1f33f6bbdd6ef2b4ca750f9e42e863550647e46f5b8353e6a33ab02f4
OSNET_VERSION=		0.5.11-2026.0.0.23520
OSNET_BRANCH=		2026.0.0.23520
# The package revision (0.5.11-OSNET_BRANCH.OSNET_REV), never reused: .1
# was 6babbb3af1, .2 is a52449e9fd (uname illumos-a52449e9fd-oi1, from a
# separate build count).  From .3 on the kernel version string is
# illumos-GATE_SHORT-oiOSNET_REV, the scheme of every OI machine (x86 too).
OSNET_REV=		2
OI_USERLAND_REV=	7189ce10b27b05674d5305b48c665affe09d5034
# hipster SPARC's newest userland-incorporation (2026-12-03): the resolve
# image (x86 uses its 35766; SPARC has no 35766 yet)
USERLAND_VERSION=	0.5.11-2026.0.0.35706
BUILD_DIR=		$(CURDIR)/build-23520
else
$(error OSNET_LINE must be 23520)
endif

OSNET_COMMON=		../osnet-common
# instead of a clone: OI_ARCHIVE, a git archive of OI_COMPONENT and
# tools/runtime-perl.p5m at OI_USERLAND_REV (the T4 has no current clone)
OI_USERLAND?=		$(HOME)/src/oi-userland
ARCHIVE_DIR?=		$(HOME)/src/archives
OSNET_JOBS?=		64

OVERLAY_DIR=		$(OSNET_COMMON)/patches
OVERLAY_PATCHES=	\
	$(OVERLAY_DIR)/0001-hubd-usb-root-disk-moves-to-another-port.patch \
	$(OVERLAY_DIR)/0002-hubd-attach-time-pass-resets-usb-root-disk.patch \
	$(OVERLAY_DIR)/0008-mkfs_pcfs-fat32-min-clusters.patch \
	$(OVERLAY_DIR)/0009-bge-keep-BCM57766-status-block-and-rings-below-2-GB.patch \
	$(OVERLAY_DIR)/0010-bge-BCM57765-family-read-DMA-mode-as-tg3-sets-it.patch \
	$(OVERLAY_DIR)/0011-bge-warn-about-Broadcom-s-placeholder-MAC-address.patch \
	$(OVERLAY_DIR)/0012-boot-no-build-host-paths-in-the-loaders.patch \
	$(OVERLAY_DIR)/0013-build-no-build-host-paths-in-ON-objects.patch \
	$(OVERLAY_DIR)/0014-pciehpc-slot-with-a-stuck-power-fault-detector.patch \
	$(OVERLAY_DIR)/0015-nvme-apple-ans2-t2-quirks.patch \
	$(OVERLAY_DIR)/0017-usbkbm-led-report-with-its-report-id.patch \
	$(OVERLAY_DIR)/0018-hid-report-descriptor-ioctl.patch \
	$(OVERLAY_DIR)/0019-audio-oss-fragment-hints-take-effect.patch \
	$(OVERLAY_DIR)/0020-hid-polls-after-transfer-errors.patch \
	$(OVERLAY_DIR)/0021-xhci-address-device-again-after-port-reset.patch \
	$(OVERLAY_DIR)/0022-usbkbm-apple-fn-layer.patch \
	$(OVERLAY_DIR)/0023-build-no-build-host-name-in-the-USDT-objects-dtrace-.patch \
	$(OVERLAY_DIR)/0024-build-no-build-host-path-in-the-installed-.pyc-files.patch
HAL_PATCHES=		$(sort $(wildcard ../../../ports/hal-ntfs/patches/*.patch))
SPARC_PATCHES=		$(sort $(wildcard patches/*.patch))
OSNET_PATCHES=		$(OVERLAY_PATCHES) $(HAL_PATCHES) $(SPARC_PATCHES)

REQUIRED_PACKAGES=	consolidation/osnet/osnet-incorporation system/kernel \
			system/kernel/platform driver/usb driver/graphics/efb \
			service/hal
# The role of this recipe: the whole osnet is ours, every package of the
# nightly that OI publishes (oi-publish.mk).  osnet-apple republishes a
# list.
PUBLISH_PACKAGES=	all
# OI's (x86) ignore list has one package SPARC needs: system/library/
# processor delivers the sun4u/sun4v boot blocks (bootblk for zfs, ufs,
# hsfs, cpio) and the platmod modules of the T200 and Netra-CP3060;
# hipster SPARC still ships it (21764), x86 has nothing in it.
OI_IGNORE_KEEP=		system/library/processor

# pkgdepend resolves against a user image of hipster SPARC at
# USERLAND_VERSION (osnet-prep.mk, with its RESOLVE_PKGS).  No
# osnet-incorporation: every ON package comes from this build.
HIPSTER=		https://pkg.openindiana.aurora-opencloud.org/oi-sparc/
RESOLVE_INCORPORATIONS=	\
	consolidation/userland/userland-incorporation@$(USERLAND_VERSION)

# staging first; the follower promotes to oi-local after the checks
REPO?=			$(HOME)/osnet-sparc-staging
PUBLISHER=		oi-local
# Known lint: manifest005.2 in 14 packages (SUNWcs shell/ksh93, python
# libbe/solaris/zfs, tests), the gate's manual depend next to pkgdepend's
# resolved one, as in the published 2026.0.0.5; x86 never lints these
# (osnet-apple republishes a few packages only).  The repository check
# against hipster is the follower's.
LINT_CACHE?=		$(BUILD_DIR)/lint-cache

include $(OSNET_COMMON)/osnet-prep.mk
include $(OSNET_COMMON)/oi-publish.mk
