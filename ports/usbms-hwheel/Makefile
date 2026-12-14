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

# usbms-hwheel: illumos' usbms (the HID mouse STREAMS module) with the
# horizontal wheel: AC Pan of the Consumer page as VUID wheel 1
# (../../packages/system/osnet-common/patches/0037, the osnet patch itself, applied
# from there).  For Bluetooth mice through bthid (the Magic Mouse 2 scrolls
# both ways) and every USB mouse with a tilt or second wheel.  Part of the
# Bluetooth port; it goes into osnet-apple with the next osnet round, until
# then the Bluetooth test kit carries the module.
#
# Pristine source: the illumos-gate commit of the target kernel (uname -v:
# illumos-86a9cb68d2-apple1).  Only usbms.c and the kernel header trees are
# extracted; built out of tree against those headers (-nostdinc) with the
# flags of uts/Makefile.uts + uts/intel/Makefile.intel, linked as
# uts/intel/usbms/Makefile (needs misc/usba and misc/hidparser).  Same
# method as ../asy-lpss.
#
#   gmake / gmake check / gmake clean     (GNU make, on OpenIndiana)

COMPONENT_NAME=		usbms-hwheel
GATE_COMMIT=		86a9cb68d293e6bd09ccd6d2a4317936f4b7ac91
COMPONENT_SRC=		illumos-gate-$(GATE_COMMIT)
COMPONENT_ARCHIVE=	$(COMPONENT_SRC).tar.gz
COMPONENT_ARCHIVE_HASH=	\
	sha256:df3d329bb27d0af7714cbfd63d113b636bf7716591254b86b81852a6891e0be6
COMPONENT_ARCHIVE_URL=	\
	https://github.com/illumos/illumos-gate/archive/$(GATE_COMMIT).tar.gz
COMPONENT_LICENSE=	CDDL-1.0
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives
BUILD_DIR=		$(CURDIR)/build
SRC_DIR=		$(BUILD_DIR)/$(COMPONENT_SRC)
DRV_DIR=		$(SRC_DIR)/usr/src/uts/common/io/usb/clients/usbms
PATCHES=	../../packages/system/osnet-common/patches/0037-usbms-horizontal-wheel-from-ac-pan.patch
MODULE=			usbms

CC=			/usr/gcc/10/bin/gcc
LD=			/usr/bin/ld
CTFCONVERT=		/opt/onbld/bin/i386/ctfconvert
GTAR=			/usr/bin/gtar
GPATCH=			/usr/bin/gpatch

OBJS=		usbms.o

# As ports/audiohd-apple (Makefile.master + uts/Makefile.uts + Makefile.intel).
CFLAGS=		-m64 -Ui386 -U__i386 -O2 -std=gnu99
CFLAGS+=	-ffile-prefix-map=$(HOME)=/build
CFLAGS+=	-ffile-prefix-map=$(CURDIR)=/usr/src/ports/$(COMPONENT_NAME)
CFLAGS+=	-Wa,--debug-prefix-map,$(HOME)=/build
CFLAGS+=	-Wa,--debug-prefix-map,$(CURDIR)=/usr/src/ports/$(COMPONENT_NAME)
CFLAGS+=	-mcmodel=kernel -mno-red-zone -ffreestanding -mno-mmx -mno-sse
CFLAGS+=	-msave-args -fno-shrink-wrap
CFLAGS+=	-mindirect-branch=thunk-extern -mindirect-branch-register
CFLAGS+=	-fno-asynchronous-unwind-tables -fstack-protector-strong
CFLAGS+=	-fno-inline-small-functions -fno-inline-functions-called-once
CFLAGS+=	-fno-ipa-cp -fno-ipa-icf -fno-clone-functions
CFLAGS+=	-fno-reorder-functions -fno-reorder-blocks-and-partition
CFLAGS+=	-fno-aggressive-loop-optimizations
CFLAGS+=	--param=max-inline-insns-single=450
CFLAGS+=	-fno-builtin -fident -gdwarf-2
CPPFLAGS=	-D_ASM_INLINES -D_KERNEL -D_SYSCALL32 -D_SYSCALL32_IMPL \
		-D_ELF64 -D_DDI_STRICT -Dsun -D__sun -D__SVR4
