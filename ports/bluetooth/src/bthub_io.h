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
 * <netbt/bthub_io.h>: attaching and detaching a remote Bluetooth device
 * (/devices/pseudo/bthub@0:bthub, from btdevctl(8)).  NetBSD sends a proplib dictionary
 * (BTDEV_ATTACH with a struct plistref); illumos takes the same
 * properties in one fixed structure, so the kernel parses no XML.
 */

#ifndef _NETBT_BTHUB_IO_H
#define	_NETBT_BTHUB_IO_H

#include <sys/types.h>
#ifdef BTHUB_IO_BDADDR
/* bthub itself: netbt's bdaddr_t without netbt's kernel headers */
typedef struct {
	uint8_t	b[6];
} __attribute__((__packed__)) bdaddr_t;
#else
#include <netbt/bluetooth.h>
#endif

#ifdef	__cplusplus
extern "C" {
#endif

/*
 * The devfs path: the node is fixed (bthub.conf: instance 0 under
 * pseudo), so no /dev link, and no devlink.tab entry, is needed.
 */
#define	BTHUB_PATH		"/devices/pseudo/bthub@0:bthub"

#define	BTHUB_IOC		('b' << 8)
#define	BTHUB_ATTACH		(BTHUB_IOC | 14)	/* struct bthub_dev */
#define	BTHUB_DETACH		(BTHUB_IOC | 15)	/* struct bthub_dev */

#define	BTHUB_VERSION		1
#define	BTHUB_DESC_MAX		4096	/* HID report descriptor bytes */

/* bd_type */
#define	BTHUB_TYPE_HID		1	/* bthidev: bthid(4D) */
#define	BTHUB_TYPE_SCO		2	/* btsco (not yet) */

/* bd_mode: the link mode the connection must keep */
#define	BTHUB_MODE_NONE		0
#define	BTHUB_MODE_AUTH		1
#define	BTHUB_MODE_ENCRYPT	2
#define	BTHUB_MODE_SECURE	3

/* bd_flags */
#define	BTHUB_F_VENDOR		0x01	/* bd_vendor/bd_product are set */
#define	BTHUB_F_RECONNECT	0x02	/* HID: the device reconnects */
#define	BTHUB_F_LISTEN		0x04	/* SCO: listen (hands free) */

struct bthub_dev {
	uint32_t	bd_version;		/* BTHUB_VERSION */
	uint32_t	bd_type;		/* BTHUB_TYPE_* */
	bdaddr_t	bd_laddr;		/* the local controller */
	bdaddr_t	bd_raddr;		/* the device */
	uint32_t	bd_mode;		/* BTHUB_MODE_* */
	uint32_t	bd_flags;		/* BTHUB_F_* */
	uint16_t	bd_vendor;		/* PnP vendor id */
	uint16_t	bd_product;		/* PnP product id */
	int32_t		bd_ctl_psm;		/* HID control PSM */
	int32_t		bd_int_psm;		/* HID interrupt PSM */
	int32_t		bd_channel;		/* SCO: RFCOMM channel */
	char		bd_service[16];		/* "HID", "HSET", "HF" */
	uint32_t	bd_desclen;		/* HID descriptor length */
	uint64_t	bd_desc;		/* user address of it */
};

#ifdef	__cplusplus
}
#endif

#endif	/* _NETBT_BTHUB_IO_H */
