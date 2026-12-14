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
 * socketmod/bluetooth: NetBSD's netbt protocol core (HCI units and links,
 * L2CAP, SCO) and AF_BLUETOOTH sockets (bt_sock.c) as one illumos socket
 * module.  Transport drivers (bth4 for UARTs, later ubt for USB) depend
 * on it (-N socketmod/bluetooth) and register units with
 * hci_attach_pcb(); the HID driver is its other in-kernel user.
 *
 * The RFCOMM session lists that hci_ioctl.c reports are defined here
 * until rfcomm joins the module (M2).
 */

#include <sys/modctl.h>
#include <sys/socket_proto.h>
#include <netbt/bluetooth.h>
#include <netbt/hci.h>
#include <netbt/l2cap.h>
#include <netbt/rfcomm.h>

/* until rfcomm: no sessions */
struct rfcomm_session_list rfcomm_session_active =
    LIST_HEAD_INITIALIZER(rfcomm_session_active);
struct rfcomm_session_list rfcomm_session_listen =
    LIST_HEAD_INITIALIZER(rfcomm_session_listen);

extern smod_reg_t bt_smod_info;

static struct modlsockmod bt_modlsockmod = {
	&mod_sockmodops, "Bluetooth (NetBSD netbt)", &bt_smod_info
};

static struct modlinkage bt_modlinkage = {
	MODREV_1, { &bt_modlsockmod, NULL }
};

int
_init(void)
{
	int err;

	if ((err = bt_core_init()) != 0)
		return (err);
	l2cap_init();
	hci_init();		/* the unprivileged HCI access policy */
	if ((err = mod_install(&bt_modlinkage)) != 0) {
		kauth_unlisten_scope(NULL);
		pool_destroy(&l2cap_pdu_pool);
		pool_destroy(&l2cap_req_pool);
		bt_core_fini();
	}
	return (err);
}

/*
 * Unloadable only when no transport is attached (they depend on us, so
 * the module framework keeps us loaded while one is) and no socket is
 * open (sockfs holds a reference on the module for each).
 */
int
_fini(void)
{
	int err;

	if (!SIMPLEQ_EMPTY(&hci_unit_list))
		return (EBUSY);
	if ((err = mod_remove(&bt_modlinkage)) != 0)
		return (err);
	kauth_unlisten_scope(NULL);
	/* l2cap_init's pools (NetBSD never unloads netbt) */
	pool_destroy(&l2cap_pdu_pool);
	pool_destroy(&l2cap_req_pool);
	bt_core_fini();
	return (0);
}

int
_info(struct modinfo *mi)
{
	return (mod_info(&bt_modlinkage, mi));
}