CPPFLAGS+=	-nostdinc -I$(SRC_DIR)/usr/src/uts/intel \
		-I$(SRC_DIR)/usr/src/uts/common
# CERRWARN of uts/Makefile.uts (release)
CWARN=		-Wall -Werror -Winline -Wno-missing-braces -Wno-sign-compare \
		-Wno-unused-parameter -Wno-missing-field-initializers \
		-Wno-unused -Wno-empty-body -Wno-maybe-uninitialized \
		-Wno-switch -Wno-parentheses

all: $(BUILD_DIR)/$(MODULE)

$(ARCHIVE_DIR)/$(COMPONENT_ARCHIVE):
	mkdir -p $(ARCHIVE_DIR)
	/usr/bin/curl -fL -o $@.part $(COMPONENT_ARCHIVE_URL)
	mv $@.part $@

$(BUILD_DIR)/.unpacked: $(ARCHIVE_DIR)/$(COMPONENT_ARCHIVE)
	test "sha256:`/usr/bin/digest -a sha256 $<`" = \
	    "$(COMPONENT_ARCHIVE_HASH)" || \
	    { echo "$<: wrong sha256" >&2; exit 1; }
	rm -rf $(SRC_DIR)
	mkdir -p $(BUILD_DIR)
	$(GTAR) -xzf $< -C $(BUILD_DIR) --wildcards \
	    '$(COMPONENT_SRC)/usr/src/uts/common/*.h' \
	    '$(COMPONENT_SRC)/usr/src/uts/intel/*.h' \
	    $(COMPONENT_SRC)/usr/src/uts/common/io/usb/clients/usbms/usbms.c
	touch $@

$(BUILD_DIR)/.patched: $(BUILD_DIR)/.unpacked $(PATCHES)
	for p in $(PATCHES); do \
		echo "== $$p"; \
		$(GPATCH) -d $(SRC_DIR) -p1 -N --no-backup-if-mismatch < $$p || exit 1; \
	done
	touch $@

$(BUILD_DIR)/%.o: $(BUILD_DIR)/.patched
	$(CC) $(CFLAGS) $(CPPFLAGS) $(CWARN) -c -o $@ $(DRV_DIR)/$*.c

$(BUILD_DIR)/$(MODULE): $(OBJS:%=$(BUILD_DIR)/%)
	# relative -o: ld -r names its output in a FILE symbol (no build path)
	cd $(@D) && $(LD) -r -dy -N misc/usba -N misc/hidparser \
	    -o $(@F).tmp $(OBJS:%=$(BUILD_DIR)/%)
	$(CTFCONVERT) -l $(COMPONENT_NAME) -o $@.tmp $@.tmp
	mv $@.tmp $@
	/usr/bin/digest -a sha256 $@

# Every symbol the module leaves undefined must be defined by the kernel.
KERNEL_ROOT?=
KERNEL_OBJS=	$(KERNEL_ROOT)/platform/i86pc/kernel/amd64/unix \
		$(KERNEL_ROOT)/kernel/amd64/genunix \
		$(KERNEL_ROOT)/kernel/misc/amd64/usba \
		$(KERNEL_ROOT)/kernel/misc/amd64/hidparser
check: $(BUILD_DIR)/$(MODULE)
	/usr/bin/nm -u -h $(BUILD_DIR)/$(MODULE) | awk '{print $$NF}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/undef.txt
	for k in $(KERNEL_OBJS); do /usr/bin/nm -h -g $$k; done | \
	    awk -F'|' '$$7 !~ /UNDEF/ {gsub(/ /,"",$$8); print $$8}' | \
	    LC_ALL=C sort -u > $(BUILD_DIR)/kdefs.txt
	@missing=`LC_ALL=C comm -23 $(BUILD_DIR)/undef.txt $(BUILD_DIR)/kdefs.txt`; \
	if [ -n "$$missing" ]; then echo "undefined: $$missing"; exit 1; fi; \
	echo "check: all `wc -l < $(BUILD_DIR)/undef.txt` undefined symbols \
	    of $(MODULE) are in the kernel"

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all check clean
