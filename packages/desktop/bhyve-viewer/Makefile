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

BUILD_BITS=		64
BUILD_STYLE=		meson
include ../../../make-rules/shared-macros.mk

COMPONENT_NAME=		bhyve-viewer
COMPONENT_VERSION=	0.1.3
COMPONENT_SUMMARY=	Local display of bhyve virtio-gpu virtual machines
COMPONENT_DESCRIPTION=	bhyve-viewer shows the scanouts of a bhyve \
			virtio-gpu device (display=unix:) in GTK windows, \
			dma-bufs of the host GPU without a copy, and sends \
			keyboard and mouse input back to the VM.
COMPONENT_PROJECT_URL=	https://github.com/isoriano1968/bhyve-viewer
COMPONENT_SRC=		$(COMPONENT_NAME)-$(COMPONENT_VERSION)
COMPONENT_ARCHIVE=	$(COMPONENT_SRC).tar.gz
# git archive --prefix=bhyve-viewer-0.1.3/ v0.1.3 (the release tarball)
COMPONENT_ARCHIVE_URL=	$(COMPONENT_PROJECT_URL)/releases/download/v$(COMPONENT_VERSION)/$(COMPONENT_ARCHIVE)
COMPONENT_ARCHIVE_HASH=	sha256:edab044464e776f81605d92d4fc05e40d2128ab030764e96866baed726915455
COMPONENT_FMRI=		desktop/bhyve-viewer
COMPONENT_CLASSIFICATION=	Applications/System Utilities
COMPONENT_LICENSE=	BSD-2-Clause
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

# Needs a running VM with a virtio-gpu display socket.
TEST_TARGET=	$(NO_TESTS)

include $(WS_MAKE_RULES)/common.mk

REQUIRED_PACKAGES +=	library/desktop/gtk4
REQUIRED_PACKAGES +=	library/glib2
REQUIRED_PACKAGES +=	system/library
REQUIRED_PACKAGES +=	x11/library/libepoxy
REQUIRED_PACKAGES +=	x11/library/libx11
