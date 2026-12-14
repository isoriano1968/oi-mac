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

# illumos-drm: the DRM/KMS stack (drm-core, drm-helpers, drm-kms,
# linuxkpi, i915n, amdgpu, virtio-gpu, drmadm) of illumos-drm
# (<illumos-drm upstream repository>, MPL-2.0 + the Linux
# drivers' licences, generated per module), built against the kernel of
# hipster's osnet build OSNET_VERSION and republished for oi-local.
#
# Pristine source: the illumos-drm commit DRM_COMMIT, taken with git
# archive from the clone DRM_REPO (branch pciinfo of our
# series on top of upstream main; the series is upstream in review as
# <illumos-drm upstream> PR 42 and its follow-ups).  Its own build (dmake setup
# install package, myenv.sh) makes the packages; this recipe only chooses
# what it is built against:
#   SYSINC       the headers of a user image of hipster at OSNET_VERSION
#                (system/header and the headers the stack includes)
#   DDI_MAPFILE  usr/src/uts/common/mapfiles/ddi.mapfile of the gate
#                commit of that build (GATE_COMMIT, osnet-incorporation's
#                illumos-gate.info.git-rev), from the gate's GitHub
#                snapshot
# amdgpu's Tahiti firmware is not in illumos-drm's git (its
# usr/src/data/firmware/README.md): the unmodified files are downloaded
# from linux-firmware (FIRMWARE: target name, linux-firmware file, ref,
# sha256 as the README lists them; tahiti_ce/me and tahiti_pfp are
# hainan_ce/me and pitcairn_pfp, as linux-firmware links them; the
# README's Debian snapshot is linux-firmware 20250410; vce_1_0_0.bin is in
# no tag yet, so main, held by its sha256) and put where the build expects
# them.
# It also stamps each package with the gate and the illumos-drm commit
# (illumos-drm.p5m), so tools/osnet-follower sees which osnet the modules
# were built for.  The packages carry no osnet dependency of their own.
#
# Run on OpenIndiana with GNU make (about 10 min with 24 jobs):
#   gmake build     sysroot, source, dmake setup install package
#   gmake check     every package of the stack in the build repository
#   gmake publish   stamped, linted, through the publish gate into REPO
#   gmake clean

COMPONENT_NAME=		illumos-drm
# 0.0.2.21 (7789a23, branch kpin-mmap of the venus-kpin clone):
# DMABUF_KPIN_MMAP, kernel pins by a user mapping (for bhyve's
# VM_MAP_HOSTMEM_VA, osnet patch 0036); amdgpu pins with the tt's memory
# type; on 0.0.2.20 (606ae32: DRM_IOCTL_GET_PCIINFO for libdrm in
# non-global zones, location from the pci "reg" property), 0.0.2.18
# (DMABUF_KPIN: kernel pins of amdgpu dma-bufs for vmm) and the Venus
# series; 0.0.2.16 (ad08b78) before
DRM_COMMIT=		7789a236ce52573158de41f7b9641913d6eadab9
DRM_VERSION=		0.0.2.21
DRM_REPO?=		$(HOME)/src/drm/venus-kpin
DRM_REMOTE=		<illumos-drm upstream repository>.git

# the illumos-gate commit of hipster's osnet build OSNET_VERSION
# (osnet-incorporation's illumos-gate.info.git-rev)
GATE_COMMIT=		86a9cb68d293e6bd09ccd6d2a4317936f4b7ac91
GATE_ARCHIVE_HASH=	\
	sha256:df3d329bb27d0af7714cbfd63d113b636bf7716591254b86b81852a6891e0be6
OSNET_VERSION=		0.5.11-2026.0.0.23520
GATE_SRC=		illumos-gate-$(GATE_COMMIT)
GATE_ARCHIVE=		$(GATE_SRC).tar.gz
GATE_ARCHIVE_URL=	\
	https://github.com/illumos/illumos-gate/archive/$(GATE_COMMIT).tar.gz
ARCHIVE_DIR?=		$(HOME)/src/oi-userland/archives

# The packages' branch: 2026.0.0.PKG_SERIAL (illumos-drm's serial.mog).
# 0: 0.0.2.16 as published 2026-12-03 (build host headers);
# 1: 0.0.2.16 against hipster osnet 23520 (86a9cb68d2); 0.0.2.19 as
#    published 2026-12-13; 0.0.2.20; 0.0.2.21
PKG_SERIAL=		1
PKG_VERSION=		$(DRM_VERSION)-2026.0.0.$(PKG_SERIAL)
PUBLISHER=		oi-local
PACKAGES=		drm-core drm-helpers drm-kms linuxkpi i915n amdgpu \
			virtio-gpu drmadm

