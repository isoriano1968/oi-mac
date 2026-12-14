#!/bin/sh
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

# bt-test-be.sh: a one-time test boot environment with the Bluetooth stack
# (milestone M1: the MacBook Pro 16,1's internal controller on the LPSS
# UART).  Clones the given BE, installs the kit with sha256 checks and
# activates the new BE for the next boot only (beadm activate -t).  It
# never makes a BE the default; a power cycle boots the default BE again.
#
#   sudo sh bt-test-be.sh <base-BE> [new-BE]
#   sudo sh bt-test-be.sh -u <BE>
#
# -u: install the kit into an existing, inactive BE (another job's test
# BE) instead: mounted here unless it is mounted already, never created,
# destroyed or activated.
#
# The kit is ./bluetooth-test/ next to this script (ports/bluetooth:
# gmake kit), every file listed in bluetooth-test/SHA256SUMS:
#   bluetooth       /kernel/socketmod/amd64/bluetooth  (netbt + sockets)
#   bth4            /kernel/strmod/amd64/bth4          (H4 UART module)
#   bthub, bthub.conf  /kernel/drv/amd64/bthub, /kernel/drv/bthub.conf
#   bthid           /kernel/drv/amd64/bthid            (HID devices)
#   asy             /kernel/drv/amd64/asy              (asy + Intel LPSS)
#   usbms           /kernel/strmod/amd64/usbms         (+ horizontal wheel)
#   sock2path       /etc/sock2path.d/driver%2Fbluetooth
#   libbluetooth.so.4, btattach, btconfig, btdevctl, bthcid, btpin,
#   bt-m1-test.sh, bt-m2-test.sh, bt-uart-probe, bt-uart-inquiry,
#   bt-hid-dump, bt-firmware-fetch
# and asy gets the aliases of the Bluetooth UARTs of the 16,1
# ("pci8086,a328") and the 14,3 ("pci8086,a127");
# bthub and bthid are added (add_drv -n), the
# bthid keyboard and mouse rules to dacf.conf (as hid's).
# After booting the BE: sudo sh /usr/lib/bluetooth/test/bt-m2-test.sh <step>

PATH=/usr/sbin:/usr/bin:/sbin
export PATH
dir=$(cd "$(dirname "$0")" && pwd)
kit=$dir/bluetooth-test

[ "$(id -u)" = 0 ] || { echo "run as root: sudo sh $0 $*"; exit 1; }
update=0
[ "$1" = -u ] && { update=1; shift; }
[ -n "$1" ] || { echo "usage: $0 <base-BE> [new-BE] | -u <BE>"; exit 1; }
[ -f "$kit/SHA256SUMS" ] || { echo "no kit $kit/SHA256SUMS"; exit 1; }

# every file of the kit as listed
bad=0
while read -r sum file; do
	have=$(digest -a sha256 "$kit/$file" 2>/dev/null)
	if [ "$have" != "$sum" ]; then
		echo "$file: sha256 ${have:-missing}, expected $sum"
		bad=1
	fi
done < "$kit/SHA256SUMS"
[ $bad = 0 ] || exit 1
for f in bluetooth bth4 bthub bthub.conf bthid asy usbms sock2path libbluetooth.so.4 btattach btconfig \
    btdevctl bthcid btpin bt-m1-test.sh bt-m2-test.sh bt-uart-probe \
    bt-uart-inquiry bt-hid-dump bluetooth.xml svc-bluetooth \
    bt-firmware-fetch; do
	grep -q " $f\$" "$kit/SHA256SUMS" || { echo "kit lacks $f"; exit 1; }
done

base=$1
beadm list -H | awk -F';' '{print $1}' | grep -qx "$base" || {
	echo "no BE $base"; exit 1; }
mounted=0
if [ $update = 1 ]; then
	be=$base
	# fields: name;uuid;active (N now, R on reboot);mountpoint;...
	beadm list -H "$be" | awk -F';' '{print $3}' | grep -q N && {
		echo "$be is the running BE: -u is for an inactive one"; exit 1; }
	mnt=$(beadm list -H "$be" | awk -F';' '{print $4}')
	case $mnt in
	/?*)	mounted=1; echo "BE $be (mounted at $mnt): update" ;;
	*)	mnt=/tmp/bt-test-be.$$; echo "BE $be: update" ;;
	esac
else
	be=${2:-$base-bt-$(awk '$2 == "bluetooth" {print substr($1, 1, 8)}' \
	    "$kit/SHA256SUMS")}
	beadm list -H | awk -F';' '{print $1}' | grep -qx "$be" && {
		echo "BE $be exists already"; exit 1; }
	mnt=/tmp/bt-test-be.$$
	echo "BE $base -> $be"
	beadm create -e "$base" "$be" || exit 1
fi
if [ $mounted = 0 ]; then
	mkdir -p "$mnt"
	beadm mount "$be" "$mnt" || { rmdir "$mnt"; exit 1; }
fi

fail() {
	echo "$*"
	if [ $mounted = 0 ]; then
		beadm umount "$be"
		rmdir "$mnt"
	fi
	[ $update = 1 ] || beadm destroy -F "$be"
	exit 1
}

