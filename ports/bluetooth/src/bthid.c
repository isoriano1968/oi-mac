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
 * bthid: a Bluetooth HID device (keyboard, mouse) as the console and X
 * see a USB one.  A child of bthub (bthid@<bdaddr>, its properties from
 * btdevctl(8)), it keeps the HID control and interrupt L2CAP channels
 * to the device as NetBSD's bthidev(4) does (connect at attach unless
 * the device reconnects itself, listen for its reconnects, retry), and
 * offers the upper interface of the USB hid(4D) driver, so usbkbm or
 * usbms is pushed on it and DACF links it under conskbd or consms:
 *
 *	up	M_DATA: an input report, report id first (if the
 *		descriptor has ids); M_CTL HID_CONNECT_EVENT and
 *		HID_DISCONNECT_EVENT as the link comes and goes
 *	down	M_CTL HID_GET_PARSER_HANDLE (the descriptor parsed by
 *		misc/hidparser), HID_GET_VID_PID, HID_SET_REPORT (an
 *		output report, the LEDs: DATA|OUTPUT on the interrupt
 *		channel), HID_OPEN/CLOSE_POLLED_INPUT (accepted, with
 *		polled routines that never return a key: there is no
 *		polled input over Bluetooth, see bthid_polled_read)
 *
 * The Apple Magic Mouse 2 (05ac:0269) is a mouse whose surface is a
 * multitouch sensor; its own descriptor offers only buttons and motion.
 * bthid switches it to its touch reports and turns them into a standard
 * mouse report for usbms: see "Magic Mouse 2" below.
 *
 * Minors per instance: 2n "keyboard"/"mouse" (DDI_PSEUDO), 2n+1
 * "internal_keyboard"/"internal_mouse" (for DACF, bthid:internal_*).
 *
 * Locking: netbt's bt_lock covers the channels and the connection state;
 * netbt calls the btproto callbacks with it held.  bh_lock (taken after
 * bt_lock) covers the open stream.  Input goes on the read queue with
 * putq() and up from the service routine, never with bt_lock held.
 */

#include "bt_compat.h"
#include <sys/modctl.h>
#include <sys/conf.h>
#include <sys/stat.h>
#include <sys/ddi.h>
#include <sys/sunddi.h>
#include <sys/stream.h>
#include <sys/stropts.h>
#include <sys/strsun.h>
#include <sys/usb/clients/hid/hid.h>
#include <sys/usb/clients/hid/hid_polled.h>
#include <sys/usb/clients/hidparser/hidparser.h>
#include <sys/usb/clients/hidparser/hid_parser_driver.h>
#include <netbt/bluetooth.h>
#include <netbt/l2cap.h>
#include "bthub_io.h"

/* not in <sys/sunddi.h>; hid(4D) declares it the same way */
extern int ddi_create_internal_pathname(dev_info_t *, char *, int, minor_t);

/* the HID protocol header byte (NetBSD <dev/bluetooth/bthid.h>) */
#define	BTHID_TYPE(b)		(((b) & 0xf0) >> 4)
#define	BTHID_PARAM(b)		((b) & 0x0f)
#define	BTHID_HANDSHAKE		0x0
#define	BTHID_CONTROL		0x1
#define	BTHID_DATA		0xa
#define	BTHID_DATA_INPUT	1
#define	BTHID_DATA_OUTPUT	2
#define	BTHID_CONTROL_UNPLUG	5
#define	BTHID_SET_REPORT	0x5
#define	BTHID_REPORT_FEATURE	3

/* connection states and flags, as bthidev */
#define	BTHID_CLOSED		0
#define	BTHID_WAIT_CTL		1
#define	BTHID_WAIT_INT		2
#define	BTHID_OPEN		3

#define	BTHID_F_RECONNECT	0x01	/* we reconnect after link loss */
#define	BTHID_F_CONNECTING	0x02	/* we are connecting */

#define	BTHID_RETRY_INTERVAL	5	/* seconds, doubled up to ... */
#define	BTHID_RETRY_MAX		60	/* ... this */
/*
 * After a refusal, wait out netbt's ACL expiry (hci_acl_expiry, 10 s)
 * so the idle baseband link drops before we page again: a device that
 * still holds stale channels (the Magic Keyboard answers "no resources"
 * to every new one) only forgets them with the link.
 */
#define	BTHID_RETRY_REFUSED	15
#define	BTHID_REPORT_MAX	64

/* the Magic Mouse 2 (see "Magic Mouse 2" below) */
#define	BTHID_APPLE		0x05ac
#define	BTHID_APPLE_MM2		0x0269
#define	BTHID_MM_REPORT		0x12
#define	BTHID_MM_HDR		14	/* with the id */
#define	BTHID_MM_PLAIN		8	/* before touch mode */
#define	BTHID_MM_TOUCH		8
#define	BTHID_MM_REPORT_MAX	(BTHID_MM_HDR + 16 * BTHID_MM_TOUCH)
#define	BTHID_MM_PHASE_TOUCH	4
#define	BTHID_MM_OFF		0
#define	BTHID_MM_ASKED		1
#define	BTHID_MM_ON		2
#define	BTHID_MM_TRIES		5	/* touch mode requests per link */
#define	BTHID_MM_RETRY		2	/* seconds without touch reports */
#define	BTHID_MM_OUT_ID		1

#define	BTHID_MINOR_INTERNAL	1
#define	BTHID_MINOR(inst, i)	(((inst) << 1) | (i))
#define	BTHID_INST(m)		((m) >> 1)

typedef struct bthid {
	dev_info_t		*bh_dip;
	int			bh_inst;
	hid_polled_input_callback_t bh_polled;	/* for usbkbm/usbms */
	char			bh_name[16];	/* bthid0 */

	/* from bthub */
	bdaddr_t		bh_laddr;
	bdaddr_t		bh_raddr;
	int			bh_ctlpsm;
	int			bh_intpsm;
	hid_vid_pid_t		bh_vidpid;
	uchar_t			*bh_desc;
	uint_t			bh_desclen;

	/* the parsed descriptor for usbkbm/usbms */
	usb_hid_descr_t		bh_hdesc;
	hidparser_handle_t	bh_parser;
	const char		*bh_role;	/* "keyboard", "mouse" */

	/* bt_lock */
	struct sockopt		bh_mode;	/* SO_L2CAP_LM */
	struct l2cap_channel	*bh_ctl;
	struct l2cap_channel	*bh_int;
	struct l2cap_channel	*bh_ctl_l;	/* listening */
	struct l2cap_channel	*bh_int_l;
	int			bh_state;
	int			bh_flags;
	int			bh_attempts;
	bool			bh_dying;
	timeout_id_t		bh_tid;
	ddi_taskq_t		*bh_tq;

	/* bh_lock */
	kmutex_t		bh_lock;
	queue_t			*bh_rq;		/* the open stream */

	/* Magic Mouse 2 (bt_lock) */
	bool			bh_mm;		/* this is one */
	int			bh_mm_mode;	/* BTHID_MM_* */
	int			bh_mm_tries;	/* touch mode requests */
	clock_t			bh_mm_sent;	/* lbolt of the last one */
	uint_t			bh_mm_buttons;	/* last buttons sent up */
	uint16_t		bh_mm_scroll;	/* scrolling touch ids */
	int			bh_mm_remv;	/* scroll remainders */
	int			bh_mm_remh;
	int16_t			bh_mm_x[16];	/* per touch id: last or */
	int16_t			bh_mm_y[16];	/* start position */
} bthid_t;