LINUX_FIRMWARE=	https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/plain
FIRMWARE=	\
	tahiti_ce.bin:hainan_ce.bin:20250410:04027c3a7c875aaf581ca438ae5ff93ec90002e0e057dc107e7b47048331ee3c \
	tahiti_mc.bin:tahiti_mc.bin:20250410:d33b357cce7af8eabea0fa22197131e7a337fd4201a8cff96ad288cd882af533 \
	tahiti_me.bin:hainan_me.bin:20250410:87617358bb876187786c422c3456fef1d072e6532382ecace0847259045131cb \
	tahiti_pfp.bin:pitcairn_pfp.bin:20250410:aabdb871219fe135cb125c4e38adababdd27a02519324f5534abc00f46b24b5b \
	tahiti_rlc.bin:tahiti_rlc.bin:20250410:46da3468097bb48a24ba47d0cc883695752d8e4f1d333c8a8bdb6e339894bac3 \
	tahiti_smc.bin:tahiti_smc.bin:20250410:6fa1ebd7df9eabfe5764e3f4f1791bfb87a0c9ba970698680bf276b71e5cfa51 \
	tahiti_uvd.bin:tahiti_uvd.bin:20250410:d10f2a580ad40f44aa5c76c41e9cc3639d2d96f940a57c45e2af1bd7a67c1e7f \
	vce_1_0_0.bin:vce_1_0_0.bin:main:7afc816dd95c5d88345e870ca6ebf58550ecc49f74fd56c081ec2c1863fd0200
FIRMWARE_DIR=		$(ARCHIVE_DIR)/linux-firmware-amdgpu

BUILD_DIR=		$(CURDIR)/build
SRC_DIR=		$(BUILD_DIR)/illumos-drm-$(DRM_COMMIT)
SYSROOT=		$(BUILD_DIR)/sysroot
DDI_MAPFILE=		$(BUILD_DIR)/$(GATE_SRC)/usr/src/uts/common/mapfiles/ddi.mapfile
BUILD_REPO=		$(BUILD_DIR)/repo
RAW=			$(BUILD_DIR)/raw
MANIFESTS=		$(BUILD_DIR)/manifests
JOBS?=			24
REPO?=			$(HOME)/oi-local-repo
# the publish gate (tools/oi-manifest-gate.sh): new version, no
# build-host paths or names
GATE?=			$(HOME)/src/oi-userland/tools/oi-manifest-gate
HIPSTER=		https://pkg.openindiana.org/hipster
# the headers the stack includes besides system/header (as the 23512
# build's sysroot)
SYSROOT_PKGS=		system/header system/header/header-drm \
			system/header/header-audio system/header/header-usb \
			system/header/header-ugen developer/dtrace \
			developer/debug/mdb system/library/math x11/library/libdrm
GTAR=			/usr/bin/gtar
GIT=			/usr/bin/git

all: build

$(ARCHIVE_DIR)/$(GATE_ARCHIVE):
	mkdir -p $(ARCHIVE_DIR)
	/usr/bin/curl -fL -o $@.part $(GATE_ARCHIVE_URL)
	mv $@.part $@

$(DDI_MAPFILE): $(ARCHIVE_DIR)/$(GATE_ARCHIVE)
	test "sha256:`/usr/bin/digest -a sha256 $<`" = "$(GATE_ARCHIVE_HASH)" || \
	    { echo "$<: wrong sha256" >&2; exit 1; }
	mkdir -p $(BUILD_DIR)
	$(GTAR) -xzf $< -C $(BUILD_DIR) \
	    $(GATE_SRC)/usr/src/uts/common/mapfiles/ddi.mapfile
	touch $@

# A user image of hipster at the target build; no root needed.
$(BUILD_DIR)/.sysroot:
	rm -rf $(SYSROOT)
	mkdir -p $(BUILD_DIR)
	/usr/bin/pkg image-create -U -p openindiana.org=$(HIPSTER) $(SYSROOT)
	/usr/bin/pkg -R $(SYSROOT) install --no-index \
	    consolidation/osnet/osnet-incorporation@$(OSNET_VERSION) \
	    $(SYSROOT_PKGS)
	/usr/bin/pkg -R $(SYSROOT) list -H system/header \
	    consolidation/osnet/osnet-incorporation
	touch $@

