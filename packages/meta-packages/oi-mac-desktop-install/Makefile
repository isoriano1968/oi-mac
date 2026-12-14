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

# group/oi-mac/desktop_install: what the OI Mac live media and the systems
# installed from them need, as one group package (as OI's mate_install).
# The media install entire, the incorporations and this group, not a
# hand-made package list; an installed system keeps the group, so
# "pkg update" keeps it complete.  The versions come from the
# incorporations (osnet, userland with the OI Mac locks, install).
BUILD_STYLE =		pkg

include ../../../make-rules/shared-macros.mk

COMPONENT_NAME =	oi-mac-desktop-install
COMPONENT_VERSION =	1.0
# 2: the GNOME libraries by the names hipster and the oi-userland PRs
# use (library/gnome/libspelling, gnome-autoar, evolution-data-server,
# tinysparql; gstreamer/plugin/rs)
# 3: no system/applesmc-fancurve; the fans stay on the SMC's automatic
# control unless someone installs the fan curve on purpose
# 4: no desktop/gnome/apple-media-keys; Magic Keyboards get the fn layer
# from usbkbm, MacBooks the media keys from the Touch Bar
# 5: the same environment on every OI machine: oi_mac_same_env, the
#    union of the MacBook Pro 16,1 and 14,3 package sets (Vulkan stack,
#    bhyve with its tests and zone brands, gtk-vnc, TigerVNC, Bluetooth,
#    the Apple drivers and firmware, the games and applications)
# 6: bhyve-viewer 0.1.0 rev 2
# 7: bhyve-viewer 0.1.2; Bluetooth 0.1-2026.0.0.1 (SSP, Magic Mouse 2) and
#    oi-apple-live rev 3 (horizontal wheel) as minimum versions
# 8: bhyve-viewer 0.1.3 (helper profile proc_chroot, file_dac_search)
# 9: without Bluetooth (bthid's endless paging starves the MacBook Pro
#    16,1's Wi-Fi) until its fixed revision
# 10: system/file-system/ntfs-automount (NTFS partitions of internal
#    disks mounted at boot under /media, as USB disks already are)
COMPONENT_REVISION =	10
COMPONENT_SUMMARY =	OI Mac: the live desktop package set
COMPONENT_CLASSIFICATION = Meta Packages/Group Packages
COMPONENT_FMRI =	group/oi-mac/desktop_install
COMPONENT_PROJECT_URL =	https://www.openindiana.org/

include $(WS_MAKE_RULES)/common.mk

PKG_OPTIONS +=		-I $(COMPONENT_DIR)/includes

# The group requires packages of hipster-encumbered (fs-uae-launcher,
# x265-41): every OI machine has that publisher, so pkglint's
# forbidden-publisher check (userland.manifest1001) is skipped, as for
# the encumbered components.
COMPONENT_PKGLINT_ENV +=	ENCUMBERED=true