static void		*bthid_state;

static void bthid_connect(bthid_t *);
static void bthid_schedule(bthid_t *, int);
static void bthid_mm_enable(bthid_t *);
static void bthid_mm_input(bthid_t *, const uint8_t *, int);
static const struct btproto bthid_ctl_proto;
static const struct btproto bthid_int_proto;

/*
 * ------------------------------------------------------------------
 * up: to the stream
 * ------------------------------------------------------------------
 */

/* queue mp for the reader; bt_lock may be held */
static void
bthid_up(bthid_t *bh, mblk_t *mp)
{
	mutex_enter(&bh->bh_lock);
	if (bh->bh_rq == NULL || putq(bh->bh_rq, mp) == 0)
		freemsg(mp);
	mutex_exit(&bh->bh_lock);
}

static void
bthid_up_event(bthid_t *bh, int cmd)
{
	struct iocblk *iocp;
	mblk_t *mp;

	if ((mp = allocb(sizeof (*iocp), BPRI_HI)) == NULL)
		return;
	DB_TYPE(mp) = M_CTL;
	iocp = (struct iocblk *)mp->b_rptr;
	bzero(iocp, sizeof (*iocp));
	iocp->ioc_cmd = cmd;
	mp->b_wptr += sizeof (*iocp);
	bthid_up(bh, mp);
}

static int
bthid_rsrv(queue_t *q)
{
	mblk_t *mp;

	while ((mp = getq(q)) != NULL) {
		if (DB_TYPE(mp) == M_DATA && !canputnext(q)) {
			(void) putbq(q, mp);
			break;
		}
		putnext(q, mp);
	}
	return (0);
}

/*
 * ------------------------------------------------------------------
 * the L2CAP channels (bt_lock held in every callback)
 * ------------------------------------------------------------------
 */

static void
bthid_connecting(void *arg)
{
}

static void
bthid_complete(void *arg, int count)
{
}

static void
bthid_ctl_connected(void *arg)
{
	bthid_t *bh = arg;
	struct sockaddr_bt sa;
	int err;

	if (bh->bh_state != BTHID_WAIT_CTL)
		return;
	if (bh->bh_flags & BTHID_F_CONNECTING) {
		/* our connect: the interrupt channel next */
		if ((err = l2cap_attach_pcb(&bh->bh_int, &bthid_int_proto,
		    bh)) != 0)
			goto fail;
		if ((err = l2cap_setopt(bh->bh_int, &bh->bh_mode)) != 0)
			goto fail;
		bzero(&sa, sizeof (sa));
		sa.bt_len = sizeof (sa);
		sa.bt_family = AF_BLUETOOTH;
		bdaddr_copy(&sa.bt_bdaddr, &bh->bh_laddr);
		if ((err = l2cap_bind_pcb(bh->bh_int, &sa)) != 0)
			goto fail;
		sa.bt_psm = bh->bh_intpsm;
		bdaddr_copy(&sa.bt_bdaddr, &bh->bh_raddr);
		if ((err = l2cap_connect_pcb(bh->bh_int, &sa)) != 0)
			goto fail;
	}
	bh->bh_state = BTHID_WAIT_INT;
	return;
fail:
	cmn_err(CE_WARN, "%s: interrupt channel failed (%d)", bh->bh_name,
	    err);
	if (bh->bh_int != NULL)
		l2cap_detach_pcb(&bh->bh_int);
	l2cap_disconnect_pcb(bh->bh_ctl, 0);
}

static void
bthid_int_connected(void *arg)
{
	bthid_t *bh = arg;

	if (bh->bh_state != BTHID_WAIT_INT)
		return;
	bh->bh_attempts = 0;
	bh->bh_flags &= ~BTHID_F_CONNECTING;
	bh->bh_state = BTHID_OPEN;
	cmn_err(CE_NOTE, "%s: connected (%s)", bh->bh_name, bh->bh_role);
	bthid_up_event(bh, HID_CONNECT_EVENT);
	if (bh->bh_mm) {
		/* touch mode is lost with the link: ask again, in a moment */
		bh->bh_mm_mode = BTHID_MM_OFF;
		bh->bh_mm_tries = 0;
		bh->bh_mm_scroll = 0;
		bh->bh_mm_buttons = 0;
		bthid_schedule(bh, 1);
	}
}

/* the wait before the next connect: backoff, longer after a refusal */
static int
bthid_retry_delay(bthid_t *bh, int err)
{
	int secs = BTHID_RETRY_INTERVAL;
	int n;

	if (err == ECONNREFUSED)
		return (BTHID_RETRY_REFUSED);
	for (n = 1; n < bh->bh_attempts && secs < BTHID_RETRY_MAX; n++)
		secs *= 2;
	return (MIN(secs, BTHID_RETRY_MAX));
}

/* one channel is gone: wait for the other, then retry or listen */
static void
bthid_lost(bthid_t *bh, int err)
{
	if (bh->bh_state == BTHID_OPEN)
		bthid_up_event(bh, HID_DISCONNECT_EVENT);
	bh->bh_state = BTHID_CLOSED;
	if (bh->bh_ctl == NULL && bh->bh_int == NULL) {
		cmn_err(CE_NOTE, "%s: disconnected (%d)", bh->bh_name, err);
		bh->bh_flags &= ~BTHID_F_CONNECTING;
		if (bh->bh_flags & BTHID_F_RECONNECT)
			bthid_schedule(bh, bthid_retry_delay(bh, err));
		else
			bh->bh_state = BTHID_WAIT_CTL;
	} else {
		/* the other channel should close as well; else force it */
		bthid_schedule(bh, 1);
	}
}

static void
bthid_ctl_disconnected(void *arg, int err)
{
	bthid_t *bh = arg;

	if (bh->bh_ctl != NULL)
		l2cap_detach_pcb(&bh->bh_ctl);
	bthid_lost(bh, err);
}

static void
bthid_int_disconnected(void *arg, int err)
{
	bthid_t *bh = arg;

	if (bh->bh_int != NULL)
		l2cap_detach_pcb(&bh->bh_int);
	bthid_lost(bh, err);
}

/* the device connects to us (after it slept) */
static void *
bthid_ctl_newconn(void *arg, struct sockaddr_bt *laddr,
    struct sockaddr_bt *raddr)
{
	bthid_t *bh = arg;

