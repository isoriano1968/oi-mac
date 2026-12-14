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


#
# The site settings of the OI Macs (all in Germany): bwfm's driver.conf
# with country="DE", delivered over driver/network/bwfm's
# /kernel/drv/bwfm.conf (overlay; illumos reads driver.conf only from
# /kernel/drv).  files/bwfm.conf is ports/bwfm/files/bwfm.conf with the
# country lines set: take each change of that file over.
#
include ../../../make-rules/shared-macros.mk

COMPONENT_NAME=		oi-mac-wifi-de
COMPONENT_VERSION=	1.0
COMPONENT_REVISION=	0
COMPONENT_SUMMARY=	Site settings of the OI Macs: Wi-Fi regulatory country DE
COMPONENT_FMRI=		system/site/oi-mac-wifi-de
COMPONENT_CLASSIFICATION=	System/Administration and Configuration
COMPONENT_LICENSE=	CDDL
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

include $(WS_MAKE_RULES)/prep-download.mk
include $(WS_MAKE_RULES)/justmake.mk
include $(WS_MAKE_RULES)/ips.mk

PATH=$(PATH.gnu)

download::

$(BUILD_DIR)/.prep: Makefile
	$(MKDIR) -p "$(@D)"
	$(TOUCH) $@

prep::	$(BUILD_DIR)/.prep

clean::
	$(RM) -r $(BUILD_DIR)

clobber:: clean

build:: $(BUILD_DIR)/.prep

install: $(BUILD_DIR)/.installed

$(BUILD_DIR)/.installed: $(BUILD_DIR)/.prep $(wildcard files/*)
	$(MKDIR) -p $(PROTO_DIR)/kernel/drv
	$(CP) files/bwfm.conf $(PROTO_DIR)/kernel/drv/
	$(TOUCH) $@

test: $(NO_TESTS)

REQUIRED_PACKAGES += driver/network/bwfm