inst() {	# inst <kit file> <path in the BE> <mode>
	mkdir -p "$(dirname "$mnt/$2")" || fail "mkdir for $2"
	cp "$kit/$1" "$mnt/$2.new" || fail "copy $1"
	chmod "$3" "$mnt/$2.new"
	[ "$(digest -a sha256 "$mnt/$2.new")" = \
	    "$(awk -v f="$1" '$2 == f {print $1}' "$kit/SHA256SUMS")" ] ||
	    fail "$2: sha256 after copy"
	mv "$mnt/$2.new" "$mnt/$2" || fail "mv $2"
	echo "  $2"
}

inst bluetooth kernel/socketmod/amd64/bluetooth 755
inst bth4 kernel/strmod/amd64/bth4 755
inst bthub kernel/drv/amd64/bthub 755
inst bthub.conf kernel/drv/bthub.conf 644
inst bthid kernel/drv/amd64/bthid 755
inst asy kernel/drv/amd64/asy 755
inst usbms kernel/strmod/amd64/usbms 755
# named after the package that will deliver it (driver/bluetooth); the
# name of the first kits goes
rm -f "$mnt/etc/sock2path.d/system%2Fbluetooth"
inst sock2path etc/sock2path.d/driver%2Fbluetooth 644
inst libbluetooth.so.4 usr/lib/amd64/libbluetooth.so.4 755
ln -sf libbluetooth.so.4 "$mnt/usr/lib/amd64/libbluetooth.so"
inst btattach usr/sbin/btattach 555
inst btconfig usr/sbin/btconfig 555
inst btdevctl usr/sbin/btdevctl 555
inst bthcid usr/sbin/bthcid 555
inst btpin usr/bin/btpin 555
inst bt-m1-test.sh usr/lib/bluetooth/test/bt-m1-test.sh 555
inst bt-m2-test.sh usr/lib/bluetooth/test/bt-m2-test.sh 555
inst bt-uart-probe usr/lib/bluetooth/test/bt-uart-probe 555
inst bt-uart-inquiry usr/lib/bluetooth/test/bt-uart-inquiry 555
inst bt-hid-dump usr/lib/bluetooth/test/bt-hid-dump 555
# svc:/system/bluetooth (imported at the first boot of the BE)
inst bluetooth.xml lib/svc/manifest/system/bluetooth.xml 444
inst svc-bluetooth lib/svc/method/svc-bluetooth 555
inst bt-firmware-fetch usr/sbin/bt-firmware-fetch 555
mkdir -p "$mnt/usr/lib/bluetooth/firmware/bcm43xx"

# the pairings of the running system: link keys (bthcid) and devices
# (btdevctl), current even if the base BE is the running one
for f in var/db/bthcid.keys var/db/btdevctl.plist; do
	[ -f "/$f" ] || continue
	cp -p "/$f" "$mnt/$f" || fail "copy /$f"
	echo "  $f (from the running system)"
done

# btdevctl needs libusbhid, bthcid libevent: in the base BE already?
for l in libusbhid.so.4 libevent-2.1.so.7; do
	ls "$mnt"/usr/lib/amd64/$l > /dev/null 2>&1 ||
	    echo "WARNING: $l missing in $base (pkg install it in $be)"
done

# asy for the Bluetooth UART of the MacBook Pro 16,1 (Cannon Lake-H LPSS
# UART 0) and of the 14,3 (Sunrise Point-H LPSS UART 0)
for id in pci8086,a328 pci8086,a127; do
	grep -q "^asy \"$id\"" "$mnt/etc/driver_aliases" ||
	    update_drv -b "$mnt" -a -i "\"$id\"" asy ||
	    fail "update_drv asy $id"
done
grep '^asy ' "$mnt/etc/driver_aliases"

# bthub (/devices/pseudo/bthub@0:bthub) and bthid (its children, by node name)
for d in bthub bthid; do
	grep -q "^$d " "$mnt/etc/name_to_major" ||
	    add_drv -b "$mnt" -n -m '* 0600 root sys' $d ||
	    fail "add_drv $d"
done
# a Bluetooth keyboard or mouse under the console's, as a USB one (hid)
if ! grep -q 'bthid:internal_keyboard' "$mnt/etc/dacf.conf"; then
	for r in "kb_config post-attach - pushmod=\"usbkbm\"" \
	    "kb_config pre-detach - pushmod=\"usbkbm\""; do
		echo "driver-minorname=\"bthid:internal_keyboard\" consconfig_dacf:$r"
	done >> "$mnt/etc/dacf.conf"
	for r in "ms_config post-attach - pushmod=\"usbms\"" \
	    "ms_config pre-detach - pushmod=\"usbms\""; do
		echo "driver-minorname=\"bthid:internal_mouse\" consconfig_dacf:$r"
	done >> "$mnt/etc/dacf.conf"
fi
grep bthid "$mnt/etc/dacf.conf"

bootadm update-archive -R "$mnt" || fail "update-archive"
if [ $mounted = 0 ]; then
	beadm umount "$be"
	rmdir "$mnt"
fi
if [ $update = 1 ]; then
	beadm list
	echo
	echo "Kit installed into $be; its activation is unchanged."
	exit 0
fi
beadm activate -t "$be" || exit 1
beadm list
echo
echo "The next boot (only) uses $be; a power cycle boots the default again."
echo "In it: sudo sh /usr/lib/bluetooth/test/bt-m2-test.sh up|scan|sdp|pair|ssp|dump"
