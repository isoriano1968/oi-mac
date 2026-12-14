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
 * bt_socket.c: NetBSD's socket buffer and socket state functions for
 * netbt's socket files (see bt_socket.h).  Called with bt_lock held.
 *
 * The send buffer only counts: netbt keeps copies of HCI commands in
 * so_snd until the controller took them (hci_drop), and limits sends by
 * sbspace().  The receive buffer is not kept here: every record goes up
 * at once (bt_so_deliver: sockfs in the kernel, the test in userland),
 * which queues it and applies the receive limit itself.
 */

#include "bt_compat.h"

static void
sb_init(struct sockbuf *sb, unsigned long hiwat)
{
	sb->sb_mb = NULL;
	sb->sb_lastrecord = &sb->sb_mb;
	sb->sb_cc = 0;
	sb->sb_hiwat = hiwat;
}

int
soreserve(struct socket *so, unsigned long snd, unsigned long rcv)
{
	if (so->so_snd.sb_lastrecord == NULL)
		sb_init(&so->so_snd, snd);
	else
		so->so_snd.sb_hiwat = snd;
	if (so->so_rcv.sb_lastrecord == NULL)
		sb_init(&so->so_rcv, rcv);
	else
		so->so_rcv.sb_hiwat = rcv;
	so->so_rcv.sb_rcv = 1;
	return (0);
}

long
sbspace(const struct sockbuf *sb)
{
	return ((long)sb->sb_hiwat - (long)sb->sb_cc);
}

void
sbappendrecord(struct sockbuf *sb, struct mbuf *m)
{
	if (m == NULL)
		return;
	if (sb->sb_rcv) {
		/* a received record (L2CAP): up to the reader, no address */
		struct socket *so = (struct socket *)((char *)sb -
		    offsetof(struct socket, so_rcv));

		if (!bt_so_deliver(so, NULL, m, NULL))
			m_freem(m);
		return;
	}
	if (sb->sb_lastrecord == NULL)
		sb_init(sb, 0);
	m->m_nextpkt = NULL;
	*sb->sb_lastrecord = m;
	sb->sb_lastrecord = &m->m_nextpkt;
	sb->sb_cc += m_length(m);
}

/* stream data on the send side: one more record is as good here */
void
sbappendstream(struct sockbuf *sb, struct mbuf *m)
{
	sbappendrecord(sb, m);
}

void
sbdroprecord(struct sockbuf *sb)
{
	struct mbuf *m = sb->sb_mb;

	if (m == NULL)
		return;
	sb->sb_mb = m->m_nextpkt;
	if (sb->sb_mb == NULL)
		sb->sb_lastrecord = &sb->sb_mb;
	sb->sb_cc -= m_length(m);
	m_freem(m);
}

/* drop len bytes from the front (acknowledged stream data) */
void
sbdrop(struct sockbuf *sb, int len)
{
	struct mbuf *m;
	int l;

	while (len > 0 && (m = sb->sb_mb) != NULL) {
		l = m_length(m);
		if (l <= len) {
			sbdroprecord(sb);
			len -= l;
		} else {
			m_adj(m, len);
			sb->sb_cc -= len;
			len = 0;
		}
	}
}

/*
 * A record for the receiving side (netbt only appends to so_rcv here):
 * 1 = taken, 0 = the caller frees m and ctl.
 */
int
sbappendaddr(struct sockbuf *sb, const struct sockaddr *sa, struct mbuf *m,
    struct mbuf *ctl)
{
	struct socket *so = (struct socket *)((char *)sb -
	    offsetof(struct socket, so_rcv));

	return (bt_so_deliver(so, sa, m, ctl));
}

/*
 * Control messages (SCM_HCI_DIRECTION, SCM_TIMESTAMP) are not passed up
 * yet: none is made, so the callers send the data without them.
 */
struct mbuf *
sbcreatecontrol(void *p, int size, int type, int level)
{
	(void) p; (void) size; (void) type; (void) level;
	return (NULL);
}

void
sorwakeup(struct socket *so)
{
	(void) so;	/* bt_so_deliver() already woke the reader */
}

void
sowwakeup(struct socket *so)
{
	bt_so_state(so, BT_SO_WRITABLE);
}

void
soisconnecting(struct socket *so)
{
	so->so_state &= ~(SS_ISCONNECTED | BT_SS_ISDISCONNECTING);
	so->so_state |= BT_SS_ISCONNECTING;
}

void
soisconnected(struct socket *so)
{
	so->so_state &= ~(BT_SS_ISCONNECTING | BT_SS_ISDISCONNECTING);
	so->so_state |= SS_ISCONNECTED;
	bt_so_state(so, BT_SO_CONNECTED);
}

void
soisdisconnecting(struct socket *so)
{
	so->so_state &= ~BT_SS_ISCONNECTING;
	so->so_state |= BT_SS_ISDISCONNECTING | BT_SS_CANTSENDMORE;
}

void
soisdisconnected(struct socket *so)
{
	so->so_state &= ~(SS_ISCONNECTED | BT_SS_ISCONNECTING |
	    BT_SS_ISDISCONNECTING);
	so->so_state |= BT_SS_CANTSENDMORE;
	bt_so_state(so, BT_SO_DISCONNECTED);
}

void
socantsendmore(struct socket *so)
{
	so->so_state |= BT_SS_CANTSENDMORE;
	bt_so_state(so, BT_SO_CANTSENDMORE);
}

void
soabort(struct socket *so)
{
	soisdisconnected(so);
}

/* a new connection on a listening socket (L2CAP, RFCOMM, SCO newconn) */
struct socket *
sonewconn(struct socket *head, bool connected)
{
	struct socket *so;

	(void) connected;
	so = bt_so_newconn(head);
	return (so);
}
