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

# osnet-prep.mk: download, patch and nightly build of an osnet recipe, the
# same on x86 (../osnet-apple) and SPARC (../osnet-sparc).  The recipe's
# Makefile sets, before including this file:
#
#   COMPONENT_NAME       osnet-apple, osnet-sparc (git identity, ARCH_ENV)
#   GATE_REMOTE          GitHub repository of the gate snapshot
#   GATE_COMMIT, GATE_SHORT, COMPONENT_ARCHIVE_HASH
#   UPSTREAM_COMMIT      the illumos-gate commit GATE_COMMIT is based on
#                        (GATE_COMMIT itself on x86)
#   OSNET_VERSION, OSNET_BRANCH, OSNET_REV
#                        packages 0.5.11-OSNET_BRANCH.OSNET_REV; the kernel
#                        version string is illumos-GATE_SHORT-oiOSNET_REV,
#                        the same scheme on both architectures
#   OI_USERLAND_REV      oi-userland commit of OI's recipe for this build
#   USERLAND_VERSION     hipster userland-incorporation of the resolve image
#   BUILD_DIR            one directory per osnet line
#   OSNET_PATCHES        our patches in the order they apply after OI's: the
#                        shared series (../osnet-common/patches) as far as
#                        the architecture builds it, then the
#                        architecture's own
#   HIPSTER              hipster's package repository for the architecture
#   RESOLVE_INCORPORATIONS  incorporations of the resolve image (x86 also
#                        OI's osnet-incorporation: it republishes a subset)
#   REQUIRED_PACKAGES    packages the nightly must make
#   OSNET_JOBS           dmake jobs (?=, per machine)
#   ARCHIVE_DIR, OI_USERLAND (?=)
#
# Targets: prep, resolve-image, build, clean.

OSNET_COMMON?=		../osnet-common
MACH:=			$(shell /usr/bin/uname -p)

COMPONENT_SRC=		illumos-gate-$(GATE_COMMIT)
COMPONENT_ARCHIVE=	$(COMPONENT_SRC).tar.gz
COMPONENT_ARCHIVE_URL=	$(GATE_REMOTE)/archive/$(GATE_COMMIT).tar.gz
COMPONENT_LICENSE=	CDDL-1.0
COMPONENT_LICENSE_FILE=	$(COMPONENT_NAME).license

OI_COMPONENT=		components/openindiana/illumos-gate
# instead of an oi-userland clone: a git archive of OI_COMPONENT and
# tools/runtime-perl.p5m at OI_USERLAND_REV
OI_ARCHIVE?=
SRC_DIR=		$(BUILD_DIR)/$(COMPONENT_SRC)
OI_DIR=			$(BUILD_DIR)/oi
NIGHTLY_REPO=		$(SRC_DIR)/packages/$(MACH)/nightly-nd/repo.redist
RESOLVE_IMAGE=		$(BUILD_DIR)/resolve-image
# illumos.sh of the tree + the shared settings + the architecture's lines
OSNET_ENV=		$(OSNET_COMMON)/osnet.env
ARCH_ENV=		$(COMPONENT_NAME).env
# NIGHTLY_ARGS=-i: incremental (no clobber) after a fix to a failed build
NIGHTLY_ARGS?=

GTAR=			/usr/bin/gtar
GPATCH=			/usr/bin/gpatch
GIT=			/usr/bin/git
GGREP=			/usr/gnu/bin/grep
TREE_GIT=		$(GIT) -c user.name=$(COMPONENT_NAME) \
			    -c user.email=$(COMPONENT_NAME)@localhost

all: build

$(ARCHIVE_DIR)/$(COMPONENT_ARCHIVE):
	mkdir -p $(ARCHIVE_DIR)
	/usr/bin/curl -fL -o $@.part $(COMPONENT_ARCHIVE_URL)
	mv $@.part $@

$(BUILD_DIR)/.unpacked: $(ARCHIVE_DIR)/$(COMPONENT_ARCHIVE)
	test "sha256:`/usr/bin/digest -a sha256 $<`" = \
	    "$(COMPONENT_ARCHIVE_HASH)" || \
	    { echo "$<: wrong sha256" >&2; exit 1; }
	mkdir -p $(BUILD_DIR)
	touch $@

