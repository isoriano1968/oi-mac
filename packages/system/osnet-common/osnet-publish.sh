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

# osnet-publish.sh - publish the transformed manifests of an osnet recipe
# (oi-publish.mk: gmake publish, gmake publish-rest), x86 and SPARC alike.
#
#   osnet-publish.sh [-r] REPO GATE OVERLAY MANIFEST...
#
# Each MANIFEST (NAME.p5m, its files in NAME.dir) goes through GATE
# (tools/oi-manifest-gate.sh; OI_GATE_SKIP from the environment), then
# pkgsend with OVERLAY and NAME.dir as the file sources.  REPO must exist.
# -r: skip the manifests whose name@version REPO already has (the gate
# would refuse them), so an interrupted publish goes on where it stopped.
# Without -r the first such manifest stops the run.
set -u
rest=0
[ "${1:-}" = -r ] && { rest=1; shift; }
[ $# -ge 4 ] || { sed -n 19,27p "$0"; exit 2; }
repo=$1 gate=$2 overlay=$3; shift 3
[ -d "$repo" ] || { echo "no repository $repo (pkgrepo create it first)" >&2; exit 1; }
[ -x "$gate" ] || { echo "no gate $gate" >&2; exit 1; }

n=0 skipped=0
for m in "$@"; do
	if [ $rest = 1 ]; then
		f=$(sed -n 's/^set name=pkg.fmri value=\([^ ]*\).*/\1/p' "$m" | head -1)
		f=${f#pkg:}
		case $f in //*) f=${f#//}; f=${f#*/} ;; /*) f=${f#/} ;; esac
		name=${f%%@*} ver=${f#*@}; ver=${ver%%:*}; ver=${ver/,5.11/}
		if /usr/bin/pkgrepo list -H -s "$repo" "$name@$ver" >/dev/null 2>&1; then
			skipped=$((skipped + 1))
			continue
		fi
	fi
	"$gate" "$repo" "$m" "$overlay" "${m%.p5m}.dir" || exit 1
	/usr/bin/pkgsend -s "$repo" publish -d "$overlay" -d "${m%.p5m}.dir" \
	    --fmri-in-manifest "$m" || exit 1
	n=$((n + 1))
done
/usr/bin/pkgrepo refresh -s "$repo" || exit 1
echo "osnet-publish: $n published, $skipped already in $repo"
