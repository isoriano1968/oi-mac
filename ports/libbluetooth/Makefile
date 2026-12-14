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

# libbluetooth: NetBSD's Bluetooth library (bt_ntoa/bt_aton, the
# /etc/bluetooth/hosts database, bt_dev*: HCI sockets, device enumeration,
# requests, inquiry), the SDP client (sdp_*, <sdp.h>) and the Bluetooth
# headers: <bluetooth.h>, <netbt/*.h>
# (the socket interface of socketmod/bluetooth) and <netbt/bth4.h> (the
# bth4 STREAMS module, from ports/bluetooth), <netbt/bt_uuid.h> (NetBSD's
# DCE uuid_t for <sdp.h>).  Part of the Bluetooth port (ports/bluetooth).
#
# Pristine source: NetBSD src at $(NBSD_COMMIT), each file by sha256 (the
# commit of ports/bluetooth); patches/: 0001 the netbt header for illumos
# (the same as ports/bluetooth/patches/0001), 0002 the library.
# files/compat: build-time <sys/cdefs.h> and <sys/endian.h> (not installed).
#
#   gmake / gmake install (into ./build/proto) / gmake manifest (pkglint)
#   gmake publish / gmake clean   (GNU make, on OpenIndiana)

COMPONENT_NAME=		libbluetooth
COMPONENT_VERSION=	0.1
COMPONENT_LICENSE=	BSD-2-Clause AND BSD-3-Clause
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

NBSD_COMMIT=		6aa8362ab2ebb8f375a024cce393b991e9ecde26
NBSD_SHORT=		6aa8362a
NBSD_URL=		https://raw.githubusercontent.com/NetBSD/src/$(NBSD_COMMIT)
NBSD_FILES=	\
  sys/netbt/bluetooth.h:f1050c82b52010c6977b239ed3ac5a4927daf11436cf67206ed30d6bc26e92f4 \
  sys/netbt/hci.h:bc47865c76062a1573898a4e735b66f6924bb8287da461be0a03357489d25fd8 \
  sys/netbt/l2cap.h:53fc489c983ab8b764a02847f1b29e4aa6f591b17dc0df1c8ac0e3418ae472c6 \
  sys/netbt/rfcomm.h:74643a64346e84e64e87dfe512566f99744f490d018b1d7661a38d33054a58b1 \
  sys/netbt/sco.h:9f84f364a28deae8d068eee384949a84edf300127eab398cd27ce3d720462bc1 \
  lib/libbluetooth/bluetooth.c:a4954afb8fca63354bdfcb0616fef399d802506d92eae4c57acd6e6eb480fac9 \
  lib/libbluetooth/bt_dev.c:664be87324bd9e72d38f6b5c37c22292f7edeba725aa70e0f31717f33e1b7589 \
  lib/libbluetooth/bluetooth.h:de16bbbdcdfa42c41ae7fcdcc939e82f3c8288a5f7edd4dcfb91c063dc360d9c \
  lib/libbluetooth/bluetooth.3:0c8624db2fbefe0e61cce4a654ae57437a40c195b66ef858889a1376d4d11699 \
  lib/libbluetooth/bt_dev.3:163fc54bb46c35f81772f42232d6e3f7548620c04f25d5642b90f75d6215cb5f \
  lib/libbluetooth/sdp.h:1eb3be3c44f079fa250c2d2cf36abebf33668b3ab93642f1a00b9b8737206cf3 \
  lib/libbluetooth/sdp-int.h:05cc4a1bcaf1f41f92629437a7d2105a704fdde41f5399971d4037ef7e62ac5d \
  lib/libbluetooth/sdp_data.c:557f56fe30abbaed4f34022c08d31a77beb6ed2d635bb212e54e94072e7f679e \
  lib/libbluetooth/sdp_get.c:a26180997697684bf225b3f823912733679646455aa3dbf047d68015c7e7a0a3 \
  lib/libbluetooth/sdp_match.c:45c5436226a7857b49d0ac4aadcf718286f42b96219b5bf3f879b04e04c285ff \
  lib/libbluetooth/sdp_put.c:6ad5d6f0de8b7dfd763aa77710f903248f6084c5ab37a12b39c65c44fa45c628 \
  lib/libbluetooth/sdp_record.c:0022c77efe322187eff330bab681363c06a93a525d6a86733b59d5735ddd416f \
  lib/libbluetooth/sdp_set.c:b0f8160a42b11f4b08f7ce8f77e042eeab073627a5a09849ffe397bd258942d5 \
  lib/libbluetooth/sdp_uuid.c:3b40b96cfb56cf829857cfede716a0a66f1231ffcaa48e24f9a50ef7f830b6ba \
  lib/libbluetooth/sdp_service.c:11effb0c2cbcb0b796dac4afcda6e0c78da256b5c0b8c1d77883570e3782e6d6 \
  lib/libbluetooth/sdp_session.c:6955fdea617b00159ca2e04f40ce3ad77197500a6874617e526ff042adcb1794 \
  lib/libbluetooth/sdp.3:a59283d780c20adad569c601b507fae24475a1951f181c6815beccfdbfc93e52 \
  lib/libbluetooth/sdp_data.3:cf57c40589b90588716f50fa642308c06250e5fd0159064dcbe14239e659b9a4