	if (!bdaddr_same(&raddr->bt_bdaddr, &bh->bh_raddr) ||
	    (bh->bh_flags & BTHID_F_CONNECTING) || bh->bh_dying ||
	    (bh->bh_state != BTHID_WAIT_CTL &&
	    bh->bh_state != BTHID_CLOSED) || bh->bh_ctl != NULL ||
	    bh->bh_int != NULL)
		return (NULL);
	/* between our retries too: the device was faster */
	if (l2cap_attach_pcb(&bh->bh_ctl, &bthid_ctl_proto, bh) == 0)
		bh->bh_state = BTHID_WAIT_CTL;
	return (bh->bh_ctl);
}

static void *
bthid_int_newconn(void *arg, struct sockaddr_bt *laddr,
    struct sockaddr_bt *raddr)
{
	bthid_t *bh = arg;

	if (!bdaddr_same(&raddr->bt_bdaddr, &bh->bh_raddr) ||
	    (bh->bh_flags & BTHID_F_CONNECTING) ||
	    bh->bh_state != BTHID_WAIT_INT || bh->bh_ctl == NULL ||
	    bh->bh_int != NULL)
		return (NULL);
	(void) l2cap_attach_pcb(&bh->bh_int, &bthid_int_proto, bh);
	return (bh->bh_int);
}

static void
bthid_linkmode(void *arg, int new)
{
	bthid_t *bh = arg;
	int mode = 0;

	(void) sockopt_getint(&bh->bh_mode, &mode);
	if ((mode & L2CAP_LM_AUTH) && !(new & L2CAP_LM_AUTH))
		cmn_err(CE_WARN, "%s: authentication failed", bh->bh_name);
	else if ((mode & L2CAP_LM_ENCRYPT) && !(new & L2CAP_LM_ENCRYPT))
		cmn_err(CE_WARN, "%s: encryption off", bh->bh_name);
	else if ((mode & L2CAP_LM_SECURE) && !(new & L2CAP_LM_SECURE))
		cmn_err(CE_WARN, "%s: link not secure", bh->bh_name);
	else
		return;
	if (bh->bh_int != NULL)
		l2cap_disconnect_pcb(bh->bh_int, 0);
	if (bh->bh_ctl != NULL)
		l2cap_disconnect_pcb(bh->bh_ctl, 0);
}

/* a packet on either channel */
static void
bthid_input(void *arg, struct mbuf *m)
{
	bthid_t *bh = arg;
	uint8_t hdr;
	mblk_t *mp;
	int len = m_length(m);

	if (bh->bh_state != BTHID_OPEN || len < 1) {
		m_freem(m);
		return;
	}
	m_copydata(m, 0, 1, &hdr);
	switch (BTHID_TYPE(hdr)) {
	case BTHID_DATA:
		/* [hdr] [report id, if any] report: up without hdr */
		if (bh->bh_mm) {
			uint8_t r[BTHID_MM_REPORT_MAX];

			if (BTHID_PARAM(hdr) == BTHID_DATA_INPUT && len >= 2 &&
			    len - 1 <= sizeof (r)) {
				m_copydata(m, 1, len - 1, r);
				bthid_mm_input(bh, r, len - 1);
			}
			break;
		}
		if (BTHID_PARAM(hdr) != BTHID_DATA_INPUT || len < 2 ||
		    len - 1 > BTHID_REPORT_MAX)
			break;
		if ((mp = allocb(len - 1, BPRI_HI)) == NULL)
			break;
		m_copydata(m, 1, len - 1, mp->b_wptr);
		mp->b_wptr += len - 1;
		bthid_up(bh, mp);
		break;

	case BTHID_CONTROL:
		if (BTHID_PARAM(hdr) != BTHID_CONTROL_UNPLUG)
			break;
		cmn_err(CE_NOTE, "%s: virtually unplugged", bh->bh_name);
		if (bh->bh_int != NULL)
			l2cap_disconnect_pcb(bh->bh_int, 0);
		if (bh->bh_ctl != NULL)
			l2cap_disconnect_pcb(bh->bh_ctl, 0);
		break;

	default:
		/* HANDSHAKE to our output reports, and the rest */
		break;
	}
	m_freem(m);
}

static const struct btproto bthid_ctl_proto = {
	bthid_connecting,
	bthid_ctl_connected,
	bthid_ctl_disconnected,
	bthid_ctl_newconn,
	bthid_complete,
	bthid_linkmode,
	bthid_input,
};

static const struct btproto bthid_int_proto = {
	bthid_connecting,
	bthid_int_connected,
	bthid_int_disconnected,
	bthid_int_newconn,
	bthid_complete,
	bthid_linkmode,
	bthid_input,
};

/* connect the control channel (bt_lock held) */
static void
bthid_connect(bthid_t *bh)
{
	struct sockaddr_bt sa;
	int err;

	if (bh->bh_attempts++ > 0)
		cmn_err(CE_CONT, "?%s: connect (#%d)\n", bh->bh_name,
		    bh->bh_attempts);
	bzero(&sa, sizeof (sa));
	sa.bt_len = sizeof (sa);
	sa.bt_family = AF_BLUETOOTH;
	if ((err = l2cap_attach_pcb(&bh->bh_ctl, &bthid_ctl_proto, bh)) != 0)
		goto fail;
	if ((err = l2cap_setopt(bh->bh_ctl, &bh->bh_mode)) != 0)
		goto fail;
	bdaddr_copy(&sa.bt_bdaddr, &bh->bh_laddr);
	if ((err = l2cap_bind_pcb(bh->bh_ctl, &sa)) != 0)
		goto fail;
	sa.bt_psm = bh->bh_ctlpsm;
	bdaddr_copy(&sa.bt_bdaddr, &bh->bh_raddr);
	if ((err = l2cap_connect_pcb(bh->bh_ctl, &sa)) != 0)
		goto fail;
	bh->bh_state = BTHID_WAIT_CTL;
	return;
fail:
	cmn_err(CE_WARN, "%s: connect failed (%d)", bh->bh_name, err);
	if (bh->bh_ctl != NULL)
		l2cap_detach_pcb(&bh->bh_ctl);
	bh->bh_flags &= ~BTHID_F_CONNECTING;
	if (bh->bh_flags & BTHID_F_RECONNECT)
		bthid_schedule(bh, bthid_retry_delay(bh, err));
	else
		bh->bh_state = BTHID_WAIT_CTL;
}

