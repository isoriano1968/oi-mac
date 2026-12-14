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

# bluetooth: a Bluetooth stack for illumos, NetBSD's netbt protocol core
# (HCI, L2CAP, SCO; RFCOMM later) with an illumos attachment.  Plan and
# milestones: the Bluetooth DESIGN.md (M1 the MacBook Pro 16,1's
# internal BCM4364 on the PCH LPSS UART, M2 pairing + HID + GNOME, M3
# 3 Mbaud/firmware/USB dongles, M4 A2DP, M5 LE).  Package: driver/bluetooth
# (bluetooth.p5m, gmake publish); the tools are system/bluetooth
# (../bluetooth-utils), the library library/bluetooth (../libbluetooth).
# The osnet side (asy with Intel LPSS, the bthid rules of /etc/dacf.conf)
# is patches 0033 and 0034 of ../../packages/system/osnet-common/patches,
# in the osnet overlay (packages/system/osnet-apple).
#
# Built here:
#   socketmod/bluetooth  the core + AF_BLUETOOTH sockets: NetBSD's
#                        hci_socket.c unmodified over a NetBSD socket
#                        shim (src/bt_socket.[ch]) and sockfs' downcalls
#                        (src/bt_sock.c); src/bt_compat.[ch] the NetBSD
#                        kernel interfaces (mbuf, callout, softint, kauth)
#   strmod/bth4          the H4 UART transport (src/bth4.[ch]): pushed on
#                        the controller's tty by btattach, pass-through
#                        until BTH4_ATTACH, ACPI power (BTH4_POWER)
#   drv/bthub            the parent of attached remote devices, /devices/pseudo/bthub@0:bthub
#                        (src/bthub.c, BTHUB_ATTACH from btdevctl)
#   drv/bthid            a HID device (src/bthid.c): the L2CAP HID
#                        channels as NetBSD's bthidev, the upper side of
#                        USB hid(4D) for usbkbm/usbms and DACF
#   files/bt_core_test.c the core + a raw HCI socket against a simulated
#                        controller (gmake check)
#   files/bt-test-be.sh  a one-time test BE with the kit (gmake kit; with
#                        ../asy-lpss, ../usbms-hwheel, ../libbluetooth,
#                        ../bluetooth-utils)
#   files/bt-m1-test.sh  the M1 test in that BE: unit up, inquiry
#   files/bt-m2-test.sh  the M2 steps: SDP, pairing, HID dump, attach
# State: M1 and M2 run on the MacBook Pro 16,1 (BCM4364B3 at 3 Mbaud,
# Magic Keyboard paired, attached at boot by svc:/system/bluetooth, media
# keys through usbkbm's Apple fn layer).
#
# Pristine source: NetBSD src at $(NBSD_COMMIT) (GitHub mirror), each file
# checked by sha256.  Licence BSD-3-Clause (Iain Hibbert, Itronix).
#
# Run on OpenIndiana with GNU make:
#   gmake            the modules ./build/{bluetooth,bth4,bthub,bthid}
#   gmake unpack     fetch and check the pristine files
#   gmake check      the userland test of the protocol core, and every
#                    undefined symbol of the modules in the kernel
#   gmake kit        ./build/bluetooth-test.tar.gz for bt-test-be.sh
#   gmake manifest   ./build/proto and ./build/manifest (pkglint)
#   gmake publish    driver/bluetooth into REPO (after the gate)
#   gmake clean      remove ./build

COMPONENT_NAME=		bluetooth
COMPONENT_LICENSE=	BSD-2-Clause AND BSD-3-Clause AND CDDL-1.0
# the port's version, as ../libbluetooth and ../bluetooth-utils
COMPONENT_VERSION=	0.1
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

