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

# bluetooth-utils: NetBSD's btattach(8) (a serial Bluetooth controller
# becomes an HCI unit: bth4 STREAMS module, vendor setup, -a: power on
# through ACPI), btconfig(8) (unit up/down, inquiry, settings),
# bthcid(8) (link keys and PINs for the kernel), btpin(1) (a PIN for one
# pairing) and btdevctl(8) (SDP query of a device, attach it to bthub).
# sdpd (local SDP server) is not ported yet.  Part of the Bluetooth
# port (ports/bluetooth); built against ../libbluetooth (gmake there
# first).
#
# Pristine source: NetBSD src at $(NBSD_COMMIT), each file by sha256;
# patches/0001, 0002: illumos (see their headers).  files/snprintb.c:
# NetBSD libutil's snprintb(3) for btconfig; files/prop: the proplib(3)
# subset btdevctl and bthcid use (XML property list files).  Needs
# libusbhid (system/library/usb/libusbhid) and libevent (library/libevent2).
#
#   gmake / gmake install (into ./build/proto) / gmake manifest (pkglint)
#   gmake publish / gmake clean   (GNU make, on OpenIndiana)

COMPONENT_NAME=		bluetooth-utils
# the port's version, as ../libbluetooth
COMPONENT_VERSION=	0.1
COMPONENT_LICENSE=	BSD-2-Clause AND BSD-3-Clause
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

NBSD_COMMIT=		6aa8362ab2ebb8f375a024cce393b991e9ecde26
NBSD_SHORT=		6aa8362a
NBSD_URL=		https://raw.githubusercontent.com/NetBSD/src/$(NBSD_COMMIT)
NBSD_FILES=	\
  usr.sbin/btattach/btattach.c:58c3d467335cfb0e2791ef185ca232326f9289e570df887c1387c77df3e92b74 \
  usr.sbin/btattach/btattach.h:4cbcf77d1aa596acde0a44e7c3cdcec841867e0db44b6fe2c279e12140d428d4 \
  usr.sbin/btattach/btattach.8:19157be32ca1cc075675375d3a3ed93a7b7e3938dde36ba7e8161da0138f9117 \
  usr.sbin/btattach/firmload.c:5cf5d4c559ee14ab61202dd1f5db1069927197779a8dbac76581980c9a828fe0 \
  usr.sbin/btattach/firmload.h:9b38ef16e5b8c0e6b1c379cfda9a0b81ee436e4b4c9696bf7b2a24baadccb30e \
  usr.sbin/btattach/init_bcm43xx.c:2c25439d61fbfd410f9cd8216152a7f8bc4dd9f7dbb974b58dc351d4d9f46f53 \
  usr.sbin/btattach/init_bgb2xx.c:5ea16751084b68cb1691e5985d1d207fff06d563e5a72f7c57413cea7ea2fc46 \
  usr.sbin/btconfig/btconfig.c:2a3bee88fc02c9cedec0c1facaa45e7457e7a3eee88a7ce6c4a8bc546b31c59c \
  usr.sbin/btconfig/btconfig.8:16405ae313ec4c9517544eeaa18586d070757de93772a4828268fe160a282b59 \
  usr.sbin/btdevctl/btdevctl.c:65a7954257fd2b7792476f71b8901cff4e2395bdc514dd52febbdb040784d0ae \
  usr.sbin/btdevctl/btdevctl.h:0513ac9db991d23b2810d5e152249a666986d32159387eb738c1806f87c365cb \
  usr.sbin/btdevctl/db.c:203dcab2e2fdbf98fc12682bf6ad8943494e13555cbfb33bf23d07f914af71e1 \
  usr.sbin/btdevctl/print.c:4f4edfb4f1811a7de65515bd5ed7a772116b2a9116a35a89a4c1ef202bbaba05 \
  usr.sbin/btdevctl/sdp.c:ffcf3691bc80573902e03f59cf77e3bd57c57a1f9d244eb155cd47eb18b8d457 \
  usr.sbin/btdevctl/btdevctl.8:02bb126ffe0d8d03fc13eb4eeff9fa0397e96ed0495a29c32c14dfeaf13667d5 \
  sys/dev/bluetooth/btdev.h:3212a8bb3474a2e2b81d23c499f7bff47520bf79508c153ae24418cc262bccbb \
  sys/dev/bluetooth/bthidev.h:15e6c6456b5dfdd11403b98ad01bdfcd3e148d58de669ae467205f52abf28c21 \
  sys/dev/bluetooth/btsco.h:45e0ae63993bd9e97b0211d36d533166f83c3ba96b2798e0d39654cf49e75bc5 \
  usr.sbin/bthcid/bthcid.c:7dacaa8645a4a205994982affa626c70e720c004ace2494c6265681ae347cacf \
  usr.sbin/bthcid/bthcid.h:4716e43e649fff75d0de9d7124327e43b4d50ac883b916950d33bb1a98a7dad8 \
  usr.sbin/bthcid/client.c:154df9c641b10fc4dacd27c59cdfc6c9c9bbce003900fadcce9d2d5fdf98797e \
  usr.sbin/bthcid/config.c:10c609d6bd4d74cf7c340e3b2aa7655516f4e4a18fb34dfc93b6f5d34d2b437a \
  usr.sbin/bthcid/hci.c:0e0aae580f026cee40c84a8d6b98c16946bacf997475dd68110630b81a91d39e \
  usr.sbin/bthcid/bthcid.8:9c46809d35dac79898a83d406405cee56429a982726e8947cada424662b32a63 \
  usr.bin/btpin/btpin.c:b5a497510cce9d655b0aab694bef48c7524556f0297bfe66118d54d3c9bc436b \
  usr.bin/btpin/btpin.1:520cda6829f0c0719772aed3972768f426a4c92445aa112ef9354e3f8effe447

ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives
NBSD_DIR=		$(ARCHIVE_DIR)/netbsd-src-$(NBSD_SHORT)
BUILD_DIR=		$(CURDIR)/build
SRC_DIR=		$(BUILD_DIR)/netbsd-src
PROTO=			$(BUILD_DIR)/proto
LIBBT=			$(CURDIR)/../libbluetooth
MACH:=			$(shell /usr/bin/uname -p)