# The pristine tree as one commit (the build takes its version from git).
$(BUILD_DIR)/.unpacked:
	$(GIT) -C $(DRM_REPO) cat-file -e $(DRM_COMMIT)^{commit}
	rm -rf $(SRC_DIR)
	mkdir -p $(SRC_DIR)
	$(GIT) -C $(DRM_REPO) archive $(DRM_COMMIT) | $(GTAR) -xf - -C $(SRC_DIR)
	cd $(SRC_DIR) && $(GIT) init -q && \
	    $(GIT) -c user.name=illumos-drm -c user.email=illumos-drm@localhost \
	    add -A -f . >/dev/null && \
	    $(GIT) -c user.name=illumos-drm -c user.email=illumos-drm@localhost \
	    commit -q -m "illumos-drm $(DRM_COMMIT) (pristine)"
	# amdgpu's firmware (see FIRMWARE above), each file checked
	mkdir -p $(FIRMWARE_DIR) $(SRC_DIR)/usr/src/data/firmware/amdgpu
	for f in $(FIRMWARE); do \
		set -- `echo $$f | tr : ' '`; \
		a=$(FIRMWARE_DIR)/$$3-$$2; \
		test -f $$a || { /usr/bin/curl -fsL -o $$a.part \
		    "$(LINUX_FIRMWARE)/amdgpu/$$2?h=$$3" && mv $$a.part $$a; } || exit 1; \
		test "`/usr/bin/digest -a sha256 $$a`" = "$$4" || \
		    { echo "$$a: wrong sha256" >&2; exit 1; }; \
		cp $$a $(SRC_DIR)/usr/src/data/firmware/amdgpu/$$1 || exit 1; \
	done
	# the source's own manifests name DRM_VERSION
	/usr/gnu/bin/grep -q 'pkg.fmri value=.*/drm-core@$(DRM_VERSION),' \
	    $(SRC_DIR)/usr/src/pkg/manifests/drm-core.p5m
	touch $@

$(BUILD_DIR)/.built: $(BUILD_DIR)/.unpacked $(BUILD_DIR)/.sysroot $(DDI_MAPFILE)
	rm -rf $(BUILD_REPO)
	cd $(SRC_DIR) && \
	    LD_LIBRARY_PATH=/usr/gcc/14/lib/amd64 PATH=$(HOME)/.cargo/bin:$$PATH \
	    CC=gcc SYSINC=$(SYSROOT)/usr/include DDI_MAPFILE=$(DDI_MAPFILE) \
	    DMAKE_MAX_JOBS=$(JOBS) CARGO_BUILD_JOBS=$(JOBS) \
	    PKG_SERIAL=$(PKG_SERIAL) PKG_PUBLISHER=$(PUBLISHER) \
	    PKGREPO=$(BUILD_REPO) CODEMGR_WS=$(SRC_DIR) \
	    /usr/bin/bash -c '. ./myenv.sh && \
	    for t in setup install package; do \
		echo "== $$t"; /usr/bin/dmake $$t || exit 1; done'
	touch $@

build: $(BUILD_DIR)/.built

check: $(BUILD_DIR)/.built
	for p in $(PACKAGES); do \
		/usr/bin/pkgrepo list -H -s $(BUILD_REPO) \
		    driver/graphics/$$p@$(PKG_VERSION) >/dev/null || \
		    { echo "no driver/graphics/$$p@$(PKG_VERSION)" >&2; exit 1; }; \
	done

# The build's packages through illumos-drm.p5m (gate and source stamps),
# then republished with their own files.
$(BUILD_DIR)/.transformed: check $(COMPONENT_NAME).p5m
	rm -rf $(RAW) $(MANIFESTS)
	mkdir -p $(RAW) $(MANIFESTS)
	/usr/bin/pkgrecv -s $(BUILD_REPO) -d $(RAW) --raw -m latest \
	    `for p in $(PACKAGES); do echo driver/graphics/$$p@$(PKG_VERSION); done`
	for m in $(RAW)/*/*/manifest; do \
		n=`echo $$m | sed 's,^$(RAW)/,,; s,/manifest$$,,; s,/.*,,'`; \
		/usr/bin/pkgmogrify -D GATE_COMMIT=$(GATE_COMMIT) \
		    -D DRM_COMMIT=$(DRM_COMMIT) -D DRM_REMOTE=$(DRM_REMOTE) \
		    -D OSNET_VERSION=$(OSNET_VERSION) \
		    $$m $(COMPONENT_NAME).p5m | /usr/bin/sed '/^#/d; /^$$/d' \
		    > $(MANIFESTS)/$$n.p5m || exit 1; \
		ln -sf `dirname $$m` $(MANIFESTS)/$$n.dir; \
	done
	test `ls $(MANIFESTS)/*.p5m | wc -l` -eq `echo $(PACKAGES) | wc -w`
	touch $@

publish: $(BUILD_DIR)/.transformed
	test -d $(REPO) || { echo "no repository $(REPO)" >&2; exit 1; }
	/usr/bin/pkglint $(MANIFESTS)/*.p5m
	for m in $(MANIFESTS)/*.p5m; do \
		$(GATE) $(REPO) $$m $${m%.p5m}.dir || exit 1; \
		/usr/bin/pkgsend -s $(REPO) publish -d $${m%.p5m}.dir \
		    --fmri-in-manifest $$m || exit 1; \
	done
	/usr/bin/pkgrepo refresh -s $(REPO)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all build check publish clean