/* listen for the device's own connections (bt_lock held) */
static int
bthid_listen(bthid_t *bh)
{
	struct sockaddr_bt sa;
	int err;

	bzero(&sa, sizeof (sa));
	sa.bt_len = sizeof (sa);
	sa.bt_family = AF_BLUETOOTH;
	bdaddr_copy(&sa.bt_bdaddr, &bh->bh_laddr);

	if ((err = l2cap_attach_pcb(&bh->bh_ctl_l, &bthid_ctl_proto,
	    bh)) != 0 ||
	    (err = l2cap_setopt(bh->bh_ctl_l, &bh->bh_mode)) != 0)
		return (err);
	sa.bt_psm = bh->bh_ctlpsm;
	if ((err = l2cap_bind_pcb(bh->bh_ctl_l, &sa)) != 0 ||
	    (err = l2cap_listen_pcb(bh->bh_ctl_l)) != 0)
		return (err);

	if ((err = l2cap_attach_pcb(&bh->bh_int_l, &bthid_int_proto,
	    bh)) != 0 ||
	    (err = l2cap_setopt(bh->bh_int_l, &bh->bh_mode)) != 0)
		return (err);
	sa.bt_psm = bh->bh_intpsm;
	if ((err = l2cap_bind_pcb(bh->bh_int_l, &sa)) != 0 ||
	    (err = l2cap_listen_pcb(bh->bh_int_l)) != 0)
		return (err);
	bh->bh_state = BTHID_WAIT_CTL;
	return (0);
}

/* the retry timer: in a taskq, as it takes bt_lock */
static void
bthid_retry(void *arg)
{
	bthid_t *bh = arg;

	mutex_enter(bt_lock);
	bh->bh_tid = 0;
	if (!bh->bh_dying && bh->bh_state == BTHID_CLOSED) {
		if (bh->bh_int != NULL)
			l2cap_disconnect_pcb(bh->bh_int, 0);
		else if (bh->bh_ctl != NULL)
			l2cap_disconnect_pcb(bh->bh_ctl, 0);
		else if (bh->bh_flags & BTHID_F_RECONNECT) {
			bh->bh_flags |= BTHID_F_CONNECTING;
			bthid_connect(bh);
		}
	} else if (!bh->bh_dying && bh->bh_state == BTHID_OPEN &&
	    bh->bh_mm && bh->bh_mm_mode != BTHID_MM_ON) {
		bthid_mm_enable(bh);
	}
	mutex_exit(bt_lock);
}

static void
bthid_timeout(void *arg)
{
	bthid_t *bh = arg;

	(void) ddi_taskq_dispatch(bh->bh_tq, bthid_retry, bh, DDI_NOSLEEP);
}

/* bt_lock held */
static void
bthid_schedule(bthid_t *bh, int secs)
{
	if (bh->bh_dying || bh->bh_tid != 0)
		return;
	bh->bh_tid = timeout(bthid_timeout, bh, drv_usectohz(secs * 1000000));
}

/*
 * ------------------------------------------------------------------
 * Magic Mouse 2 (bt_lock held throughout)
 * ------------------------------------------------------------------
 *
 * The protocol, as documented by the BSD-licensed NetBSD btmagic(4)
 * (Magic Mouse 1) and the Linux hid-magicmouse driver (Magic Mouse 2;
 * studied, not copied):
 *
 * - SET_REPORT(FEATURE) f1 02 01 on the control channel switches the
 *   mouse to touch reports; it forgets this with the link.
 * - Input report 0x12: buttons (bit 0 left, bit 1 right: the mouse has
 *   one switch and says which side), dX, dY (16 bits, little endian,
 *   signed, as a HID mouse), 8 more bytes (14 with the id), then one
 *   8-byte record per touch.  Before touch mode it is 8 bytes long.
 * - A touch: X 12 bits signed (bits 0-11, to the right), Y 12 bits
 *   signed (bits 12-23, away from the user), axes, size 6 bits (40-45),
 *   id 4 bits (46-49), angle, and the phase in bits 60-63: 3 the finger
 *   lands, 4 it rests or moves, higher as it lifts, 0 cancelled.
 *
 * The output is our mouse report (bthid_mm_desc, id 1): three buttons,
 * dX, dY, a wheel and AC Pan (the horizontal wheel of USB mice).  A
 * touch scrolls once it has moved bthid_mm_scroll_dist from where it
 * rested (the mouse itself may move meanwhile: the touch moves with
 * it); from then every bthid_mm_scroll_unit of its movement is a wheel
 * step, vertically and horizontally, in the direction of the finger
 * when bthid_mm_natural is set (content follows the finger, as macOS
 * and appletp's two-finger scrolling), else as a wheel.  A click cancels
 * scrolling; a click with two firm touches on the surface is the middle
 * button.
 */

/* our report: id, buttons (3 bits), dX, dY (16 bits), wheel, pan */
static const uint8_t bthid_mm_desc[] = {
	0x05, 0x01,		/* Usage Page (Generic Desktop) */
	0x09, 0x02,		/* Usage (Mouse) */
	0xa1, 0x01,		/* Collection (Application) */
	0x85, BTHID_MM_OUT_ID,	/*  Report ID */
	0x09, 0x01,		/*  Usage (Pointer) */
	0xa1, 0x00,		/*  Collection (Physical) */
	0x05, 0x09,		/*   Usage Page (Button) */
	0x19, 0x01,		/*   Usage Minimum (1) */
	0x29, 0x03,		/*   Usage Maximum (3) */
	0x15, 0x00,		/*   Logical Minimum (0) */
	0x25, 0x01,		/*   Logical Maximum (1) */
	0x95, 0x03,		/*   Report Count (3) */
	0x75, 0x01,		/*   Report Size (1) */
	0x81, 0x02,		/*   Input (Data, Variable, Absolute) */
	0x95, 0x01,		/*   Report Count (1) */
	0x75, 0x05,		/*   Report Size (5) */
	0x81, 0x03,		/*   Input (Constant) */
	0x05, 0x01,		/*   Usage Page (Generic Desktop) */
	0x09, 0x30,		/*   Usage (X) */
	0x09, 0x31,		/*   Usage (Y) */
	0x16, 0x01, 0x80,	/*   Logical Minimum (-32767) */
	0x26, 0xff, 0x7f,	/*   Logical Maximum (32767) */
	0x75, 0x10,		/*   Report Size (16) */
	0x95, 0x02,		/*   Report Count (2) */
	0x81, 0x06,		/*   Input (Data, Variable, Relative) */
	0x09, 0x38,		/*   Usage (Wheel) */
	0x15, 0x81,		/*   Logical Minimum (-127) */
	0x25, 0x7f,		/*   Logical Maximum (127) */
	0x75, 0x08,		/*   Report Size (8) */
	0x95, 0x01,		/*   Report Count (1) */
	0x81, 0x06,		/*   Input (Data, Variable, Relative) */
	0x05, 0x0c,		/*   Usage Page (Consumer) */
	0x0a, 0x38, 0x02,	/*   Usage (AC Pan) */
	0x81, 0x06,		/*   Input (Data, Variable, Relative) */
	0xc0,			/*  End Collection */
	0xc0			/* End Collection */
};
#define	BTHID_MM_OUT_LEN	8

