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

# oi-publish.mk: OI's publish step for its own osnet build, the same for
# the osnet recipes on x86 (../osnet-apple) and SPARC (../osnet-sparc).
# Included after osnet-prep.mk.  The recipe's Makefile sets:
#
#   PUBLISH_PACKAGES   the role of the recipe: "all", every package of the
#                      nightly OI publishes (osnet-sparc: the whole osnet
#                      is ours), or a list of packages (osnet-apple:
#                      republishes the few that carry our patches over
#                      OI's own build)
#   OI_PUBLISH_OLD     OI's transforms of older lines (optional)
#   REPO, PUBLISHER, LINT_CACHE
# and COMPONENT_NAME.p5m, the recipe's own transform, applied last.
#
# Targets: lint, publish, publish-rest.

# OI never publishes the packages of the component's packages.ignore.in
# (its Makefile drops them from pkgrecv with build/MACH/packages.ignore)
# and drops every dependency on them (oi-overlay.p5m below does the
# same).  They are the gate's obsolete stubs and the packages OI delivers
# from oi-userland instead: network/ssh, network/ssh/ssh-key,
# service/network/ssh, service/network/ssh-common (OpenSSH),
# benchmark/filebench, service/network/smtp/sendmail, the DHCP server,
# ...  Published from oi-local they win over hipster's real packages
# (oi-local ranks first): the stub service/network/ssh hid hipster's
# OpenSSH and blocked solves on the T4 (osnet-sparc 23520.2).
#
# OI's list is x86's.  OI_IGNORE_KEEP: packages of it the architecture
# still needs from this build (osnet-sparc: system/library/processor,
# which on SPARC delivers the sun4u/sun4v boot blocks and platmod modules;
# empty on x86).  OI_IGNORE is the list in effect, generated per build.
#
# OI_PUBLISHABLE: a filter, package names in (one per line), the names
# OI publishes out.
OI_IGNORE_KEEP?=
OI_IGNORE_IN=		$(OI_DIR)/component/packages.ignore.in
OI_IGNORE=		$(BUILD_DIR)/oi-ignore.names
OI_PUBLISHABLE=		LC_ALL=C /usr/gnu/bin/grep -v -x -F -f $(OI_IGNORE)

# OI's publish transforms (oi-userland's illumos-gate component at
# OI_USERLAND_REV, target publish.transforms)
OI_PUBLISH=		$(OSNET_COMMON)/oi-publish.p5m
# and the ones it applies on one architecture only (ifeq ($(MACH), ...))
OI_PUBLISH_MACH=	$(wildcard $(OSNET_COMMON)/oi-publish-$(MACH).p5m)
OI_PUBLISH_OLD?=
RAW=			$(BUILD_DIR)/raw
MANIFESTS=		$(BUILD_DIR)/manifests
# OI's overlay files (loader branding, /etc/profile, ...)
OI_OVERLAY=		$(BUILD_DIR)/overlay
OI_OVERLAY_P5M=		$(BUILD_DIR)/oi-overlay.p5m

# The publish gate, run on each manifest before pkgsend: the recipe
# repository's own tools/oi-manifest-gate.sh (new version, no build-host
# names), never an installed or hand-kept copy.
GATE?=			$(CURDIR)/../../../tools/oi-manifest-gate.sh
# OI_GATE_SKIP for the osnet packages: delivered files whose stock text
# names /export/home, not a build host: the man pages; the .po files of
# osnet-message-files (useradd and zones msgids); the built-in auto_home
# default "-fstype=lofs :%s/export/home/&" of automount, automountd and
# zoneadmd; test scripts that create /export/home users.
OSNET_GATE_SKIP=	^usr/share/man/|^usr/lib/locale/C/LC_MESSAGES/[^/]*\.po$$|^usr/lib/autofs/automountd$$|^usr/lib/fs/autofs/automount$$|^usr/lib/zones/zoneadmd$$|^opt/smbclient-tests/README$$|^opt/zfs-tests/tests/functional/privilege/(setup|cleanup)$$

# The packages of the nightly to publish, OI's ignored ones never; with a
# list, the manifest count below fails if it names one.
ifeq ($(strip $(PUBLISH_PACKAGES)),all)
PUBLISH_LIST=	/usr/bin/pkgrepo list -s $(NIGHTLY_REPO) -H | \
		    /usr/bin/awk '{print $$2}' | LC_ALL=C sort -u
