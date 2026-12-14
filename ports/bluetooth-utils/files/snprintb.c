/*
 * This file and its contents are supplied under the terms of the
 * Common Development and Distribution License ("CDDL"), version 1.0.
 * You may only use this file in accordance with the terms of version
 * 1.0 of the CDDL.
 *
 * A full copy of the text of the CDDL should have accompanied this
 * source.  A copy of the CDDL is also available via the Internet at
 * http://www.illumos.org/license/CDDL.
 */

/*
 * Copyright 2026 isoriano1968
 */

/*
 * snprintb(3) of NetBSD's libutil, the old format only: the first byte is
 * the number base (8, 10 or 16), then for each bit its number (1 = the
 * lowest) followed by its name.  "0x3<UP,RUNNING>".  The new format
 * ("\177...") is not used by the Bluetooth programs.
 */

#include <sys/cdefs.h>
#include <stdio.h>
#include <string.h>

int
snprintb(char *buf, size_t len, const char *fmt, uint64_t val)
{
	const char *f = fmt + 1;
	size_t n;
	int any = 0;

	switch (fmt[0]) {
	case 8:
		n = snprintf(buf, len, "%#llo", (unsigned long long)val);
		break;
	case 10:
		n = snprintf(buf, len, "%llu", (unsigned long long)val);
		break;
	default:
		n = snprintf(buf, len, "%#llx", (unsigned long long)val);
		break;
	}

	while (*f != '\0') {
		int bit = (unsigned char)*f++;
		const char *name = f;
		size_t nlen;

		while (*f > ' ')
			f++;
		nlen = f - name;
		if (bit < 1 || bit > 64 || (val & ((uint64_t)1 << (bit - 1))) == 0)
			continue;
		n += snprintf(n < len ? buf + n : NULL, n < len ? len - n : 0,
		    "%c%.*s", any ? ',' : '<', (int)nlen, name);
		any = 1;
	}
	if (any)
		n += snprintf(n < len ? buf + n : NULL, n < len ? len - n : 0,
		    ">");
	return ((int)n);
}