/* tunables (bthid.conf has none: /etc/system or mdb -kw) */
int bthid_mm_scroll_dist = 130;	/* touch units before a touch scrolls */
int bthid_mm_scroll_unit = 40;	/* touch units per wheel step */
int bthid_mm_firm = 6;		/* touch size of a firm touch */
int bthid_mm_natural = 1;	/* scroll the content with the finger */

/* SET_REPORT(FEATURE) f1 02 01 on the control channel: touch reports */
static void
bthid_mm_enable(bthid_t *bh)
{
	static const uint8_t rep[] = {
		(BTHID_SET_REPORT << 4) | BTHID_REPORT_FEATURE,
		0xf1, 0x02, 0x01
	};
	struct mbuf *m;

	if (bh->bh_ctl == NULL || bh->bh_mm_tries >= BTHID_MM_TRIES)
		return;
	if ((m = m_gethdr(M_DONTWAIT, MT_DATA)) == NULL)
		return;
	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, sizeof (rep), rep);
	if (m_length(m) != sizeof (rep)) {
		m_freem(m);
		return;
	}
	bh->bh_mm_tries++;
	bh->bh_mm_sent = ddi_get_lbolt();
	bh->bh_mm_mode = BTHID_MM_ASKED;
	if (l2cap_send_pcb(bh->bh_ctl, m) != 0)	/* takes m */
		cmn_err(CE_WARN, "%s: touch mode request failed",
		    bh->bh_name);
}

/* sign-extend the low bits of v */
static int
bthid_sext(uint_t v, int bits)
{
	return ((int)(v << (32 - bits)) >> (32 - bits));
}

/* whole steps of unit in *rem + d; the rest stays in *rem */
static int
bthid_mm_steps(int *rem, int d, int unit)
{
	int n;

	*rem += d;
	n = *rem / unit;
	*rem -= n * unit;
	return (MAX(-127, MIN(127, n)));
}

/* input report r of len bytes (id first) */
static void
bthid_mm_input(bthid_t *bh, const uint8_t *r, int len)
{
	const uint8_t *t;
	uint_t buttons;
	int dx, dy, x, y, id, i, nt, firm = 0;
	int sv = 0, sh = 0, wheel, pan;
	int unit = MAX(1, bthid_mm_scroll_unit);
	mblk_t *mp;
	uint8_t *o;

	if (r[0] != BTHID_MM_REPORT)
		return;		/* battery and the rest */
	if (len == BTHID_MM_PLAIN) {
		/* a plain report: touch mode not (yet) on */
		nt = 0;
		if (bh->bh_mm_mode != BTHID_MM_ON &&
		    bh->bh_mm_tries < BTHID_MM_TRIES &&
		    ddi_get_lbolt() - bh->bh_mm_sent >
		    drv_usectohz(BTHID_MM_RETRY * 1000000))
			bthid_schedule(bh, 0);
	} else if (len >= BTHID_MM_HDR &&
	    (len - BTHID_MM_HDR) % BTHID_MM_TOUCH == 0) {
		nt = (len - BTHID_MM_HDR) / BTHID_MM_TOUCH;
		if (bh->bh_mm_mode != BTHID_MM_ON) {
			bh->bh_mm_mode = BTHID_MM_ON;
			cmn_err(CE_CONT, "?%s: Magic Mouse touch reports on\n",
			    bh->bh_name);
		}
	} else {
		return;
	}
	buttons = r[1] & 0x3;
	dx = (int16_t)(r[2] | (r[3] << 8));
	dy = (int16_t)(r[4] | (r[5] << 8));

	for (i = 0, t = r + BTHID_MM_HDR; i < nt; i++, t += BTHID_MM_TOUCH) {
		x = bthid_sext(t[0] | ((t[1] & 0x0f) << 8), 12);
		y = bthid_sext((t[1] >> 4) | (t[2] << 4), 12);
		id = ((t[5] >> 6) | (t[6] << 2)) & 0x0f;
		if ((t[7] >> 4) != BTHID_MM_PHASE_TOUCH) {
			/* landing, lifting: where it is, not scrolling */
			bh->bh_mm_scroll &= ~(1U << id);
			bh->bh_mm_x[id] = x;
			bh->bh_mm_y[id] = y;
			continue;
		}
		if ((t[5] & 0x3f) > bthid_mm_firm)
			firm++;
		if (bh->bh_mm_scroll & (1U << id)) {
			sh += x - bh->bh_mm_x[id];
			sv += y - bh->bh_mm_y[id];
		} else if (ABS(x - bh->bh_mm_x[id]) > bthid_mm_scroll_dist ||
		    ABS(y - bh->bh_mm_y[id]) > bthid_mm_scroll_dist) {
			/* it starts scrolling from here */
			if (bh->bh_mm_scroll == 0)
				bh->bh_mm_remv = bh->bh_mm_remh = 0;
			bh->bh_mm_scroll |= 1U << id;
		} else {
			continue;	/* resting: keep its start */
		}
		bh->bh_mm_x[id] = x;
		bh->bh_mm_y[id] = y;
	}

	/* a click: no scrolling; two firm touches make it the middle one */
	if (buttons != 0) {
		if (bh->bh_mm_buttons != 0)
			buttons = bh->bh_mm_buttons;
		else if (firm > 1)
			buttons = 0x4;
		bh->bh_mm_scroll = 0;
		sv = sh = 0;
	}
	/* HID: wheel +1 scrolls up, pan +1 right; Y of a touch is upwards */
	wheel = bthid_mm_steps(&bh->bh_mm_remv, sv, unit);
	pan = bthid_mm_steps(&bh->bh_mm_remh, sh, unit);
	if (bthid_mm_natural) {
		wheel = -wheel;
		pan = -pan;
	}
	if (dx == 0 && dy == 0 && wheel == 0 && pan == 0 &&
	    buttons == bh->bh_mm_buttons)
		return;
	bh->bh_mm_buttons = buttons;

	if ((mp = allocb(BTHID_MM_OUT_LEN, BPRI_HI)) == NULL)
		return;
	o = mp->b_wptr;
	o[0] = BTHID_MM_OUT_ID;
	o[1] = buttons;
	o[2] = dx & 0xff;
	o[3] = (dx >> 8) & 0xff;
	o[4] = dy & 0xff;
	o[5] = (dy >> 8) & 0xff;
	o[6] = (uint8_t)wheel;
	o[7] = (uint8_t)pan;
	mp->b_wptr += BTHID_MM_OUT_LEN;
	bthid_up(bh, mp);
}

/*
 * ------------------------------------------------------------------
 * polled input (kmdb, panic): none over Bluetooth
 * ------------------------------------------------------------------
 *
 * usbkbm asks for these when conskbd links the keyboard under the
 * console (CONSOPENPOLLEDIO).  They must be answered: a NAK sends
 * conskbd to ddi_dev_pathname(S_IFCHR) for its warning, which resolves
 * /pseudo/bthub@0/bthid@... from the root, while the thread that
 * attaches us (BTHUB_ATTACH, then DACF kb_config, then the wc link
 * waiting for this very answer) holds bthub busy: the device tree
 * deadlocks below /pseudo.  So we accept, and a read finds no key;
 * the system's other keyboards still serve kmdb.  Called with
 * interrupts off: no locks, nothing else.
 */