CC=			/usr/gcc/14/bin/gcc
GPATCH=			/usr/bin/gpatch
CURL=			/usr/bin/curl -fL --retry 3
DIGEST=			/usr/bin/digest -a sha256

CFLAGS=		-m64 -O2 -Wall -Werror
CFLAGS+=	-ffile-prefix-map=$(HOME)=/build
CFLAGS+=	-ffile-prefix-map=$(CURDIR)=/usr/src/ports/$(COMPONENT_NAME)
CPPFLAGS=	-D_XOPEN_SOURCE=600 -D__EXTENSIONS__ \
		-I$(LIBBT)/files/compat -I$(LIBBT)/build/include \
		-include sys/endian.h
LDFLAGS=	-m64 -L$(LIBBT)/build
LIBS=		-lbluetooth -lsocket -lnsl -lresolv

BTATTACH_SRCS=	btattach.c firmload.c init_bcm43xx.c init_bgb2xx.c
BTDEVCTL_SRCS=	btdevctl.c db.c print.c sdp.c
BTHCID_SRCS=	bthcid.c client.c config.c hci.c
# <dev/bluetooth/*.h> from the NetBSD tree, <prop/proplib.h> from files/
M2_CPPFLAGS=	-I$(SRC_DIR)/sys -Ifiles

# the programs are linked with a relative output name (ld keeps it in a
# STT_FILE symbol, a build host path otherwise)
PROGS=		btattach btconfig btdevctl bthcid btpin

all: $(PROGS:%=$(BUILD_DIR)/%)

$(NBSD_DIR)/.fetched-$(COMPONENT_NAME):
	mkdir -p $(NBSD_DIR)
	for e in $(NBSD_FILES); do \
		p=$${e%%:*}; f=$(NBSD_DIR)/`echo $$p | tr / _`; \
		test -f $$f || { $(CURL) -o $$f.part $(NBSD_URL)/$$p && \
		    mv $$f.part $$f; } || exit 1; \
	done
	touch $@