# NetBSD's lib/libbluetooth/shlib_version
LIB_MAJOR=		4
LIB=			libbluetooth.so.$(LIB_MAJOR)

ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives
NBSD_DIR=		$(ARCHIVE_DIR)/netbsd-src-$(NBSD_SHORT)
BUILD_DIR=		$(CURDIR)/build
SRC_DIR=		$(BUILD_DIR)/netbsd-src
PROTO=			$(BUILD_DIR)/proto
LIBDIR64=		usr/lib/amd64
MACH:=			$(shell /usr/bin/uname -p)
BTH4_H=			$(CURDIR)/../bluetooth/src/bth4.h $(CURDIR)/../bluetooth/src/bthub_io.h

CC=			/usr/gcc/14/bin/gcc
GPATCH=			/usr/bin/gpatch
CURL=			/usr/bin/curl -fL --retry 3
DIGEST=			/usr/bin/digest -a sha256

CFLAGS=		-m64 -O2 -fPIC -Wall -Werror
# sdp_data_print() prints empty formats on purpose (NetBSD: -Wno-format-zero-length)
CFLAGS+=	-Wno-format-zero-length
CFLAGS+=	-ffile-prefix-map=$(HOME)=/build
CFLAGS+=	-ffile-prefix-map=$(CURDIR)=/usr/src/ports/$(COMPONENT_NAME)
CPPFLAGS=	-D_XOPEN_SOURCE=600 -D__EXTENSIONS__ \
		-I$(CURDIR)/files/compat -I$(BUILD_DIR)/include \
		-include sys/endian.h
LDFLAGS=	-m64 -shared -h $(LIB) -Wl,-z,defs -Wl,-z,text
LIBS=		-lsocket -lnsl -lc

OBJS=		bluetooth.o bt_dev.o sdp_data.o sdp_get.o sdp_match.o \
		sdp_put.o sdp_record.o sdp_set.o sdp_uuid.o sdp_service.o \
		sdp_session.o

all: $(BUILD_DIR)/$(LIB)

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