/* ARGSUSED */
static int
bthid_polled_enter(hid_polled_handle_t h)
{
	return (0);
}

/* ARGSUSED */
static int
bthid_polled_read(hid_polled_handle_t h, uchar_t **buf)
{
	return (0);	/* no report: usbkbm sees no key */
}

/* ARGSUSED */
static int
bthid_polled_exit(hid_polled_handle_t h)
{
	return (0);
}

/*
 * ------------------------------------------------------------------
 * down: from usbkbm/usbms
 * ------------------------------------------------------------------
 */

/* an M_CTL answer with data (or none) */
static void
bthid_mctl_reply(queue_t *q, mblk_t *mp, const void *data, size_t len)
{
	struct iocblk *iocp = (struct iocblk *)mp->b_rptr;

	if (mp->b_cont != NULL) {
		freemsg(mp->b_cont);
		mp->b_cont = NULL;
	}
	iocp->ioc_count = 0;
	if (len > 0 && (mp->b_cont = allocb(len, BPRI_HI)) != NULL) {
		bcopy(data, mp->b_cont->b_wptr, len);
		mp->b_cont->b_wptr += len;
		iocp->ioc_count = len;
	}
	DB_TYPE(mp) = M_CTL;
	qreply(q, mp);
}

/* an output report (the LEDs) on the interrupt channel */
static void
bthid_set_report(bthid_t *bh, mblk_t *data)
{
	hid_req_t *req;
	struct mbuf *m;
	uint8_t hdr = (BTHID_DATA << 4) | BTHID_DATA_OUTPUT;

	if (data == NULL || MBLKL(data) < sizeof (*req))
		return;
	req = (hid_req_t *)data->b_rptr;
	if ((req->hid_req_wValue & 0xff00) != REPORT_TYPE_OUTPUT ||
	    req->hid_req_wLength == 0 ||
	    req->hid_req_wLength > BTHID_REPORT_MAX)
		return;
	if ((m = m_gethdr(M_DONTWAIT, MT_DATA)) == NULL)
		return;
	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, 1, &hdr);
	m_copyback(m, 1, req->hid_req_wLength, req->hid_req_data);
	if (m_length(m) != 1 + req->hid_req_wLength) {
		m_freem(m);
		return;
	}
	mutex_enter(bt_lock);
	if (bh->bh_state == BTHID_OPEN && bh->bh_int != NULL)
		(void) l2cap_send_pcb(bh->bh_int, m);	/* takes m */
	else
		m_freem(m);
	mutex_exit(bt_lock);
}

static int
bthid_wput(queue_t *q, mblk_t *mp)
{
	bthid_t *bh = q->q_ptr;
	struct iocblk *iocp;

	switch (DB_TYPE(mp)) {
	case M_FLUSH:
		if (*mp->b_rptr & FLUSHW)
			flushq(q, FLUSHDATA);
		if (*mp->b_rptr & FLUSHR) {
			flushq(RD(q), FLUSHDATA);
			*mp->b_rptr &= ~FLUSHW;
			qreply(q, mp);
		} else {
			freemsg(mp);
		}
		break;

	case M_CTL:
		if (MBLKL(mp) < sizeof (struct iocblk)) {
			freemsg(mp);
			break;
		}
		iocp = (struct iocblk *)mp->b_rptr;
		switch (iocp->ioc_cmd) {
		case HID_GET_PARSER_HANDLE:
			bthid_mctl_reply(q, mp, &bh->bh_parser,
			    sizeof (bh->bh_parser));
			break;
		case HID_GET_VID_PID:
			bthid_mctl_reply(q, mp, &bh->bh_vidpid,
			    sizeof (bh->bh_vidpid));
			break;
		case HID_SET_REPORT:
			bthid_set_report(bh, mp->b_cont);
			bthid_mctl_reply(q, mp, NULL, 0);
			break;
		case HID_OPEN_POLLED_INPUT:
			bthid_mctl_reply(q, mp, &bh->bh_polled,
			    sizeof (bh->bh_polled));
			break;
		case HID_CLOSE_POLLED_INPUT:
			bthid_mctl_reply(q, mp, NULL, 0);
			break;
		default:
			freemsg(mp);
			break;
		}
		break;

	case M_IOCTL:
		miocnak(q, mp, 0, EINVAL);
		break;

	default:
		freemsg(mp);
		break;
	}
	return (0);
}

static int
bthid_open(queue_t *q, dev_t *devp, int flag, int sflag, cred_t *cr)
{
	bthid_t *bh;

	if (sflag != 0)
		return (EINVAL);
	if ((bh = ddi_get_soft_state(bthid_state,
	    BTHID_INST(getminor(*devp)))) == NULL)
		return (ENXIO);
	if (q->q_ptr != NULL)
		return (0);	/* this stream: reopened */

	mutex_enter(&bh->bh_lock);
	if (bh->bh_rq != NULL) {
		mutex_exit(&bh->bh_lock);
		return (EBUSY);
	}
	q->q_ptr = WR(q)->q_ptr = bh;
	bh->bh_rq = q;
	mutex_exit(&bh->bh_lock);
	qprocson(q);

	/* already connected: tell the module pushed now */
	mutex_enter(bt_lock);
	if (bh->bh_state == BTHID_OPEN)
		bthid_up_event(bh, HID_CONNECT_EVENT);
	mutex_exit(bt_lock);
	return (0);
}

static int
bthid_close(queue_t *q, int flag, cred_t *cr)
{
	bthid_t *bh = q->q_ptr;

	mutex_enter(&bh->bh_lock);
	bh->bh_rq = NULL;
	mutex_exit(&bh->bh_lock);
	qprocsoff(q);
	flushq(q, FLUSHALL);
	q->q_ptr = WR(q)->q_ptr = NULL;
	return (0);
}

/*
 * ------------------------------------------------------------------
 * attach, detach
 * ------------------------------------------------------------------
 */

static int
bthid_prop_bdaddr(dev_info_t *dip, char *name, bdaddr_t *ba)
{
	uchar_t *p;
	uint_t n;

	if (ddi_prop_lookup_byte_array(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,
	    name, &p, &n) != DDI_PROP_SUCCESS)
		return (-1);
	if (n != sizeof (bdaddr_t)) {
		ddi_prop_free(p);
		return (-1);
	}
	bcopy(p, ba, sizeof (bdaddr_t));
	ddi_prop_free(p);
	return (0);
}