$(BUILD_DIR)/.unpacked: $(NBSD_DIR)/.fetched-$(COMPONENT_NAME)
	for e in $(NBSD_FILES); do \
		p=$${e%%:*}; h=$${e##*:}; f=$(NBSD_DIR)/`echo $$p | tr / _`; \
		test "`$(DIGEST) $$f`" = "$$h" || \
		    { echo "$$f: wrong sha256" >&2; exit 1; }; \
	done
	rm -rf $(SRC_DIR)
	for e in $(NBSD_FILES); do \
		p=$${e%%:*}; mkdir -p $(SRC_DIR)/`dirname $$p`; \
		cp $(NBSD_DIR)/`echo $$p | tr / _` $(SRC_DIR)/$$p; \
	done
	touch $@

$(BUILD_DIR)/.patched: $(BUILD_DIR)/.unpacked $(wildcard patches/*.patch)
	for p in $(wildcard patches/*.patch); do \
		echo "== $$p"; \
		$(GPATCH) -d $(SRC_DIR) -p1 -N --no-backup-if-mismatch < $$p || \
		    exit 1; \
	done
	touch $@

$(LIBBT)/build/libbluetooth.so:
	@echo "build ../libbluetooth first (gmake -C ../libbluetooth)" >&2
	@exit 1

$(BUILD_DIR)/btattach: $(BUILD_DIR)/.patched $(LIBBT)/build/libbluetooth.so
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $(@:$(CURDIR)/%=%) \
	    $(BTATTACH_SRCS:%=$(SRC_DIR)/usr.sbin/btattach/%) $(LDFLAGS) $(LIBS)
	$(DIGEST) $@

$(BUILD_DIR)/btconfig: $(BUILD_DIR)/.patched $(LIBBT)/build/libbluetooth.so \
    files/snprintb.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $(@:$(CURDIR)/%=%) \
	    $(SRC_DIR)/usr.sbin/btconfig/btconfig.c files/snprintb.c \
	    $(LDFLAGS) $(LIBS)
	$(DIGEST) $@

$(BUILD_DIR)/btdevctl: $(BUILD_DIR)/.patched $(LIBBT)/build/libbluetooth.so \
    files/prop/proplib.c files/prop/proplib.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(M2_CPPFLAGS) -o $(@:$(CURDIR)/%=%) \
	    $(BTDEVCTL_SRCS:%=$(SRC_DIR)/usr.sbin/btdevctl/%) \
	    files/prop/proplib.c $(LDFLAGS) $(LIBS) -lusbhid
	$(DIGEST) $@

$(BUILD_DIR)/bthcid: $(BUILD_DIR)/.patched $(LIBBT)/build/libbluetooth.so \
    files/prop/proplib.c files/prop/proplib.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(M2_CPPFLAGS) -o $(@:$(CURDIR)/%=%) \
	    $(BTHCID_SRCS:%=$(SRC_DIR)/usr.sbin/bthcid/%) \
	    files/prop/proplib.c $(LDFLAGS) $(LIBS) -levent
	$(DIGEST) $@

$(BUILD_DIR)/btpin: $(BUILD_DIR)/.patched $(LIBBT)/build/libbluetooth.so
	$(CC) $(CFLAGS) $(CPPFLAGS) $(M2_CPPFLAGS) -o $(@:$(CURDIR)/%=%) \
	    $(SRC_DIR)/usr.bin/btpin/btpin.c $(LDFLAGS) $(LIBS)
	$(DIGEST) $@

install: all
	rm -rf $(PROTO)
	mkdir -p $(PROTO)/usr/bin $(PROTO)/usr/sbin \
	    $(PROTO)/usr/share/man/man1 $(PROTO)/usr/share/man/man8
	cp $(BUILD_DIR)/btattach $(BUILD_DIR)/btconfig $(BUILD_DIR)/btdevctl \
	    $(BUILD_DIR)/bthcid $(PROTO)/usr/sbin/
	cp $(BUILD_DIR)/btpin $(PROTO)/usr/bin/
	cp $(SRC_DIR)/usr.sbin/btattach/btattach.8 \
	    $(SRC_DIR)/usr.sbin/btconfig/btconfig.8 \
	    $(SRC_DIR)/usr.sbin/btdevctl/btdevctl.8 \
	    $(SRC_DIR)/usr.sbin/bthcid/bthcid.8 $(PROTO)/usr/share/man/man8/
	cp $(SRC_DIR)/usr.bin/btpin/btpin.1 $(PROTO)/usr/share/man/man1/
	mkdir -p $(PROTO)/lib/svc/manifest/system $(PROTO)/lib/svc/method
	cp files/bluetooth.xml $(PROTO)/lib/svc/manifest/system/
	cp files/svc-bluetooth $(PROTO)/lib/svc/method/
	cp files/bt-firmware-fetch $(PROTO)/usr/sbin/
	cp files/bt-firmware-fetch.8 $(PROTO)/usr/share/man/man8/
	cp $(COMPONENT_LICENSE_FILE) $(PROTO)/

# The IPS package (bluetooth-utils.p5m): system/bluetooth in our publisher,
# the version of ../libbluetooth (library/bluetooth of the same build).
#   .1: first package (NetBSD 6aa8362a)
PKG_BRANCH=	2026.0.0.1
PKG_VERSION=	$(COMPONENT_VERSION),5.11-$(PKG_BRANCH)
REPO?=		$(HOME)/oi-local-repo
# the publish gate (tools/oi-manifest-gate.sh of the OpenIndiana repo):
# new version, no build host paths or names
GATE?=		$(HOME)/src/oi-userland/tools/oi-manifest-gate

manifest: install
	/usr/sbin/svccfg validate files/bluetooth.xml
	/usr/bin/pkgmogrify -D PKG_VERSION=$(PKG_VERSION) \
	    -D MACH=$(MACH) -D NBSD_SHORT=$(NBSD_SHORT) \
	    -D COMPONENT_VERSION=$(COMPONENT_VERSION) \
	    -D COMPONENT_LICENSE="$(COMPONENT_LICENSE)" \
	    $(COMPONENT_NAME).p5m > $(BUILD_DIR)/manifest
	/usr/bin/pkglint $(BUILD_DIR)/manifest

publish: manifest
	$(GATE) $(REPO) $(BUILD_DIR)/manifest $(PROTO)
	/usr/bin/pkgsend -s $(REPO) publish -d $(PROTO) \
	    --fmri-in-manifest $(BUILD_DIR)/manifest

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all install manifest publish clean
