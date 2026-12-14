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
 * <netbt/bt_uuid.h>: the DCE uuid_t of NetBSD's <uuid.h> (fields, not
 * illumos' uchar_t[16] of <uuid/uuid.h>), which the SDP interface of
 * libbluetooth (<sdp.h>) uses, and the uuid(3) functions it needs.  Do
 * not include it together with <uuid/uuid.h>.
 */

#ifndef _NETBT_BT_UUID_H
#define	_NETBT_BT_UUID_H

#include <stdint.h>
#include <string.h>

#ifdef	__cplusplus
extern "C" {
#endif

struct uuid {
	uint32_t	time_low;
	uint16_t	time_mid;
	uint16_t	time_hi_and_version;
	uint8_t		clock_seq_hi_and_reserved;
	uint8_t		clock_seq_low;
	uint8_t		node[6];
};
typedef struct uuid uuid_t;

#define	uuid_s_ok	0

static inline int
uuid_equal(const uuid_t *a, const uuid_t *b, uint32_t *status)
{
	if (status != NULL)
		*status = uuid_s_ok;
	return (a->time_low == b->time_low && a->time_mid == b->time_mid &&
	    a->time_hi_and_version == b->time_hi_and_version &&
	    a->clock_seq_hi_and_reserved == b->clock_seq_hi_and_reserved &&
	    a->clock_seq_low == b->clock_seq_low &&
	    memcmp(a->node, b->node, sizeof (a->node)) == 0);
}

static inline void
uuid_enc_be(void *buf, const uuid_t *u)
{
	uint8_t *p = buf;

	p[0] = u->time_low >> 24;
	p[1] = u->time_low >> 16;
	p[2] = u->time_low >> 8;
	p[3] = u->time_low;
	p[4] = u->time_mid >> 8;
	p[5] = u->time_mid;
	p[6] = u->time_hi_and_version >> 8;
	p[7] = u->time_hi_and_version;
	p[8] = u->clock_seq_hi_and_reserved;
	p[9] = u->clock_seq_low;
	memcpy(p + 10, u->node, sizeof (u->node));
}

static inline void
uuid_dec_be(const void *buf, uuid_t *u)
{
	const uint8_t *p = buf;

	u->time_low = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
	    (uint32_t)p[2] << 8 | p[3];
	u->time_mid = (uint16_t)(p[4] << 8 | p[5]);
	u->time_hi_and_version = (uint16_t)(p[6] << 8 | p[7]);
	u->clock_seq_hi_and_reserved = p[8];
	u->clock_seq_low = p[9];
	memcpy(u->node, p + 10, sizeof (u->node));
}

#ifdef	__cplusplus
}
#endif

#endif	/* _NETBT_BT_UUID_H */