static void
bthid_free(bthid_t *bh)
{
	if (bh->bh_parser != NULL)
		(void) hidparser_free_report_descriptor_handle(bh->bh_parser);
	if (bh->bh_desc != NULL)
		kmem_free(bh->bh_desc, bh->bh_desclen);
	if (bh->bh_tq != NULL)
		ddi_taskq_destroy(bh->bh_tq);
	ddi_remove_minor_node(bh->bh_dip, NULL);
	mutex_destroy(&bh->bh_lock);
	ddi_soft_state_free(bthid_state, bh->bh_inst);
}

static int
bthid_attach(dev_info_t *dip, ddi_attach_cmd_t cmd)
{
	int inst = ddi_get_instance(dip);
	uint_t page = 0, usage = 0;
	char internal[24];
	bthid_t *bh;
	uchar_t *p;
	uint_t n;
	int mode, flags, lm = 0;

	if (cmd == DDI_RESUME)
		return (DDI_SUCCESS);
	if (cmd != DDI_ATTACH)
		return (DDI_FAILURE);
	if (ddi_soft_state_zalloc(bthid_state, inst) != DDI_SUCCESS)
		return (DDI_FAILURE);
	bh = ddi_get_soft_state(bthid_state, inst);
	bh->bh_dip = dip;
	bh->bh_inst = inst;
	bh->bh_polled.hid_polled_version = HID_POLLED_INPUT_V0;
	bh->bh_polled.hid_polled_input_enter = bthid_polled_enter;
	bh->bh_polled.hid_polled_read = bthid_polled_read;
	bh->bh_polled.hid_polled_input_exit = bthid_polled_exit;
	bh->bh_polled.hid_polled_instance = inst;
	bh->bh_polled.hid_polled_input_handle = (hid_polled_handle_t)bh;
	(void) snprintf(bh->bh_name, sizeof (bh->bh_name), "bthid%d", inst);
	mutex_init(&bh->bh_lock, MUTEX_DRIVER, IPL_NONE);

	if (bthid_prop_bdaddr(dip, "laddr", &bh->bh_laddr) != 0 ||
	    bthid_prop_bdaddr(dip, "raddr", &bh->bh_raddr) != 0 ||
	    ddi_prop_lookup_byte_array(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,
	    "hid-descriptor", &p, &n) != DDI_PROP_SUCCESS) {
		cmn_err(CE_WARN, "%s: no addresses or descriptor",
		    bh->bh_name);
		goto fail;
	}
	bh->bh_desclen = n;
	bh->bh_desc = kmem_alloc(n, KM_SLEEP);
	bcopy(p, bh->bh_desc, n);
	ddi_prop_free(p);
	bh->bh_ctlpsm = ddi_prop_get_int(DDI_DEV_T_ANY, dip,
	    DDI_PROP_DONTPASS, "control-psm", L2CAP_PSM_HID_CNTL);
	bh->bh_intpsm = ddi_prop_get_int(DDI_DEV_T_ANY, dip,
	    DDI_PROP_DONTPASS, "interrupt-psm", L2CAP_PSM_HID_INTR);
	bh->bh_vidpid.VendorId = ddi_prop_get_int(DDI_DEV_T_ANY, dip,
	    DDI_PROP_DONTPASS, "vendor-id", 0);
	bh->bh_vidpid.ProductId = ddi_prop_get_int(DDI_DEV_T_ANY, dip,
	    DDI_PROP_DONTPASS, "product-id", 0);
	mode = ddi_prop_get_int(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,
	    "link-mode", BTHUB_MODE_ENCRYPT);
	flags = ddi_prop_get_int(DDI_DEV_T_ANY, dip, DDI_PROP_DONTPASS,
	    "flags", 0);

	/*
	 * The Magic Mouse 2: usbms gets our descriptor, not the device's
	 * (its touch reports are in none).
	 */
	if (bh->bh_vidpid.VendorId == BTHID_APPLE &&
	    bh->bh_vidpid.ProductId == BTHID_APPLE_MM2) {
		bh->bh_mm = true;
		kmem_free(bh->bh_desc, bh->bh_desclen);
		bh->bh_desclen = n = sizeof (bthid_mm_desc);
		bh->bh_desc = kmem_alloc(n, KM_SLEEP);
		bcopy(bthid_mm_desc, bh->bh_desc, n);
	}

	/* the descriptor, parsed: keyboard or mouse */
	bh->bh_hdesc.bLength = sizeof (bh->bh_hdesc);
	bh->bh_hdesc.bDescriptorType = 0x21;
	bh->bh_hdesc.bcdHID = 0x0111;
	bh->bh_hdesc.bNumDescriptors = 1;
	bh->bh_hdesc.bReportDescriptorType = 0x22;
	bh->bh_hdesc.wReportDescriptorLength = (ushort_t)n;
	if (hidparser_parse_report_descriptor(bh->bh_desc, bh->bh_desclen,
	    &bh->bh_hdesc, &bh->bh_parser) != HIDPARSER_SUCCESS) {
		cmn_err(CE_WARN, "%s: bad HID descriptor", bh->bh_name);
		bh->bh_parser = NULL;
		goto fail;
	}
	if (hidparser_lookup_usage_collection(bh->bh_parser,
	    HID_GENERIC_DESKTOP, HID_GD_KEYBOARD) == HIDPARSER_SUCCESS) {
		bh->bh_role = "keyboard";
	} else if (hidparser_lookup_usage_collection(bh->bh_parser,
	    HID_GENERIC_DESKTOP, HID_GD_MOUSE) == HIDPARSER_SUCCESS) {
		bh->bh_role = "mouse";
	} else {
		(void) hidparser_get_top_level_collection_usage(bh->bh_parser,
		    &page, &usage);
		cmn_err(CE_WARN, "%s: neither keyboard nor mouse "
		    "(usage page 0x%x usage 0x%x)", bh->bh_name, page, usage);
		goto fail;
	}

	(void) snprintf(internal, sizeof (internal), "internal_%s",
	    bh->bh_role);
	if (ddi_create_minor_node(dip, (char *)bh->bh_role, S_IFCHR,
	    BTHID_MINOR(inst, 0), DDI_PSEUDO, 0) != DDI_SUCCESS ||
	    ddi_create_internal_pathname(dip, internal, S_IFCHR,
	    BTHID_MINOR(inst, BTHID_MINOR_INTERNAL)) != DDI_SUCCESS)
		goto fail;

	if ((bh->bh_tq = ddi_taskq_create(dip, "bthid", 1, TASKQ_DEFAULTPRI,
	    0)) == NULL)
		goto fail;

	switch (mode) {
	case BTHUB_MODE_AUTH:
		lm = L2CAP_LM_AUTH;
		break;
	case BTHUB_MODE_ENCRYPT:
		lm = L2CAP_LM_ENCRYPT;
		break;
	case BTHUB_MODE_SECURE:
		lm = L2CAP_LM_SECURE;
		break;
	default:
		break;
	}
	sockopt_init(&bh->bh_mode, BTPROTO_L2CAP, SO_L2CAP_LM, 0);
	(void) sockopt_setint(&bh->bh_mode, lm);

	/*
	 * As bthidev: we connect now, and again after link loss unless
	 * the device reconnects itself (HIDReconnectInitiate).  Unlike
	 * bthidev we listen in both cases: a keyboard woken by a key
	 * press pages us itself, whatever its SDP record says, and is
	 * then back at once instead of at our next retry.
	 */
	bh->bh_state = BTHID_CLOSED;
	bh->bh_flags = BTHID_F_CONNECTING;
	if (!(flags & BTHUB_F_RECONNECT))
		bh->bh_flags |= BTHID_F_RECONNECT;
	mutex_enter(bt_lock);
	if (bthid_listen(bh) != 0)
		cmn_err(CE_WARN, "%s: cannot listen", bh->bh_name);
	bthid_connect(bh);
	mutex_exit(bt_lock);

	ddi_report_dev(dip);
	return (DDI_SUCCESS);
fail:
	bthid_free(bh);
	return (DDI_FAILURE);
}

