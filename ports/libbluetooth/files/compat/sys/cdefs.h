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
 * Build-time only: the <sys/cdefs.h> macros the NetBSD Bluetooth
 * programs use, which illumos has no header for.  Not installed.
 */

#ifndef _BT_COMPAT_SYS_CDEFS_H
#define	_BT_COMPAT_SYS_CDEFS_H

#include <stdint.h>
#include <stddef.h>

#define	__RCSID(s)		struct __hack
#define	__COPYRIGHT(s)		struct __hack
#define	__KERNEL_RCSID(n, s)	struct __hack
#ifndef __BEGIN_DECLS
#ifdef __cplusplus
#define	__BEGIN_DECLS		extern "C" {
#define	__END_DECLS		}
#else
#define	__BEGIN_DECLS
#define	__END_DECLS
#endif
#endif
#ifndef __packed
#define	__packed		__attribute__((__packed__))
#endif
#ifndef __dead
#define	__dead			__attribute__((__noreturn__))
#endif
#ifndef __unused
#define	__unused		__attribute__((__unused__))
#endif
#ifndef __printflike
#define	__printflike(f, a)	__attribute__((__format__(__printf__, f, a)))
#endif
#define	__arraycount(a)		(sizeof (a) / sizeof ((a)[0]))
#define	__UNCONST(a)		((void *)(unsigned long)(const void *)(a))

/* bit fields (NetBSD <sys/cdefs.h>) */
#define	__BIT(n)		((uintmax_t)1 << (n))
#define	__BITS(m, n)		\
	((__BIT((m) > (n) ? (m) : (n)) << 1) - __BIT((m) < (n) ? (m) : (n)))
#define	__LOWEST_SET_BIT(mask)	((((mask) - 1) & (mask)) ^ (mask))
#define	__SHIFTOUT(x, mask)	(((x) & (mask)) / __LOWEST_SET_BIT(mask))
#define	__SHIFTIN(x, mask)	((x) * __LOWEST_SET_BIT(mask))

/* NetBSD libutil's snprintb(3), the old ("\20...") format: compat/snprintb.c */
int	snprintb(char *, size_t, const char *, uint64_t);

#endif	/* _BT_COMPAT_SYS_CDEFS_H */