NBSD_COMMIT=		6aa8362ab2ebb8f375a024cce393b991e9ecde26
NBSD_SHORT=		6aa8362a
NBSD_URL=		https://raw.githubusercontent.com/NetBSD/src/$(NBSD_COMMIT)
# path:sha256 of each pristine file
NBSD_FILES=	\
  sys/netbt/bluetooth.h:f1050c82b52010c6977b239ed3ac5a4927daf11436cf67206ed30d6bc26e92f4 \
  sys/netbt/hci.h:bc47865c76062a1573898a4e735b66f6924bb8287da461be0a03357489d25fd8 \
  sys/netbt/l2cap.h:53fc489c983ab8b764a02847f1b29e4aa6f591b17dc0df1c8ac0e3418ae472c6 \
  sys/netbt/rfcomm.h:74643a64346e84e64e87dfe512566f99744f490d018b1d7661a38d33054a58b1 \
  sys/netbt/sco.h:9f84f364a28deae8d068eee384949a84edf300127eab398cd27ce3d720462bc1 \
  sys/netbt/hci_event.c:6e3d1e2d6329f24192a071808d328fae0edd9f54cf57de96c0532b5d59e1e959 \
  sys/netbt/hci_link.c:d822f80dfda40ba87042d85ea81fd8ea85fd32d4118f3692fb96f930fa12fd87 \
  sys/netbt/hci_misc.c:15b8ead44f60328d0deaa32f15338cee4d177c2ecdcc6e2a56c21eb29b5edcb6 \
  sys/netbt/hci_unit.c:3d44eb7e7d162c5981d4acd9f77490e2ba3eb9ed4c09b4e51ce0d23b3044e6de \
  sys/netbt/hci_ioctl.c:687fdb984f33df06dc294a85ccb44c5a6a2f842ad3a288139c2595cde1196693 \
  sys/netbt/hci_socket.c:7af7992c48cbc1363b9f3db5443ef213d340550bab1b4b6abfa99baac3bb44f5 \
  sys/netbt/l2cap_lower.c:65418fbfdab129c26b37cd3e9f245c1e471c509bcde187b4703d2124beee8718 \
  sys/netbt/l2cap_misc.c:6823d6b40b221af6b30fcf5a71b9373a1edfdcada36b8adb305455be00f5560d \
  sys/netbt/l2cap_signal.c:ae2b2381e5f235974dd6d758f450476353eda3edcf4cd0d4b6a31f57ea35fd28 \
  sys/netbt/l2cap_upper.c:716e75cf4abe2404c89b934d4f8599beecdfde57e65b2566cc259c3f9d6301b3 \
  sys/netbt/l2cap_socket.c:6ee3822646015c70b1d4cd4a81b906ca94f5cbd5c8c79cf30cc2076ab8942e8f \
  sys/netbt/sco_upper.c:afb4dab137f125f7fa952836ce3d812fbdd0d2ee9438b0b2084cb3727bef9387 \
  sys/netbt/bt_proto.c:89e414a165a8fd40857571af9a6af16b23d2537da9f013d0a8602eccd93f43be \
  sys/dev/usb/ubt.c:69aa910ca647c24ee164b21362f653e5bcd8d91d912493619d7c29126ce93faa \
  sys/dev/bluetooth/btuart.c:095493b42a24780fd3d2662f94b380146df7a63995edc9095c3b679648db6b00

# the protocol core compiled into socketmod/bluetooth and into the test; the
# *_socket.c, bt_proto.c, ubt.c and btuart.c are the reference for the
# illumos glue (sockbt, ubt, bth4), not compiled
CORE_SRCS=	hci_event.c hci_ioctl.c hci_link.c hci_misc.c hci_socket.c \
		hci_unit.c \
		l2cap_lower.c l2cap_misc.c l2cap_signal.c l2cap_socket.c \
		l2cap_upper.c sco_upper.c

# kernel headers: the pristine illumos-gate of the osnet build the module
# is made for (hipster osnet 23520)
GATE_COMMIT=		86a9cb68d293e6bd09ccd6d2a4317936f4b7ac91
GATE_SRC=		illumos-gate-$(GATE_COMMIT)
GATE_ARCHIVE=		$(GATE_SRC).tar.gz
GATE_ARCHIVE_HASH=	\
	sha256:df3d329bb27d0af7714cbfd63d113b636bf7716591254b86b81852a6891e0be6
GATE_ARCHIVE_URL=	\
	https://github.com/illumos/illumos-gate/archive/$(GATE_COMMIT).tar.gz
OSNET_VERSION=		0.5.11-2026.0.0.23520
MACH:=			$(shell /usr/bin/uname -p)

ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives
NBSD_DIR=		$(ARCHIVE_DIR)/netbsd-src-$(NBSD_SHORT)
BUILD_DIR=		$(CURDIR)/build
SRC_DIR=		$(BUILD_DIR)/netbsd-src
SRC=			$(CURDIR)/src

HDR_DIR=		$(BUILD_DIR)/$(GATE_SRC)/usr/src/uts

