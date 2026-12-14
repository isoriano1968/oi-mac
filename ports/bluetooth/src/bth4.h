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
 * bth4: the STREAMS module for Bluetooth controllers on a serial port
 * (HCI UART transport, "H4").  Pushed on the tty of the controller:
 *
 *	fd = open("/dev/term/...", O_RDWR | O_NOCTTY);
 *	(termios: speed, raw, CRTSCTS)
 *	ioctl(fd, I_PUSH, "bth4");
 *	ioctl(fd, I_STR, BTH4_POWER 1)	the controller's power (ACPI)
 *	(vendor setup in raw mode: write/read HCI packets on fd)
 *	ioctl(fd, I_STR, BTH4_ATTACH)	-> "bth4_0": an HCI unit of netbt
 *	(keep fd open: closing it detaches the unit)
 *
 * Until BTH4_ATTACH the module passes data through unchanged.
 */

#ifndef _BTH4_H
#define	_BTH4_H

#include <sys/types.h>

#define	BTH4_MODNAME	"bth4"

#define	BTH4_IOC	('H' << 8)
/* attach an HCI unit; returns its name (struct bth4_attach) */
#define	BTH4_ATTACH	(BTH4_IOC | 1)
/* power: int, 1 = on, 0 = off (ACPI BTPU/BTPD/BTLP on Apple Macs) */
#define	BTH4_POWER	(BTH4_IOC | 2)

#define	BTH4_NAMELEN	16

struct bth4_attach {
	char		ba_name[BTH4_NAMELEN];	/* out: "bth4_0" */
	uint32_t	ba_flags;		/* in: hci_attach flags (0) */
};

#endif	/* _BTH4_H */