# OI's recipe for the same build: its patches, overlay files, ignored
# packages and the runtime/perl manifest, from oi-userland at
# OI_USERLAND_REV (or OI_ARCHIVE).
$(BUILD_DIR)/.oi:
	rm -rf $(OI_DIR)
	mkdir -p $(OI_DIR)
	if [ -n "$(OI_ARCHIVE)" ]; then \
		$(GTAR) -xf $(OI_ARCHIVE) -C $(OI_DIR); \
	else \
		$(GIT) -C $(OI_USERLAND) cat-file -e $(OI_USERLAND_REV)^{commit} && \
		$(GIT) -C $(OI_USERLAND) archive $(OI_USERLAND_REV) \
		    $(OI_COMPONENT) tools/runtime-perl.p5m | \
		    $(GTAR) -xf - -C $(OI_DIR); \
	fi
	test -f $(OI_DIR)/$(OI_COMPONENT)/Makefile
	test -f $(OI_DIR)/tools/runtime-perl.p5m
	ln -s $(OI_COMPONENT) $(OI_DIR)/component
	touch $@

# Always from a freshly extracted tree, one git commit for the pristine
# snapshot and one per patch, so `git log` in the build tree shows what the
# packages carry (nightly takes CODEMGR_WS and BUILDVERSION from git).
# OI's patches go in as OI's Makefile applies them, ignoring gpatch's
# status (the useradd.8 hunks of its 0002 fail, so OI's own builds lack
# them too); every patch of OSNET_PATCHES must apply.
PRISTINE_MSG=	illumos-gate $(GATE_COMMIT) of $(GATE_REMOTE) (pristine$(if \
		$(filter-out $(GATE_COMMIT),$(UPSTREAM_COMMIT)),; based on \
		upstream $(UPSTREAM_COMMIT)))
$(BUILD_DIR)/.patched: $(BUILD_DIR)/.unpacked $(BUILD_DIR)/.oi \
		$(OSNET_PATCHES) $(OSNET_ENV) $(ARCH_ENV)
	rm -rf $(SRC_DIR)
	$(GTAR) -xzf $(ARCHIVE_DIR)/$(COMPONENT_ARCHIVE) -C $(BUILD_DIR)
	cd $(SRC_DIR) && rm -rf .git && $(GIT) init -q && \
	    $(TREE_GIT) add -A -f . >/dev/null && \
	    $(TREE_GIT) commit -q -m "$(PRISTINE_MSG)"
	for p in `ls $(OI_DIR)/component/patches/*.patch | LC_ALL=C sort` \
	    $(OSNET_PATCHES); do \
		echo "== $$p"; \
		case $$p in \
		*/component/*) \
			$(GPATCH) -d $(SRC_DIR) -p1 -N --no-backup-if-mismatch \
			    --reject-file=- < $$p || \
			    echo "== failed hunks dropped, as in OI's own build";; \
		*) \
			$(GPATCH) -d $(SRC_DIR) -p1 -N --no-backup-if-mismatch \
			    < $$p || exit 1;; \
		esac; \
		(cd $(SRC_DIR) && $(TREE_GIT) add -A -f . && \
		    $(TREE_GIT) commit -q -m "`echo $$p | sed 's,.*/component/,oi-userland: ,'`") \
		    || exit 1; \
	done
	cp $(SRC_DIR)/usr/src/tools/env/illumos.sh $(SRC_DIR)/illumos.sh
	cat $(OSNET_ENV) $(ARCH_ENV) >> $(SRC_DIR)/illumos.sh
	touch $@

prep: $(BUILD_DIR)/.patched

# The packages outside ON that ON's manifests depend on, the same on x86
# and SPARC (the build fails when the nightly depends on one missing here).
RESOLVE_PKGS=	library/expat/32 library/glib2 library/glib2/32 \
		library/libxml2 library/libxml2/32 library/nspr library/nspr/32 \
		library/security/openssl library/security/trousers \
		library/security/trousers/32 library/zlib package/pkg \
		runtime/java/openjdk8 runtime/perl runtime/python-314 \
		runtime/python-39 shell/bash system/library/dbus \
		system/library/g++-10-runtime system/library/gcc-10-runtime \
		system/library/libdbus system/library/libdbus-glib \
		system/library/libdbus/32 system/library/mozilla-nss \
		system/management/snmp/net-snmp system/management/snmp/net-snmp/32