# the installed headers, also what the library is built against
$(BUILD_DIR)/.headers: $(BUILD_DIR)/.patched $(BTH4_H) files/bt_uuid.h
	rm -rf $(BUILD_DIR)/include
	mkdir -p $(BUILD_DIR)/include/netbt
	cp $(SRC_DIR)/sys/netbt/*.h $(BTH4_H) files/bt_uuid.h \
	    $(BUILD_DIR)/include/netbt/
	cp $(SRC_DIR)/lib/libbluetooth/bluetooth.h \
	    $(SRC_DIR)/lib/libbluetooth/sdp.h $(BUILD_DIR)/include/
	touch $@

$(BUILD_DIR)/%.o: $(BUILD_DIR)/.headers
	$(CC) $(CFLAGS) $(CPPFLAGS) -I$(SRC_DIR)/lib/libbluetooth -c -o $@ \
	    $(SRC_DIR)/lib/libbluetooth/$*.c

# relative output: ld keeps the output name in a STT_FILE symbol
$(BUILD_DIR)/$(LIB): $(OBJS:%=$(BUILD_DIR)/%)
	$(CC) $(LDFLAGS) -o $(@:$(CURDIR)/%=%) $(OBJS:%=$(BUILD_DIR)/%) $(LIBS)
	ln -sf $(LIB) $(BUILD_DIR)/libbluetooth.so
	$(DIGEST) $@

# <bluetooth.h> and <sdp.h> go to /usr/include/libbluetooth (libbluetooth.pc
# adds it): /usr/include/sdp.h is the Session Description Protocol header of
# system/header, and a plain <bluetooth.h> (or Linux's <bluetooth/...>)
# would turn on the BSD or BlueZ socket code of software that probes for it
# (CPython's socket module), which does not build against this stack.
# <netbt/*.h> keep their NetBSD place.
install: all
	rm -rf $(PROTO)
	mkdir -p $(PROTO)/$(LIBDIR64)/pkgconfig \
	    $(PROTO)/usr/include/libbluetooth $(PROTO)/usr/include/netbt \
	    $(PROTO)/usr/share/man/man3bluetooth
	cp $(BUILD_DIR)/$(LIB) $(PROTO)/$(LIBDIR64)/
	ln -s $(LIB) $(PROTO)/$(LIBDIR64)/libbluetooth.so
	sed 's/@VERSION@/$(COMPONENT_VERSION)/' files/libbluetooth.pc.in \
	    > $(PROTO)/$(LIBDIR64)/pkgconfig/libbluetooth.pc
	cp $(BUILD_DIR)/include/bluetooth.h $(BUILD_DIR)/include/sdp.h \
	    $(PROTO)/usr/include/libbluetooth/
	cp $(BUILD_DIR)/include/netbt/*.h $(PROTO)/usr/include/netbt/
	cp $(SRC_DIR)/lib/libbluetooth/bluetooth.3 \
	    $(PROTO)/usr/share/man/man3bluetooth/bluetooth.3bluetooth
	cp $(SRC_DIR)/lib/libbluetooth/bt_dev.3 \
	    $(PROTO)/usr/share/man/man3bluetooth/bt_dev.3bluetooth
	cp $(SRC_DIR)/lib/libbluetooth/sdp.3 \
	    $(PROTO)/usr/share/man/man3bluetooth/sdp.3bluetooth
	cp $(SRC_DIR)/lib/libbluetooth/sdp_data.3 \
	    $(PROTO)/usr/share/man/man3bluetooth/sdp_data.3bluetooth
	cp $(COMPONENT_LICENSE_FILE) $(PROTO)/

# The IPS package (libbluetooth.p5m): library/bluetooth in our publisher.
# The version is the port's (NetBSD's library has none); every rebuild
# that is published gets a new PKG_BRANCH revision.
#   .1: first package (NetBSD 6aa8362a)
PKG_BRANCH=	2026.0.0.1
PKG_VERSION=	$(COMPONENT_VERSION),5.11-$(PKG_BRANCH)
REPO?=		$(HOME)/oi-local-repo
# the publish gate (tools/oi-manifest-gate.sh of the OpenIndiana repo):
# new version, no build host paths or names
GATE?=		$(HOME)/src/oi-userland/tools/oi-manifest-gate

manifest: install
	/usr/bin/pkgmogrify -D PKG_VERSION=$(PKG_VERSION) \
	    -D MACH=$(MACH) -D ARCH64=amd64 -D NBSD_SHORT=$(NBSD_SHORT) \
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
