#!/usr/bin/bash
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

# sparc-build-chroot.sh - run a command as the calling user inside the T4's
# build boot environment (gcc 10, onbld, OpenJDK 11, Perl 5.42, Python 3.9
# and 3.14), so the T4's running root stays free of build tools.
#
#   sparc-build-chroot.sh [-b BE] [-m MOUNTPOINT] [-k] DIR COMMAND...
#
# Mounts BE (default sparc-build) at MOUNTPOINT (default /a/BE) unless it is
# mounted there already, loopback-mounts /export/home, /dev and /devices,
# mounts proc and fd (without proc digest fails, without /dev curl, without
# fd python), runs COMMAND in DIR (a path under /export/home) with nice 10,
# and unmounts everything it mounted itself unless -k is given.  Never
# activates the BE and never reboots.
set -u
be=sparc-build mp= keep=0
while getopts b:m:k o; do
	case $o in
	b) be=$OPTARG;; m) mp=$OPTARG;; k) keep=1;;
	*) sed -n 18,27p "$0"; exit 2;;
	esac
done
shift $((OPTIND - 1))
[ $# -ge 2 ] || { sed -n 18,27p "$0"; exit 2; }
dir=$1; shift
mp=${mp:-/a/$be}
case $dir in /export/home/*) ;; *) echo "DIR must be under /export/home" >&2; exit 2;; esac

mounted=()
cleanup() {
	[ $keep = 1 ] && return
	local i
	for ((i = ${#mounted[@]} - 1; i >= 0; i--)); do
		if [ "${mounted[i]}" = BE ]; then
			pfexec /usr/sbin/beadm unmount "$be"
		else
			pfexec /usr/sbin/umount "${mounted[i]}"
		fi
	done
}
trap cleanup EXIT

if ! /usr/sbin/mount -p | /usr/bin/awk -v m="$mp" '$3 == m {f=1} END {exit !f}'; then
	pfexec /usr/sbin/beadm mount "$be" "$mp" || exit 1
	mounted+=(BE)
fi
mnt() {	# TYPE SPECIAL DIR
	/usr/sbin/mount -p | /usr/bin/awk -v m="$3" '$3 == m {f=1} END {exit !f}' &&
	    return 0
	pfexec /usr/sbin/mount -F "$1" "$2" "$3" || exit 1
	mounted+=("$3")
}
mnt lofs /export/home "$mp/export/home"
mnt lofs /dev "$mp/dev"
mnt lofs /devices "$mp/devices"
mnt proc proc "$mp/proc"
mnt fd fd "$mp/dev/fd"

user=$(/usr/bin/id -un)
cmd=$(printf '%q ' "$@")
pfexec /usr/sbin/chroot "$mp" /usr/bin/su "$user" -c \
    "cd $(printf '%q' "$dir") && exec /usr/bin/nice -n 10 /usr/bin/bash -c $(printf '%q' "$cmd")"
