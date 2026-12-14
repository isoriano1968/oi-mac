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
# gfx-drm: OpenIndiana's graphics/DRM gate (github.com/OpenIndiana/gfx-drm)
# at e95220c1f0 (its PR #9, drm-coexist, merged; not yet published by
# hipster), plus our libdrm series (patches/, from the build host's branches
# libdrm-amdgpu and libdrm-zone: libsync.h ioccom, amdgpu_bo_import size
# fallback, amdgpu.ids, libdrm main after 2.4.134 without build paths,
# DRM devices in non-global zones).
#
# Of its packages oi-local takes two:
#   driver/graphics/drm-devlink  the devfsadm link module for /dev/dri and
#                                /dev/agp (PR #9 moved it out of
#                                driver/graphics/drm, which our illumos-drm
#                                stack replaces)
#   x11/library/libdrm           libdrm 2.4.134 with the amdgpu fixes
# The gate's kernel DRM and the other packages stay hipster's.
#
#   gmake build      unpack, patch, gate build (tools/bldenv + myenv.sh)
#   gmake publish    the two packages, from the gate's nightly repository,
#                    into REPO (default oi-local)
#

COMPONENT_NAME=		gfx-drm
GFX_DRM_COMMIT=		e95220c1f06847aee3d2c20b386131f33adfed2a
GFX_DRM_SRC=		gfx-drm-$(GFX_DRM_COMMIT)
GFX_DRM_ARCHIVE=	$(GFX_DRM_SRC).tar.gz
GFX_DRM_ARCHIVE_URL=	\
	https://github.com/OpenIndiana/gfx-drm/archive/$(GFX_DRM_COMMIT).tar.gz
GFX_DRM_ARCHIVE_HASH=	\
	21321a899b7a629c0bd4fa69254cd853d0a7b0800ec72012c00bbfae93143af5

# The branch part of both packages; every rebuild takes the next serial
# (103: libdrm 2.4.134 with upstream main fixes, 2026-11-20;
# 104: libdrm finds DRM devices in non-global zones, 2026-12-13).
PKG_SERIAL=		104
PKG_BRANCH=		2026.0.0.$(PKG_SERIAL)
PKG_VERSION=		$(PKG_BRANCH)
PUBLISH_PACKAGES=	driver/graphics/drm-devlink x11/library/libdrm

ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives
BUILD_DIR=		$(CURDIR)/build
# the gate names its workspace after the directory (myenv.sh)
WS=			$(BUILD_DIR)/gfx-drm
NIGHTLY_REPO=		$(WS)/packages/i386/nightly/repo.drm
REPO?=			$(HOME)/oi-local-repo

CURL=			/usr/bin/curl -fL --retry 3
DIGEST=			/usr/bin/digest -a sha256
GPATCH=			/usr/bin/gpatch
GIT=			/usr/bin/git -c user.name=oi-local -c user.email=oi-local@localhost
# no login name, host or date in the objects' .comment; the macros go
# into a single-quoted bldenv command, so the C string's quotes are
# escaped double quotes
DEV_CM=			"\"@(\#)SunOS Internal Development: oi-local build\""
BLDENV=			/usr/bin/ksh93 tools/bldenv
GATE_MAKE_ARGS=		DEV_CM=$(DEV_CM) PKGVERS_BRANCH=$(PKG_BRANCH)

all: build

$(ARCHIVE_DIR)/$(GFX_DRM_ARCHIVE):
	mkdir -p $(ARCHIVE_DIR)
	$(CURL) -o $@.part $(GFX_DRM_ARCHIVE_URL)
	mv $@.part $@

$(BUILD_DIR)/.unpacked: $(ARCHIVE_DIR)/$(GFX_DRM_ARCHIVE)
	test "`$(DIGEST) $<`" = "$(GFX_DRM_ARCHIVE_HASH)" || \
	    { echo "$<: wrong sha256" >&2; exit 1; }
	rm -rf $(WS)
	mkdir -p $(BUILD_DIR)
	/usr/gnu/bin/tar xzf $< -C $(BUILD_DIR)
	mv $(BUILD_DIR)/$(GFX_DRM_SRC) $(WS)
	touch $@

# myenv.sh takes the build's VERSION from git: a repository of the
# pristine tree with each patch as a commit
$(BUILD_DIR)/.patched: $(BUILD_DIR)/.unpacked $(wildcard patches/*.patch)
	cd $(WS) && $(GIT) init -q && $(GIT) add -A && \
	    $(GIT) commit -q -m "gfx-drm $(GFX_DRM_COMMIT)"
	for p in $(wildcard patches/*.patch); do \
		echo "== $$p"; \
		$(GPATCH) -d $(WS) -p1 -N --no-backup-if-mismatch < $$p && \
		(cd $(WS) && $(GIT) add -A && \
		    $(GIT) commit -q -m "`basename $$p .patch`") || exit 1; \
	done
	touch $@

# the gate's own Makefile targets (install, package), with the macros
# on the make command line
build: $(BUILD_DIR)/.built
$(BUILD_DIR)/.built: $(BUILD_DIR)/.patched
	cd $(WS) && $(BLDENV) myenv.sh "cd usr/src ; dmake setup"
	cd $(WS) && $(BLDENV) -d myenv.sh \
	    'cd usr/src/uts ; dmake $(GATE_MAKE_ARGS) install'
	cd $(WS) && $(BLDENV) myenv.sh \
	    'cd usr/src ; dmake $(GATE_MAKE_ARGS) install'
	cd $(WS) && $(BLDENV) myenv.sh \
	    'cd usr/src/pkg ; dmake $(GATE_MAKE_ARGS) install'
	touch $@

# no build host path or login in what is published
check: $(BUILD_DIR)/.built
	! /usr/gnu/bin/grep -rlE "$(HOME)|/export/home/" $(WS)/proto/root_i386

publish: check
	for p in $(PUBLISH_PACKAGES); do \
		/usr/bin/pkgrepo list -H -s $(NIGHTLY_REPO) $$p | \
		    /usr/bin/grep -q -- "-$(PKG_BRANCH):" || \
		    { echo "$$p: not at $(PKG_BRANCH) in the gate's repository" >&2; \
		    exit 1; }; \
	done
	/usr/bin/pkgrecv -s $(NIGHTLY_REPO) -d $(REPO) \
	    --mog-file files/oi-local.mog \
	    $(PUBLISH_PACKAGES:%=%@latest)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all build check publish clean