CC=			/usr/gcc/14/bin/gcc
LD=			/usr/bin/ld
CTFCONVERT=		/opt/onbld/bin/i386/ctfconvert
GTAR=			/usr/bin/gtar
GPATCH=			/usr/bin/gpatch
CURL=			/usr/bin/curl -fL --retry 3
DIGEST=			/usr/bin/digest -a sha256

all: $(BUILD_DIR)/bluetooth $(BUILD_DIR)/bth4 $(BUILD_DIR)/bthub \
    $(BUILD_DIR)/bthid

$(NBSD_DIR)/.fetched-bluetooth:
	mkdir -p $(NBSD_DIR)
	for e in $(NBSD_FILES); do \
		p=$${e%%:*}; f=$(NBSD_DIR)/`basename $$p`; \
		test -f $$f || { $(CURL) -o $$f.part $(NBSD_URL)/$$p && \
		    mv $$f.part $$f; } || exit 1; \
	done
	touch $@

$(BUILD_DIR)/.unpacked: $(NBSD_DIR)/.fetched-bluetooth
	for e in $(NBSD_FILES); do \
		p=$${e%%:*}; h=$${e##*:}; f=$(NBSD_DIR)/`basename $$p`; \
		test "`$(DIGEST) $$f`" = "$$h" || \
		    { echo "$$f: wrong sha256" >&2; exit 1; }; \
	done
	rm -rf $(SRC_DIR)
	for e in $(NBSD_FILES); do \
		p=$${e%%:*}; mkdir -p $(SRC_DIR)/`dirname $$p`; \
		cp $(NBSD_DIR)/`basename $$p` $(SRC_DIR)/$$p; \
	done
	touch $@

unpack: $(BUILD_DIR)/.unpacked

$(BUILD_DIR)/.patched: $(BUILD_DIR)/.unpacked $(wildcard patches/*.patch)
	for p in $(wildcard patches/*.patch); do \
		echo "== $$p"; \
		$(GPATCH) -d $(SRC_DIR) -p1 -N --no-backup-if-mismatch < $$p || \
		    exit 1; \
	done
	touch $@

$(ARCHIVE_DIR)/$(GATE_ARCHIVE):
	mkdir -p $(ARCHIVE_DIR)
	$(CURL) -o $@.part $(GATE_ARCHIVE_URL)
	mv $@.part $@

$(BUILD_DIR)/.headers: $(ARCHIVE_DIR)/$(GATE_ARCHIVE)
	test "sha256:`$(DIGEST) $<`" = "$(GATE_ARCHIVE_HASH)" || \
	    { echo "$<: wrong sha256" >&2; exit 1; }
	mkdir -p $(BUILD_DIR)
	rm -rf $(BUILD_DIR)/$(GATE_SRC)
	$(GTAR) -xzf $< -C $(BUILD_DIR) --wildcards \
	    '$(GATE_SRC)/usr/src/uts/common/*.h' \
	    '$(GATE_SRC)/usr/src/uts/intel/*.h' \
	    '$(GATE_SRC)/usr/src/uts/i86pc/*.h'
	touch $@

# The kernel module socketmod/bluetooth: the core, bt_compat, the sockets.
# As ports/bwfm: the flags cw hands gcc for an amd64 kernel module.
KCFLAGS=	-m64 -Ui386 -U__i386 -O2 -std=gnu99
KCFLAGS+=	-ffile-prefix-map=$(HOME)=/build
KCFLAGS+=	-ffile-prefix-map=$(CURDIR)=/usr/src/ports/bluetooth
KCFLAGS+=	-Wa,--debug-prefix-map,$(HOME)=/build
KCFLAGS+=	-Wa,--debug-prefix-map,$(CURDIR)=/usr/src/ports/bluetooth
KCFLAGS+=	-mcmodel=kernel -mno-red-zone -ffreestanding -mno-mmx -mno-sse
KCFLAGS+=	-msave-args -fno-shrink-wrap
KCFLAGS+=	-mindirect-branch=thunk-extern -mindirect-branch-register
KCFLAGS+=	-fno-asynchronous-unwind-tables -fstack-protector-strong
KCFLAGS+=	-fno-inline-small-functions -fno-inline-functions-called-once
KCFLAGS+=	-fno-ipa-cp -fno-ipa-icf -fno-clone-functions
KCFLAGS+=	-fno-reorder-functions -fno-reorder-blocks-and-partition
KCFLAGS+=	-fno-aggressive-loop-optimizations
KCFLAGS+=	--param=max-inline-insns-single=450
KCFLAGS+=	-fno-builtin -fident -gdwarf-2
KCPPFLAGS=	-D_ASM_INLINES -D_KERNEL -D_SYSCALL32 -D_SYSCALL32_IMPL \
		-D_ELF64 -D_DDI_STRICT -Dsun -D__sun -D__SVR4 \
		-include $(SRC)/bt_compat.h -I$(SRC) -I$(SRC)/compat \
		-I$(SRC_DIR)/sys -nostdinc \
		-I$(HDR_DIR)/i86pc -I$(HDR_DIR)/intel -I$(HDR_DIR)/common
KCWARN=		-Wall -Werror -Wno-missing-braces -Wno-sign-compare \
		-Wno-unused-parameter -Wno-missing-field-initializers \
		-Wno-empty-body -Wno-parentheses -Wno-unused-variable \
		-Wno-unused-but-set-variable -Wno-address-of-packed-member
KOBJS=		$(CORE_SRCS:%.c=%.o) bt_compat.o bt_socket.o bt_sock.o bt_mod.o

$(BUILD_DIR)/kernel/%.o: $(SRC_DIR)/sys/netbt/%.c $(BUILD_DIR)/.patched \
    $(BUILD_DIR)/.headers $(SRC)/bt_compat.h $(SRC)/bt_socket.h
	@mkdir -p $(@D)
	@echo "kcc $(<F)"; $(CC) $(KCFLAGS) $(KCPPFLAGS) $(KCWARN) -c \
	    -o $(@:$(CURDIR)/%=%) $<

$(BUILD_DIR)/kernel/%.o: $(SRC)/%.c $(BUILD_DIR)/.patched \
    $(BUILD_DIR)/.headers $(SRC)/bt_compat.h $(SRC)/bt_socket.h
	@mkdir -p $(@D)
	@echo "kcc $(<F)"; $(CC) $(KCFLAGS) $(KCPPFLAGS) $(KCWARN) -c \
	    -o $(@:$(CURDIR)/%=%) $<

$(BUILD_DIR)/bluetooth: $(KOBJS:%=$(BUILD_DIR)/kernel/%)
	# relative -o: ld -r names its output in a FILE symbol (no build path)
	cd $(BUILD_DIR)/kernel && $(LD) -r -dy -N fs/sockfs -o ../$(@F).tmp $(KOBJS)
	$(CTFCONVERT) -l $(COMPONENT_NAME) -o $@.tmp $@.tmp
	mv $@.tmp $@
	$(DIGEST) $@

# strmod/bth4: the H4 UART transport, a client of socketmod/bluetooth
# (netbt's hci_attach_pcb, hci_input_*, mbufs) and of misc/acpica (power).
$(BUILD_DIR)/bth4: $(BUILD_DIR)/kernel/bth4.o
	cd $(BUILD_DIR)/kernel && $(LD) -r -dy -N socketmod/bluetooth \
	    -N misc/acpica -o ../$(@F).tmp bth4.o
	$(CTFCONVERT) -l $(COMPONENT_NAME) -o $@.tmp $@.tmp
	mv $@.tmp $@
	$(DIGEST) $@

$(BUILD_DIR)/kernel/bth4.o: $(SRC)/bth4.h

# drv/bthub: the parent of attached devices (no netbt in it)
$(BUILD_DIR)/bthub: $(BUILD_DIR)/kernel/bthub.o
	cd $(BUILD_DIR)/kernel && $(LD) -r -dy -o ../$(@F).tmp bthub.o
	$(CTFCONVERT) -l $(COMPONENT_NAME) -o $@.tmp $@.tmp
	mv $@.tmp $@
	$(DIGEST) $@

# drv/bthid: a HID device, a client of socketmod/bluetooth (L2CAP) and
# misc/hidparser; usbkbm/usbms push on it as on hid(4D)
$(BUILD_DIR)/bthid: $(BUILD_DIR)/kernel/bthid.o
	cd $(BUILD_DIR)/kernel && $(LD) -r -dy -N socketmod/bluetooth \
	    -N misc/hidparser -o ../$(@F).tmp bthid.o
	$(CTFCONVERT) -l $(COMPONENT_NAME) -o $@.tmp $@.tmp
	mv $@.tmp $@
	$(DIGEST) $@

$(BUILD_DIR)/kernel/bthid.o: $(SRC)/bthub_io.h

# bthub.c is plain illumos code: without bt_compat.h
$(BUILD_DIR)/kernel/bthub.o: $(SRC)/bthub.c $(SRC)/bthub_io.h \
    $(BUILD_DIR)/.patched $(BUILD_DIR)/.headers
	@mkdir -p $(@D)
	@echo "kcc $(<F)"; $(CC) $(KCFLAGS) \
	    $(filter-out -include $(SRC)/bt_compat.h -I$(SRC)/compat,$(KCPPFLAGS)) \
	    $(KCWARN) \
	    -c -o $(@:$(CURDIR)/%=%) $<

# Every symbol the modules leave undefined must be in the running kernel
# or in their -N dependencies.
KERNEL_ROOT?=
KERNEL_OBJS=	$(KERNEL_ROOT)/platform/i86pc/kernel/amd64/unix \
		$(KERNEL_ROOT)/kernel/amd64/genunix \
		$(KERNEL_ROOT)/kernel/fs/amd64/sockfs

kcheck: $(BUILD_DIR)/bluetooth $(BUILD_DIR)/bth4 $(BUILD_DIR)/bthub \
    $(BUILD_DIR)/bthid
	/usr/bin/nm -u -h $(BUILD_DIR)/bluetooth | awk '{print $$NF}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/undef.txt
	for k in $(KERNEL_OBJS); do /usr/bin/nm -h -g $$k; done | \
	    awk -F'|' '$$7 !~ /UNDEF/ {gsub(/ /,"",$$8); print $$8}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/kdefs.txt
	@missing=`LC_ALL=C comm -23 $(BUILD_DIR)/undef.txt $(BUILD_DIR)/kdefs.txt`; \
	if [ -n "$$missing" ]; then echo "undefined: $$missing"; exit 1; fi; \
	echo "kcheck: all `wc -l < $(BUILD_DIR)/undef.txt` undefined symbols \
	    of bluetooth are in unix, genunix or sockfs (-N fs/sockfs)"
	/usr/bin/nm -u -h $(BUILD_DIR)/bth4 | awk '{print $$NF}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/undef-bth4.txt
	for k in $(KERNEL_OBJS) $(KERNEL_ROOT)/kernel/misc/amd64/acpica \
	    $(BUILD_DIR)/bluetooth; do /usr/bin/nm -h -g $$k; done | \
	    awk -F'|' '$$7 !~ /UNDEF/ {gsub(/ /,"",$$8); print $$8}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/kdefs-bth4.txt
	@missing=`LC_ALL=C comm -23 $(BUILD_DIR)/undef-bth4.txt \
	    $(BUILD_DIR)/kdefs-bth4.txt`; \
	if [ -n "$$missing" ]; then echo "undefined: $$missing"; exit 1; fi; \
	echo "kcheck: all `wc -l < $(BUILD_DIR)/undef-bth4.txt` undefined \
	    symbols of bth4 are in unix, genunix, acpica or bluetooth"
	for m in bthub bthid; do \
		/usr/bin/nm -u -h $(BUILD_DIR)/$$m | awk '{print $$NF}' | \
		    LC_ALL=C sort -u > $(BUILD_DIR)/undef-$$m.txt; \
	done
	for k in $(KERNEL_OBJS) $(KERNEL_ROOT)/kernel/misc/amd64/hidparser \
	    $(BUILD_DIR)/bluetooth; do /usr/bin/nm -h -g $$k; done | \
	    awk -F'|' '$$7 !~ /UNDEF/ {gsub(/ /,"",$$8); print $$8}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/kdefs-hid.txt
	@for m in bthub bthid; do \
		missing=`LC_ALL=C comm -23 $(BUILD_DIR)/undef-$$m.txt \
		    $(BUILD_DIR)/kdefs-hid.txt`; \
		if [ -n "$$missing" ]; then echo "$$m undefined: $$missing"; \
		    exit 1; fi; \
		n=`wc -l < $(BUILD_DIR)/undef-$$m.txt`; \
		echo "kcheck: all $$n undefined symbols of $$m are in" \
		    "unix, genunix, hidparser or bluetooth"; \
	done

# Userland test: the core, unmodified, against a simulated controller.
# Headers: bt_compat.h first, then the NetBSD-only header stubs
# (src/compat), the userland stubs of kernel headers (files/test/compat),
# the netbt headers as <netbt/...>.
TEST_CFLAGS=	-m64 -O1 -g -std=gnu99 -DBT_USERTEST -D_KERNEL \
		-Wall -Werror -Wno-unused-function -Wno-sign-compare \
		-Wno-unused-variable -Wno-unused-but-set-variable \
		-Wno-address-of-packed-member
TEST_CPPFLAGS=	-include $(SRC)/bt_compat.h -I$(SRC) -I$(CURDIR)/files/test/compat \
		-I$(SRC)/compat -I$(SRC_DIR)/sys
TEST_OBJS=	$(CORE_SRCS:%.c=$(BUILD_DIR)/test/%.o) \
		$(BUILD_DIR)/test/bt_compat.o $(BUILD_DIR)/test/bt_socket.o \
		$(BUILD_DIR)/test/bt_core_test.o

# the pristine sources exist once unpacked and patched
$(CORE_SRCS:%=$(SRC_DIR)/sys/netbt/%): $(BUILD_DIR)/.patched
	@true

$(BUILD_DIR)/test/%.o: $(SRC_DIR)/sys/netbt/%.c $(BUILD_DIR)/.patched \
    $(SRC)/bt_compat.h $(SRC)/bt_socket.h
	@mkdir -p $(@D)
	@echo "cc $(<F)"; $(CC) $(TEST_CFLAGS) $(TEST_CPPFLAGS) -c -o $(@:$(CURDIR)/%=%) $<

$(BUILD_DIR)/test/%.o: $(SRC)/%.c $(SRC)/bt_compat.h \
    $(SRC)/bt_socket.h $(BUILD_DIR)/.patched
	@mkdir -p $(@D)
	@echo "cc $(<F)"; $(CC) $(TEST_CFLAGS) $(TEST_CPPFLAGS) -c -o $(@:$(CURDIR)/%=%) $<

$(BUILD_DIR)/test/bt_core_test.o: files/bt_core_test.c $(SRC)/bt_compat.h $(SRC)/bt_socket.h \
    $(BUILD_DIR)/.patched
	@mkdir -p $(@D)
	@echo "cc $(<F)"; $(CC) $(TEST_CFLAGS) $(TEST_CPPFLAGS) -c -o $(@:$(CURDIR)/%=%) $<

$(BUILD_DIR)/bt_core_test: $(TEST_OBJS)
	$(CC) -m64 -o $(@:$(CURDIR)/%=%) $(TEST_OBJS)

check: $(BUILD_DIR)/bt_core_test kcheck
	$(BUILD_DIR)/bt_core_test

# The test kit for files/bt-test-be.sh: these modules, asy from
# ../asy-lpss, usbms from ../usbms-hwheel, libbluetooth and the tools from ../libbluetooth and
# ../bluetooth-utils (gmake there first), the test script; SHA256SUMS.
KIT=		$(BUILD_DIR)/bluetooth-test
KIT_FILES=	bluetooth bth4 bthub bthub.conf bthid asy usbms sock2path libbluetooth.so.4 btattach \
		btconfig btdevctl bthcid btpin bt-m1-test.sh bt-m2-test.sh \
		bt-uart-probe bt-uart-inquiry bt-hid-dump bluetooth.xml \
		svc-bluetooth bt-firmware-fetch

$(BUILD_DIR)/bt-uart-probe: files/bt-uart-probe.c $(SRC)/bth4.h
	@mkdir -p $(@D)
	mkdir -p $(BUILD_DIR)/probe-include/netbt
	cp $(SRC)/bth4.h $(BUILD_DIR)/probe-include/netbt/
	$(CC) -m64 -O2 -Wall -Werror -D__EXTENSIONS__ \
	    -I$(BUILD_DIR)/probe-include -o $(@:$(CURDIR)/%=%) files/bt-uart-probe.c

$(BUILD_DIR)/bt-uart-inquiry: files/bt-uart-inquiry.c $(SRC)/bth4.h
	@mkdir -p $(@D)
	mkdir -p $(BUILD_DIR)/probe-include/netbt
	cp $(SRC)/bth4.h $(BUILD_DIR)/probe-include/netbt/
	$(CC) -m64 -O2 -Wall -Werror -D__EXTENSIONS__ \
	    -I$(BUILD_DIR)/probe-include -o $(@:$(CURDIR)/%=%) files/bt-uart-inquiry.c

# bt-hid-dump: L2CAP HID channels through sockets (../libbluetooth)
LIBBT=		$(CURDIR)/../libbluetooth
$(BUILD_DIR)/bt-hid-dump: files/bt-hid-dump.c $(LIBBT)/build/libbluetooth.so
	@mkdir -p $(@D)
	$(CC) -m64 -O2 -Wall -Werror -D__EXTENSIONS__ \
	    -I$(LIBBT)/files/compat -I$(LIBBT)/build/include \
	    -include sys/endian.h -o $(@:$(CURDIR)/%=%) files/bt-hid-dump.c \
	    -L$(LIBBT)/build -lbluetooth -lsocket -lnsl

kit: all check $(BUILD_DIR)/bt-uart-probe $(BUILD_DIR)/bt-uart-inquiry \
    $(BUILD_DIR)/bt-hid-dump
	rm -rf $(KIT)
	mkdir -p $(KIT)
	cp $(BUILD_DIR)/bt-uart-probe $(BUILD_DIR)/bt-uart-inquiry \
	    $(BUILD_DIR)/bt-hid-dump $(KIT)/
	cp $(BUILD_DIR)/bluetooth $(BUILD_DIR)/bth4 $(BUILD_DIR)/bthub \
	    $(BUILD_DIR)/bthid files/bthub.conf $(KIT)/
	cp ../asy-lpss/build/asy $(KIT)/asy
	cp ../usbms-hwheel/build/usbms $(KIT)/usbms
	cp files/sock2path.d-bluetooth $(KIT)/sock2path
	cp ../libbluetooth/build/libbluetooth.so.4 $(KIT)/
	cp ../bluetooth-utils/build/btattach ../bluetooth-utils/build/btconfig \
	    ../bluetooth-utils/build/btdevctl ../bluetooth-utils/build/bthcid \
	    ../bluetooth-utils/build/btpin $(KIT)/
	cp ../bluetooth-utils/files/bluetooth.xml \
	    ../bluetooth-utils/files/svc-bluetooth \
	    ../bluetooth-utils/files/bt-firmware-fetch $(KIT)/
	cp files/bt-m1-test.sh files/bt-m2-test.sh $(KIT)/
	cd $(KIT) && for f in $(KIT_FILES); do \
		echo "`$(DIGEST) $$f` $$f"; done > SHA256SUMS
	cp files/bt-test-be.sh $(BUILD_DIR)/
	cd $(BUILD_DIR) && /usr/bin/gtar -czf bluetooth-test.tar.gz \
	    bt-test-be.sh bluetooth-test
	cat $(KIT)/SHA256SUMS
	$(DIGEST) $(BUILD_DIR)/bluetooth-test.tar.gz

# The IPS package (bluetooth.p5m): driver/bluetooth in our publisher, tied
# to the osnet build of GATE_COMMIT (OSNET_VERSION): a new osnet line means
# GATE_COMMIT, its hash, OSNET_VERSION and a new PKG_BRANCH together.
#   .1: first package, osnet 23520 (NetBSD 6aa8362a)
PKG_BRANCH=	2026.0.0.1
PKG_VERSION=	$(COMPONENT_VERSION),5.11-$(PKG_BRANCH)
REPO?=		$(HOME)/oi-local-repo
# the publish gate (tools/oi-manifest-gate.sh of the OpenIndiana repo):
# new version, no build host paths or names
GATE?=		$(HOME)/src/oi-userland/tools/oi-manifest-gate
PROTO=		$(BUILD_DIR)/proto

manifest: all kcheck
	rm -rf $(PROTO)
	mkdir -p $(PROTO)
	cp $(BUILD_DIR)/bluetooth $(BUILD_DIR)/bth4 $(BUILD_DIR)/bthub \
	    $(BUILD_DIR)/bthid files/bthub.conf $(COMPONENT_LICENSE_FILE) \
	    $(PROTO)/
	cp files/sock2path.d-bluetooth $(PROTO)/sock2path
	/usr/bin/pkgmogrify -D PKG_VERSION=$(PKG_VERSION) \
	    -D MACH=$(MACH) -D ARCH64=amd64 \
	    -D OSNET_VERSION=$(OSNET_VERSION) -D GATE_COMMIT=$(GATE_COMMIT) \
	    -D NBSD_SHORT=$(NBSD_SHORT) \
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

.PHONY: all check kcheck kit manifest publish clean unpack
