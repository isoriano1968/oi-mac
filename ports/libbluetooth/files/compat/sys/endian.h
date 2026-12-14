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
 * Build-time only: NetBSD's <sys/endian.h>, illumos' <endian.h> plus the
 * byte-stream encoders and decoders (le16dec, ...).  Not installed.
 */

#ifndef _BT_COMPAT_SYS_ENDIAN_H
#define	_BT_COMPAT_SYS_ENDIAN_H

#include <sys/types.h>
#include <endian.h>

static inline uint16_t
le16dec(const void *p)
{
	const uint8_t *b = p;

	return ((uint16_t)(b[0] | (b[1] << 8)));
}

static inline uint32_t
le32dec(const void *p)
{
	const uint8_t *b = p;

	return ((uint32_t)b[0] | ((uint32_t)b[1] << 8) |
	    ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24));
}

static inline uint16_t
be16dec(const void *p)
{
	const uint8_t *b = p;

	return ((uint16_t)((b[0] << 8) | b[1]));
}

static inline uint32_t
be32dec(const void *p)
{
	const uint8_t *b = p;

	return (((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
	    ((uint32_t)b[2] << 8) | (uint32_t)b[3]);
}

static inline uint64_t
be64dec(const void *p)
{
	const uint8_t *b = p;

	return (((uint64_t)be32dec(b) << 32) | be32dec(b + 4));
}

static inline void
le16enc(void *p, uint16_t v)
{
	uint8_t *b = p;

	b[0] = v & 0xff;
	b[1] = v >> 8;
}

static inline void
le32enc(void *p, uint32_t v)
{
	uint8_t *b = p;

	b[0] = v & 0xff;
	b[1] = (v >> 8) & 0xff;
	b[2] = (v >> 16) & 0xff;
	b[3] = v >> 24;
}

static inline void
be16enc(void *p, uint16_t v)
{
	uint8_t *b = p;

	b[0] = v >> 8;
	b[1] = v & 0xff;
}

static inline void
be32enc(void *p, uint32_t v)
{
	uint8_t *b = p;

	b[0] = v >> 24;
	b[1] = (v >> 16) & 0xff;
	b[2] = (v >> 8) & 0xff;
	b[3] = v & 0xff;
}

static inline void
be64enc(void *p, uint64_t v)
{
	uint8_t *b = p;

	be32enc(b, (uint32_t)(v >> 32));
	be32enc(b + 4, (uint32_t)v);
}

#endif	/* _BT_COMPAT_SYS_ENDIAN_H */