PUBLISH_COUNT=	true
else
PUBLISH_LIST=	echo $(PUBLISH_PACKAGES) | tr ' ' '\n'
PUBLISH_COUNT=	ls $(MANIFESTS)/*.p5m | wc -l | \
		    grep -qw $(words $(PUBLISH_PACKAGES))
endif

# The packages, as the nightly made them, into a raw directory; each
# manifest through OI's publish transforms, the overlay-file and
# ignored-package transforms generated from OI's component, and
# COMPONENT_NAME.p5m; then published with its own files.
$(BUILD_DIR)/.transformed: $(BUILD_DIR)/.built $(COMPONENT_NAME).p5m \
		$(OI_PUBLISH) $(OI_PUBLISH_MACH) $(OI_PUBLISH_OLD) \
		$(OSNET_COMMON)/oi-publish.mk
	rm -rf $(RAW) $(MANIFESTS) $(OI_OVERLAY)
	mkdir -p $(RAW) $(MANIFESTS)
	cp -RP $(OI_DIR)/component/overlay $(OI_OVERLAY)
	cp $(OI_OVERLAY)/boot/splashimage.xpm $(OI_OVERLAY)/boot/solaris.xpm
	test -s $(OI_IGNORE_IN)
	LC_ALL=C /usr/gnu/bin/grep -v -x -F -e '' $(foreach k,$(OI_IGNORE_KEEP),-e $(k)) \
	    $(OI_IGNORE_IN) > $(OI_IGNORE)
	test -s $(OI_IGNORE)
	( for i in `cd $(OI_OVERLAY) && find . -type f | cut -c 3- | LC_ALL=C sort`; do \
		echo "<transform file path=$$i -> set action.hash $$i >"; \
		echo "<transform file path=$$i -> delete chash .* >"; \
	  done; \
	  sed 's,.*,<transform depend fmri=pkg:/&@.* -> drop>,' \
	    $(OI_IGNORE) ) > $(OI_OVERLAY_P5M)
	/usr/bin/pkgrecv -s $(NIGHTLY_REPO) -d $(RAW) --raw -m latest \
	    `$(PUBLISH_LIST) | $(OI_PUBLISHABLE)`
	for m in $(RAW)/*/*/manifest; do \
		n=`echo $$m | sed 's,^$(RAW)/,,; s,/manifest$$,,; s,/,@,'`; \
		/usr/bin/pkgmogrify -D OSNET_VERSION=$(OSNET_VERSION) \
		    -D OSNET_BRANCH=$(OSNET_BRANCH) -D OSNET_REV=$(OSNET_REV) \
		    -D GATE_COMMIT=$(GATE_COMMIT) -D GATE_SHORT=$(GATE_SHORT) \
		    -D GATE_REMOTE=$(GATE_REMOTE) \
		    -D UPSTREAM_COMMIT=$(UPSTREAM_COMMIT) \
		    -D OI_USERLAND_REV=$(OI_USERLAND_REV) \
		    $$m $(OI_PUBLISH) $(OI_PUBLISH_MACH) $(OI_PUBLISH_OLD) \
		    $(OI_OVERLAY_P5M) \
		    $(COMPONENT_NAME).p5m | /usr/bin/sed '/^#/d; /^$$/d' \
		    > $(MANIFESTS)/$$n.p5m || exit 1; \
		ln -sf `dirname $$m` $(MANIFESTS)/$$n.dir; \
	done
	$(PUBLISH_COUNT)
	touch $@

lint: $(BUILD_DIR)/.transformed
	/usr/bin/pkglint -c $(LINT_CACHE) $(MANIFESTS)/*.p5m

# REPO must exist (pkgrepo create REPO; pkgrepo -s REPO set
# publisher/prefix=oi-local): a mistyped REPO never becomes a new
# repository.  publish-rest publishes only the manifests whose version is
# not in REPO yet (after an interrupted publish, or the incremental fix of
# a few directories); publish stops at the first one already there.
OSNET_PUBLISH=	OI_GATE_SKIP='$(OSNET_GATE_SKIP)' \
		$(OSNET_COMMON)/osnet-publish.sh
publish: $(BUILD_DIR)/.transformed
	$(OSNET_PUBLISH) $(REPO) $(GATE) $(OI_OVERLAY) $(MANIFESTS)/*.p5m

publish-rest: $(BUILD_DIR)/.transformed
	$(OSNET_PUBLISH) -r $(REPO) $(GATE) $(OI_OVERLAY) $(MANIFESTS)/*.p5m

.PHONY: lint publish publish-rest
