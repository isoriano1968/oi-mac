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

# bt-m1-test.sh: milestone M1 on the MacBook Pro 16,1 -- the internal
# Bluetooth controller (BCM4364B3 on the PCH LPSS UART, 8086:a328) as an
# HCI unit, and an inquiry.  Run as root in the test BE (bt-test-be.sh).
# Everything goes to /var/tmp/bt-m1-<time>.log; each step says PASS/FAIL.
#
#   sudo sh /usr/lib/bluetooth/test/bt-m1-test.sh [inquiry seconds]
#   (BT_SPEEDS="3000000 115200": the speeds btattach tries, in order)
#
# Steps: asy on the UART and its /dev/term node; bt-uart-probe (what the
# line carries after a power cycle, the answer to HCI_Reset per speed);
# btattach -a (ACPI power cycle, bth4, the Broadcom setup, attach) at
# 3000000 (the 16,1 controller's speed after power-on), else at 115200
# -> bth4_0; btconfig
# bth4_0 up (netbt's init: reset, address, buffers, features); an inquiry
# (devices in range, e.g. a Magic Keyboard in pairing mode); btattach
# stopped: unit detached, controller off.

PATH=/usr/sbin:/usr/bin:/sbin
export PATH
[ "$(id -u)" = 0 ] || { echo "run as root: sudo sh $0"; exit 1; }
secs=${1:-10}
speeds=${BT_SPEEDS:-3000000 115200}
probe=/usr/lib/bluetooth/test/bt-uart-probe
log=/var/tmp/bt-m1-$(date +%Y%m%d-%H%M%S).log
batlog=$log.btattach
pid=

step() { echo; echo "== $*"; }
pass() { echo "PASS: $*"; }
fail() { echo "FAIL: $*"; }

stop_btattach() {
	if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
		kill -TERM "$pid"
		sleep 2
		kill -0 "$pid" 2>/dev/null && kill -KILL "$pid"
	fi
	pid=
}

run() {
	step "system"
	uname -a
	beadm list -H | awk -F';' '$3 ~ /N/ {print "BE " $1}'
	for m in bluetooth bth4 asy; do
		f=$(ls /kernel/*/amd64/$m 2>/dev/null | head -1)
		echo "$f $(digest -a sha256 "$f")"
	done
	grep '^asy ' /etc/driver_aliases
	cat /etc/sock2path.d/system%2Fbluetooth

	step "1. asy on the LPSS UART"
	devfsadm -i asy 2>&1
	node=$(ls -l /dev/term/ 2>/dev/null | awk '/pci8086,7270@1e/ {print $9; exit}')
	prtconf -D 2>/dev/null | grep -i 'pci8086,7270' | head -4
	if [ -z "$node" ]; then
		fail "no /dev/term node of pci8086,7270@1e"
		dmesg | grep -i asy | tail -20
		return
	fi
	tty=/dev/term/$node
	pass "UART $tty -> $(ls -l "$tty" | awk '{print $NF}')"
	dmesg | grep -i asy | tail -8

	step "2a. the line: power cycle, listen, HCI_Reset at each speed"
	# 3 Mbaud first: bytes at a wrong speed make the controller flood the
	# line until its next power cycle (seen 2026-12-13)
	$probe -c -n "$tty" 3000000
	$probe -c "$tty" 3000000
	$probe -c "$tty" 115200

	# 2b. btattach: power cycle, Broadcom setup and attach at a speed
	unit=
	for speed in $speeds; do
		step "2b. btattach -a -i $speed bcm43xx $tty $speed"
		: > "$batlog"
		btattach -d -a -i "$speed" bcm43xx "$tty" "$speed" \
		    > "$batlog" 2>&1 &
		pid=$!
		i=0
		while [ $i -lt 45 ]; do
			unit=$(sed -n "s|^$tty: \(bth4_[0-9]*\)\$|\1|p" \
			    "$batlog")
			[ -n "$unit" ] && break
			kill -0 "$pid" 2>/dev/null || break
			sleep 1
			i=$((i + 1))
		done
		echo "--- btattach output (<< sent, >> received):"
		cat "$batlog"
		cp "$batlog" "$batlog.$speed"
		[ -n "$unit" ] && break
		fail "no HCI unit at $speed (btattach $(kill -0 "$pid" \
		    2>/dev/null && echo running || echo exited))"
		stop_btattach
	done
	modinfo | egrep -i 'bluetooth|bth4|asy'
	[ -n "$unit" ] || return
	pass "HCI unit $unit"
	modinfo | egrep -i 'bluetooth|bth4|asy'

	step "3. btconfig $unit up"
	if btconfig "$unit" up; then
		sleep 2
		btconfig -v "$unit"
		btconfig -l
		btconfig "$unit" | grep -q 'flags.*UP' &&
		    ! btconfig "$unit" | grep -q 'bdaddr 00:00:00:00:00:00' &&
		    pass "unit up" || fail "unit not up"
		btconfig "$unit" features 2>/dev/null
	else
		fail "btconfig up"
	fi

	step "4. inquiry ($secs s; a Magic Keyboard/Mouse/Trackpad in pairing mode shows here)"
	btconfig "$unit" inquiry 2>&1 &
	ipid=$!
	sleep $((secs + 5))
	kill "$ipid" 2>/dev/null && fail "inquiry still running" || true
	wait "$ipid" 2>/dev/null
	btconfig -s "$unit" 2>/dev/null || btconfig -sv "$unit"

	step "5. stop btattach: detach, power off"
	stop_btattach
	sleep 1
	btconfig -l 2>&1
	btconfig -l 2>/dev/null | grep -q "$unit" && fail "$unit still there" ||
	    pass "$unit detached"

	step "kernel messages"
	dmesg | tail -40
}

run 2>&1 | tee "$log"
stop_btattach
echo
echo "log: $log (btattach: $batlog)"