# pkgdepend resolves the dependencies on non-ON packages against a user
# image of hipster at the target build (usr/src/pkg/Makefile:
# PKGDEP_RESOLVE_IMAGE), not the build host, whose own image is another OS
# build.  No root needed.
$(BUILD_DIR)/.resolve-image:
	rm -rf $(RESOLVE_IMAGE)
	mkdir -p $(BUILD_DIR)
	/usr/bin/pkg image-create -U -p openindiana.org=$(HIPSTER) \
	    $(RESOLVE_IMAGE)
	/usr/bin/pkg -R $(RESOLVE_IMAGE) install --no-index \
	    $(RESOLVE_INCORPORATIONS) $(RESOLVE_PKGS)
	/usr/bin/pkg -R $(RESOLVE_IMAGE) list -H \
	    $(foreach i,$(RESOLVE_INCORPORATIONS),$(firstword $(subst @, ,$(i))))
	touch $@

resolve-image: $(BUILD_DIR)/.resolve-image

# A Makefile.master change is not seen by dmake -i: for such a fix apply
# the new patch in SRC_DIR (gpatch -p1, commit), then, with the
# OSNET_* variables below, "bldenv ./illumos.sh 'cd usr/src/DIR && dmake
# clean && dmake install'" in each DIR the fix touches, the same for
# usr/src/pkg, then gmake publish-rest.
$(BUILD_DIR)/.built: $(BUILD_DIR)/.patched $(BUILD_DIR)/.resolve-image
	cd $(SRC_DIR) && \
	    OSNET_RESOLVE_IMAGE=$(RESOLVE_IMAGE) \
	    OSNET_PKGVERS_BRANCH=$(OSNET_BRANCH).$(OSNET_REV) \
	    OSNET_UNAME_VERSION="illumos-$(GATE_SHORT)-oi$(OSNET_REV)" \
	    OSNET_JOBS=$(OSNET_JOBS) \
	    /opt/onbld/bin/nightly $(NIGHTLY_ARGS) ./illumos.sh; \
	    tail -40 log/latest/nightly.log
	test -d $(NIGHTLY_REPO)
	# nightly exits 0 even when its report lists errors (build, package
	# or pkglint); any of them stops here
	! $(GGREP) -E '^ERROR |\*\*\* Error code' \
	    $(SRC_DIR)/log/latest/mail_msg
	for p in $(REQUIRED_PACKAGES); do \
		/usr/bin/pkgrepo list -s $(NIGHTLY_REPO) $$p >/dev/null || \
		    { echo "nightly made no $$p" >&2; exit 1; }; \
	done
	# every package outside ON that the nightly depends on is in RESOLVE_PKGS
	/usr/bin/pkgrepo list -s $(NIGHTLY_REPO) -H | \
	    /usr/bin/awk '{print $$2}' | LC_ALL=C sort -u > $(BUILD_DIR)/on.names
	/usr/bin/pkg contents -g $(NIGHTLY_REPO) -r -m '*' | \
	    $(GGREP) -oE '^depend .*fmri=pkg:/[^@ ]+' | \
	    /usr/gnu/bin/sed 's,.*fmri=pkg:/,,' | LC_ALL=C sort -u > $(BUILD_DIR)/on.deps
	echo $(RESOLVE_PKGS) | tr ' ' '\n' | LC_ALL=C sort -u > $(BUILD_DIR)/resolve.names
	missing=`LC_ALL=C comm -23 $(BUILD_DIR)/on.deps $(BUILD_DIR)/on.names | \
	    LC_ALL=C comm -23 - $(BUILD_DIR)/resolve.names`; \
	test -z "$$missing" || \
	    { echo "not in RESOLVE_PKGS: $$missing" >&2; exit 1; }
	touch $@

build: $(BUILD_DIR)/.built

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all prep resolve-image build clean
