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

# zones-brand-bhyve: OpenIndiana's system/zones/brand/bhyve (the bhyve
# branded zone, from OpenIndiana/pkg5 src/brand/bhyve) at the pkg5 commit
# OpenIndiana built it from (0.5.11-2026.0.0.5641, pkg5 2d3c6f8e), plus
# patches/:
#
#   0001  a zone whose bhyve has a virtio-gpu 3D device (virglrenderer)
#         gets the host's /var/run/opengl read-only (the OpenGL vendor links
#         of ogl-select, which /usr/lib/GL points to) and a tmpfs for the
#         renderer's shared memory (XDG_RUNTIME_DIR), from a new boot
#         callback.  Without it bhyve exits -6 in the zone: libEGL.so.1
#         not found.
#
# The version is OpenIndiana's with one more branch component (BRANCHID
# 2026.0.0.5641.N), so it replaces the stock package and a newer pkg5 build
# of OpenIndiana's replaces it again.  Only the brand files are built;
# nothing is compiled.  Publish to oi-local:
#
#   gmake WS_REPO=$HOME/oi-local-repo PKG_REPO=file:$HOME/oi-local-repo \
#       PUBLISHER=oi-local publish

BUILD_BITS=		NO_ARCH
BUILD_STYLE=		justmake
include ../../../make-rules/shared-macros.mk

PKG5_COMMIT=		2d3c6f8ee6958b70558297a9c44a3dc7e2fe16a5
# OpenIndiana's build of that commit
PKG5_BRANCHID=		2026.0.0.5641

COMPONENT_NAME=		zones-brand-bhyve
COMPONENT_VERSION=	0.5.11
# .1: virtio-gpu zones (patch 0001)
COMPONENT_REVISION=	1
BRANCHID=		$(PKG5_BRANCHID).$(COMPONENT_REVISION)
COMPONENT_SUMMARY=	Image Packaging System branded zone - bhyve zones
COMPONENT_PROJECT_URL=	https://github.com/OpenIndiana/pkg5
COMPONENT_SRC=		pkg5-$(PKG5_COMMIT)
COMPONENT_ARCHIVE=	$(COMPONENT_SRC).tar.gz
COMPONENT_ARCHIVE_URL=	$(COMPONENT_PROJECT_URL)/archive/$(PKG5_COMMIT).tar.gz
COMPONENT_ARCHIVE_HASH=	\
	sha256:3eb16880f76c5b1da4751eee7bb5ed7bc8e6900a0929f45d35d072de5d9e5c5d
COMPONENT_FMRI=		system/zones/brand/bhyve
COMPONENT_CLASSIFICATION=	System/Virtualization
COMPONENT_LICENSE=	CDDL
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

TEST_TARGET=		$(NO_TESTS)

include $(WS_MAKE_RULES)/common.mk

PATCH_LEVEL=		1

# as pkg5 src/brand/Makefile installs them: createzone and socat are the
# kvm brand's
BRAND_FILES=		config.xml firewall.ksh image.ksh init log.ksh \
			platform.xml support uninstall util.ksh vars.ksh
BRAND_KVM_FILES=	createzone socat

COMPONENT_BUILD_ACTION=	:

COMPONENT_INSTALL_ACTION= \
	$(MKDIR) $(PROTO_DIR)/usr/lib/brand/bhyve; \
	for f in $(BRAND_FILES); do \
		$(INSTALL) -m 0444 $(SOURCE_DIR)/src/brand/bhyve/$$f \
		    $(PROTO_DIR)/usr/lib/brand/bhyve/$$f || exit 1; \
	done; \
	for f in $(BRAND_KVM_FILES); do \
		$(INSTALL) -m 0444 $(SOURCE_DIR)/src/brand/kvm/$$f \
		    $(PROTO_DIR)/usr/lib/brand/bhyve/$$f || exit 1; \
	done

# the dependencies of OpenIndiana's manifest (pkg5
# src/pkg/manifests/system:zones:brand:bhyve.p5m); init is python3.9
REQUIRED_PACKAGES +=	library/python/pyyaml-39
REQUIRED_PACKAGES +=	network/netcat
REQUIRED_PACKAGES +=	shell/ksh93
REQUIRED_PACKAGES +=	system/bhyve
REQUIRED_PACKAGES +=	system/bhyve/firmware
REQUIRED_PACKAGES +=	system/library/bhyve
