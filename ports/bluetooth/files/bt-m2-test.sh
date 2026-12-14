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

# bt-m2-test.sh: milestone M2 steps on the MacBook Pro 16,1, one at a
# time (each needs the one before):
#
#   up              btattach the internal controller (3 Mbaud), unit up
#   scan            btconfig inquiry (events on raw HCI sockets)
#   sdp  <bdaddr>   btdevctl SDP query of the HID service, descriptor
#   pair <bdaddr>   bthcid + btpin -P: legacy pairing, PIN typed on the
#                   device and Enter
#   ssp  <bdaddr>   the same with Secure Simple Pairing (bthcid -S): the
#                   passkey shown is typed on the device and Enter
#   dump <bdaddr>   bt-hid-dump: HID channels, input reports for 60 s
#   attach <bdaddr> btdevctl -A: bthid connects, usbkbm on it, linked
#                   under the console keyboard: type in X/GNOME
#   detach <bdaddr> btdevctl -D
#   down            stop the bthcid and btattach this script started
#
#   sudo sh bt-m2-test.sh <step> [bdaddr]
#
# Logs: /var/tmp/bt-m2-*.log; bthcid logs to syslog (/var/adm/messages).

PATH=/usr/sbin:/usr/bin:/sbin
export PATH
T=/usr/lib/bluetooth/test
UNIT=bth4_0
TTY=${TTY:-/dev/term/0}	# the controller line (TTY=... to change)
SPEED=3000000
RUN=/var/tmp/bt-m2

[ "$(id -u)" = 0 ] || { echo "run as root: sudo sh $0 $*"; exit 1; }
mkdir -p $RUN

step=$1
addr=$2
need_addr() {
	[ -n "$addr" ] || { echo "usage: $0 $step <bdaddr>"; exit 1; }
}
unit_up() {
	btconfig $UNIT 2>/dev/null | grep -q UP
}
stop_pidfile() {	# stop_pidfile <file>: a process this script started
	[ -f "$1" ] || return 0
	pid=$(cat "$1")
	if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
		kill "$pid"
		echo "stopped pid $pid ($1)"
	fi
	rm -f "$1"
}
start_bthcid() {	# start_bthcid [-S]
	stop_pidfile /var/run/bthcid.pid
	rm -f /var/run/bthcid.passkey
	bthcid -d $UNIT "$@" || { echo "bthcid failed"; exit 1; }
	sleep 1
	echo "bthcid $* running, pid $(cat /var/run/bthcid.pid)"
}
messages() {	# the bthcid lines of syslog since the step started
	tail -n +"$1" /var/adm/messages | grep bthcid
}

case $step in
up)
	if unit_up; then
		btconfig $UNIT
		exit 0
	fi
	modinfo | egrep ' (bluetooth|bth4) '
	btattach -a -f -i $SPEED bcm43xx $TTY $SPEED > $RUN-btattach.log 2>&1 &
	echo $! > $RUN.btattach.pid
	i=0
	while [ $i -lt 15 ] && ! btconfig $UNIT > /dev/null 2>&1; do
		sleep 1
		i=$((i + 1))
	done
	cat $RUN-btattach.log
	btconfig $UNIT up || exit 1
	# page scan: paired devices (a keyboard woken by a key) connect to us
	btconfig $UNIT pscan || exit 1
	btconfig -v $UNIT
	;;
scan)
	unit_up || { echo "$UNIT is not up: $0 up"; exit 1; }
	btconfig $UNIT inquiry 2>&1 | tee $RUN-scan.log
	;;
sdp)
	need_addr
	btdevctl -d $UNIT -a "$addr" -s HID -q 2>&1 | tee $RUN-sdp.log
	echo "--- /var/db/btdevctl.plist"
	cat /var/db/btdevctl.plist
	;;
pair|ssp)
	need_addr
	start=$(($(wc -l < /var/adm/messages) + 1))
	if [ $step = ssp ]; then
		start_bthcid -S
		echo "Pairing with Secure Simple Pairing: when a PASSKEY shows"
		echo "here, type it on the device and press Enter."
		( i=0; while [ $i -lt 60 ]; do
			if [ -f /var/run/bthcid.passkey ]; then
				echo "*** PASSKEY: $(cat /var/run/bthcid.passkey)"
				break
			fi
			sleep 1; i=$((i + 1))
		done ) &
		watch=$!
		btpin -P -d $UNIT -a "$addr" -p 0000 2>&1 | tee $RUN-$step.log
		kill $watch 2>/dev/null
	else
		start_bthcid
		echo "Legacy pairing: type the PIN below on the device, then"
		echo "press Enter on it."
		btpin -P -d $UNIT -a "$addr" -r -l 6 2>&1 | tee $RUN-$step.log
	fi
	echo "--- bthcid"
	messages $start
	echo "--- /var/db/bthcid.keys"
	[ -f /var/db/bthcid.keys ] && sed 's/<data>.*</<data>(key)</' \
	    /var/db/bthcid.keys
	;;
dump)
	need_addr
	[ -f /var/run/bthcid.pid ] || start_bthcid
	$T/bt-hid-dump -s 60 "$addr" 2>&1 | tee $RUN-dump.log
	;;
attach)
	need_addr
	[ -f /var/run/bthcid.pid ] || start_bthcid
	start=$(($(wc -l < /var/adm/messages) + 1))
	ls -l /devices/pseudo/bthub@0:bthub || { echo "no bthub node"; exit 1; }
	btdevctl -A -d $UNIT -a "$addr" -s HID 2>&1 | tee $RUN-attach.log
	sleep 5
	echo "--- kernel"
	tail -n +"$start" /var/adm/messages | egrep 'bthid|bthub|usbkbm|conskbd'
	modinfo | egrep ' (bthub|bthid|usbkbm|usbms|hidparser) '
	prtconf -D /devices/pseudo/bthub@0 2>&1
	ls -l /devices/pseudo/bthub@0/ 2>&1
	echo "Type on the keyboard now: the keys go to the console and X."
	;;
detach)
	need_addr
	btdevctl -D -d $UNIT -a "$addr" -s HID 2>&1 | tee $RUN-detach.log
	prtconf -D /devices/pseudo/bthub@0 2>&1
	;;
down)
	if [ "$(svcs -H -o state system/bluetooth 2>/dev/null)" = online ]; then
		echo "svc:/system/bluetooth runs them: svcadm disable system/bluetooth"
		exit 1
	fi
	stop_pidfile /var/run/bthcid.pid
	stop_pidfile $RUN.btattach.pid
	;;
*)
	sed -n '/^# bt-m2-test.sh/,/^# Logs/p' "$0" | sed 's/^# \{0,1\}//'
	exit 1
	;;
esac