static int
bthid_detach(dev_info_t *dip, ddi_detach_cmd_t cmd)
{
	bthid_t *bh = ddi_get_soft_state(bthid_state, ddi_get_instance(dip));
	timeout_id_t tid;

	if (cmd == DDI_SUSPEND)
		return (DDI_SUCCESS);
	if (cmd != DDI_DETACH || bh == NULL)
		return (DDI_FAILURE);

	mutex_enter(&bh->bh_lock);
	if (bh->bh_rq != NULL) {
		mutex_exit(&bh->bh_lock);
		return (DDI_FAILURE);
	}
	mutex_exit(&bh->bh_lock);

	/* no more retries, then the channels */
	mutex_enter(bt_lock);
	bh->bh_dying = true;
	tid = bh->bh_tid;
	bh->bh_tid = 0;
	mutex_exit(bt_lock);
	if (tid != 0)
		(void) untimeout(tid);
	ddi_taskq_wait(bh->bh_tq);
	mutex_enter(bt_lock);
	/*
	 * Disconnect, as bthidev does, before we free the channels:
	 * l2cap_detach_pcb() alone closes them only on our side, the
	 * device keeps them and refuses ("no resources") our next
	 * connect for as long as the baseband link lives.
	 */
	if (bh->bh_int != NULL) {
		(void) l2cap_disconnect_pcb(bh->bh_int, 0);
		l2cap_detach_pcb(&bh->bh_int);
	}
	if (bh->bh_ctl != NULL) {
		(void) l2cap_disconnect_pcb(bh->bh_ctl, 0);
		l2cap_detach_pcb(&bh->bh_ctl);
	}
	if (bh->bh_int_l != NULL)
		l2cap_detach_pcb(&bh->bh_int_l);
	if (bh->bh_ctl_l != NULL)
		l2cap_detach_pcb(&bh->bh_ctl_l);
	mutex_exit(bt_lock);
	sockopt_destroy(&bh->bh_mode);
	bthid_free(bh);
	return (DDI_SUCCESS);
}

static int
bthid_getinfo(dev_info_t *dip, ddi_info_cmd_t cmd, void *arg, void **result)
{
	minor_t m = getminor((dev_t)arg);
	bthid_t *bh;

	switch (cmd) {
	case DDI_INFO_DEVT2DEVINFO:
		if ((bh = ddi_get_soft_state(bthid_state, BTHID_INST(m))) ==
		    NULL)
			return (DDI_FAILURE);
		*result = bh->bh_dip;
		return (DDI_SUCCESS);
	case DDI_INFO_DEVT2INSTANCE:
		*result = (void *)(uintptr_t)BTHID_INST(m);
		return (DDI_SUCCESS);
	default:
		return (DDI_FAILURE);
	}
}

static struct module_info bthid_minfo = {
	0x6268,			/* mi_idnum */
	"bthid",		/* mi_idname */
	0,			/* mi_minpsz */
	INFPSZ,			/* mi_maxpsz */
	4096,			/* mi_hiwat */
	128			/* mi_lowat */
};

static struct qinit bthid_rinit = {
	NULL,			/* qi_putp */
	bthid_rsrv,		/* qi_srvp */
	bthid_open,		/* qi_qopen */
	bthid_close,		/* qi_qclose */
	NULL,			/* qi_qadmin */
	&bthid_minfo,		/* qi_minfo */
	NULL			/* qi_mstat */
};

static struct qinit bthid_winit = {
	bthid_wput,		/* qi_putp */
	NULL,			/* qi_srvp */
	NULL,			/* qi_qopen */
	NULL,			/* qi_qclose */
	NULL,			/* qi_qadmin */
	&bthid_minfo,		/* qi_minfo */
	NULL			/* qi_mstat */
};

static struct streamtab bthid_streamtab = {
	&bthid_rinit, &bthid_winit, NULL, NULL
};

static struct cb_ops bthid_cb_ops = {
	nulldev,		/* open */
	nulldev,		/* close */
	nodev,			/* strategy */
	nodev,			/* print */
	nodev,			/* dump */
	nodev,			/* read */
	nodev,			/* write */
	nodev,			/* ioctl */
	nodev,			/* devmap */
	nodev,			/* mmap */
	nodev,			/* segmap */
	nochpoll,		/* poll */
	ddi_prop_op,		/* prop_op */
	&bthid_streamtab,	/* streamtab */
	D_NEW | D_MP,		/* flags */
	CB_REV,			/* rev */
	nodev,			/* aread */
	nodev			/* awrite */
};

static struct dev_ops bthid_dev_ops = {
	DEVO_REV,		/* rev */
	0,			/* refcnt */
	bthid_getinfo,		/* getinfo */
	nulldev,		/* identify */
	nulldev,		/* probe */
	bthid_attach,		/* attach */
	bthid_detach,		/* detach */
	nodev,			/* reset */
	&bthid_cb_ops,		/* cb_ops */
	NULL,			/* bus_ops */
	NULL,			/* power */
	ddi_quiesce_not_needed	/* quiesce */
};

static struct modldrv bthid_modldrv = {
	&mod_driverops, "Bluetooth HID device", &bthid_dev_ops
};

static struct modlinkage bthid_modlinkage = {
	MODREV_1, { &bthid_modldrv, NULL }
};

int
_init(void)
{
	int err;

	if ((err = ddi_soft_state_init(&bthid_state, sizeof (bthid_t),
	    1)) != 0)
		return (err);
	if ((err = mod_install(&bthid_modlinkage)) != 0)
		ddi_soft_state_fini(&bthid_state);
	return (err);
}

int
_fini(void)
{
	int err;

	if ((err = mod_remove(&bthid_modlinkage)) == 0)
		ddi_soft_state_fini(&bthid_state);
	return (err);
}

int
_info(struct modinfo *mi)
{
	return (mod_info(&bthid_modlinkage, mi));
}
