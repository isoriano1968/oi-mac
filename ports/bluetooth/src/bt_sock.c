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
 * bt_sock.c: AF_BLUETOOTH sockets on illumos sockfs.
 *
 * sockfs talks to a socket module through sock_downcalls_t / sock_upcalls_t
 * (sys/socket_proto.h).  Each Bluetooth socket is a struct bt_sock: the
 * NetBSD struct socket that netbt's protocol socket code (hci_socket.c,
 * later l2cap_socket.c, rfcomm_socket.c, sco_socket.c) works on, plus the
 * sockfs side.  Downcalls take bt_lock and call the protocol's
 * pr_usrreqs; what netbt hands to the socket layer comes back up through
 * bt_socket.c to bt_so_deliver()/bt_so_state() here.
 *
 * /etc/sock2path.d entry (family 33 = AF_BLUETOOTH):
 *	33 4 1 bluetooth	SOCK_RAW, BTPROTO_HCI
 * (L2CAP, RFCOMM and SCO with milestone M2.)
 */

#include "bt_compat.h"
#include <sys/socket_proto.h>
#include <sys/tihdr.h>
#include <sys/ddi.h>
#include <sys/file.h>
#include <netbt/bluetooth.h>
#include <netbt/hci.h>

/* BSD ioctl encoding (sys/ioccom.h has the mask but not this) */
#ifndef IOCPARM_LEN
#define	IOCPARM_LEN(x)	(((x) >> 16) & IOCPARM_MASK)
#endif

typedef struct bt_sock {
	struct socket		bs_so;		/* first: the NetBSD socket */
	sock_upper_handle_t	bs_upper;
	sock_upcalls_t		*bs_upcalls;
	cred_t			*bs_cred;
	sock_connid_t		bs_connid;	/* of the last connect */
	boolean_t		bs_flowctl;	/* receive buffer full */
	int			(*bs_ctloutput)(int, struct socket *,
				    struct sockopt *);
} bt_sock_t;

#define	SO2BS(so)	((bt_sock_t *)(so)->so_glue)

extern const struct pr_usrreqs hci_usrreqs;
extern int hci_ctloutput(int, struct socket *, struct sockopt *);
extern const struct pr_usrreqs l2cap_usrreqs;
extern int l2cap_ctloutput(int, struct socket *, struct sockopt *);

/* the protocols, by socket type and protocol number */
static const struct bt_proto {
	int			bp_type;
	int			bp_proto;
	const struct pr_usrreqs	*bp_usrreqs;
	int			(*bp_ctloutput)(int, struct socket *,
				    struct sockopt *);
	uint_t			bp_smode;
} bt_protos[] = {
	{ SOCK_RAW, BTPROTO_HCI, &hci_usrreqs, hci_ctloutput, SM_ATOMIC },
	{ SOCK_SEQPACKET, BTPROTO_L2CAP, &l2cap_usrreqs, l2cap_ctloutput,
	    SM_ATOMIC | SM_CONNREQUIRED },
};

static sock_downcalls_t bt_downcalls;

/*
 * ------------------------------------------------------------------
 * up: from netbt (bt_lock held)
 * ------------------------------------------------------------------
 */

/* an mbuf packet as an mblk; NULL when out of memory */
static mblk_t *
bt_mbuf_to_mblk(struct mbuf *m)
{
	int len = m_length(m);
	mblk_t *mp;

	if ((mp = allocb(MAX(len, 1), BPRI_MED)) == NULL)
		return (NULL);
	m_copydata(m, 0, len, mp->b_wptr);
	mp->b_wptr += len;
	return (mp);
}

int
bt_so_deliver(struct socket *so, const struct sockaddr *sa, struct mbuf *m,
    struct mbuf *ctl)
{
	bt_sock_t *bs = SO2BS(so);
	struct T_unitdata_ind *tu;
	mblk_t *mp0, *mp;
	size_t tusz = sizeof (*tu) + sizeof (struct sockaddr_bt);
	int len = m_length(m), error;

	/* a full receive buffer drops records, as sbappendaddr() does */
	if (bs->bs_upcalls == NULL || bs->bs_flowctl)
		return (0);
	if (sa == NULL) {
		/*
		 * A connected (L2CAP) socket's record: T_DATA_IND before the
		 * data, as sockfs would merge plain M_DATA into a stream and
		 * SOCK_SEQPACKET keeps each record.
		 */
		struct T_data_ind *td;

		if ((mp0 = allocb(sizeof (*td), BPRI_MED)) == NULL)
			return (0);
		if ((mp = bt_mbuf_to_mblk(m)) == NULL) {
			freeb(mp0);
			return (0);
		}
		mp0->b_datap->db_type = M_PROTO;
		td = (struct T_data_ind *)mp0->b_rptr;
		td->PRIM_type = T_DATA_IND;
		td->MORE_flag = 0;
		mp0->b_wptr = mp0->b_rptr + sizeof (*td);
		linkb(mp0, mp);
		m_freem(m);
		m_freem(ctl);
		if (bs->bs_upcalls->su_recv(bs->bs_upper, mp0, len, 0,
		    &error, NULL) < 0 && error == ENOSPC)
			bs->bs_flowctl = B_TRUE;
		return (1);
	}
	if ((mp0 = allocb(tusz, BPRI_MED)) == NULL)
		return (0);
	if ((mp = bt_mbuf_to_mblk(m)) == NULL) {
		freeb(mp0);
		return (0);
	}
	bzero(mp0->b_rptr, tusz);
	mp0->b_datap->db_type = M_PROTO;
	mp0->b_wptr = mp0->b_rptr + tusz;
	tu = (struct T_unitdata_ind *)mp0->b_rptr;
	tu->PRIM_type = T_UNITDATA_IND;
	tu->SRC_length = sizeof (struct sockaddr_bt);
	tu->SRC_offset = sizeof (*tu);
	if (sa != NULL)
		bcopy(sa, mp0->b_rptr + sizeof (*tu),
		    sizeof (struct sockaddr_bt));
	linkb(mp0, mp);

	m_freem(m);
	m_freem(ctl);
	/* queued; when the buffer is full now, drop until sockfs drained it */
	if (bs->bs_upcalls->su_recv(bs->bs_upper, mp0, len, 0, &error,
	    NULL) < 0 && error == ENOSPC)
		bs->bs_flowctl = B_TRUE;
	return (1);
}

void
bt_so_state(struct socket *so, int what)
{
	bt_sock_t *bs = SO2BS(so);

	if (bs->bs_upcalls == NULL)
		return;
	switch (what) {
	case BT_SO_CONNECTED:
		bs->bs_upcalls->su_connected(bs->bs_upper, bs->bs_connid,
		    NULL, -1);
		break;
	case BT_SO_DISCONNECTED:
		(void) bs->bs_upcalls->su_disconnected(bs->bs_upper,
		    bs->bs_connid, so->so_error);
		break;
	case BT_SO_CANTSENDMORE:
		bs->bs_upcalls->su_opctl(bs->bs_upper, SOCK_OPCTL_SHUT_SEND, 0);
		break;
	default:
		break;
	}
}

/* listening sockets come with L2CAP/RFCOMM/SCO (M2) */
struct socket *
bt_so_newconn(struct socket *head)
{
	(void) head;
	return (NULL);
}

/*
 * ------------------------------------------------------------------
 * down: from sockfs
 * ------------------------------------------------------------------
 */

static sock_lower_handle_t
bt_sock_create(int family, int type, int proto, sock_downcalls_t **dcp,
    uint_t *smodep, int *errorp, int flags, cred_t *cr)
{
	const struct bt_proto *bp = NULL;
	bt_sock_t *bs;
	int i, err;

	if (family != AF_BLUETOOTH) {
		*errorp = EAFNOSUPPORT;
		return (NULL);
	}
	for (i = 0; i < ARRAY_SIZE(bt_protos); i++) {
		if (bt_protos[i].bp_type == type &&
		    bt_protos[i].bp_proto == proto)
			bp = &bt_protos[i];
	}
	if (bp == NULL) {
		*errorp = EPROTONOSUPPORT;
		return (NULL);
	}

	bs = kmem_zalloc(sizeof (*bs), (flags & SOCKET_NOSLEEP) ?
	    KM_NOSLEEP : KM_SLEEP);
	if (bs == NULL) {
		*errorp = ENOMEM;
		return (NULL);
	}
	bs->bs_so.so_type = type;
	bs->bs_so.so_proto = proto;
	bs->bs_so.so_usrreqs = bp->bp_usrreqs;
	bs->bs_so.so_glue = bs;
	bs->bs_ctloutput = bp->bp_ctloutput;
	bs->bs_cred = cr;
	crhold(cr);

	mutex_enter(bt_lock);
	bs->bs_so.so_lock = bt_lock;
	err = bp->bp_usrreqs->pr_attach(&bs->bs_so, proto);
	mutex_exit(bt_lock);
	if (err != 0) {
		crfree(cr);
		kmem_free(bs, sizeof (*bs));
		*errorp = err;
		return (NULL);
	}

	*dcp = &bt_downcalls;
	*smodep = bp->bp_smode;
	*errorp = 0;
	return ((sock_lower_handle_t)bs);
}

static void
bt_sd_activate(sock_lower_handle_t lh, sock_upper_handle_t uh,
    sock_upcalls_t *up, int flags, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sock_proto_props sopp;

	mutex_enter(bt_lock);
	bs->bs_upper = uh;
	bs->bs_upcalls = up;
	mutex_exit(bt_lock);

	bzero(&sopp, sizeof (sopp));
	sopp.sopp_flags = SOCKOPT_RCVHIWAT | SOCKOPT_MAXBLK | SOCKOPT_WROFF;
	sopp.sopp_rxhiwat = MAX(bs->bs_so.so_rcv.sb_hiwat, 4096);
	sopp.sopp_maxblk = INFPSZ;
	sopp.sopp_wroff = 0;
	up->su_set_proto_props(uh, &sopp);
}

static int
bt_sockaddr_in(const struct sockaddr *sa, socklen_t len,
    struct sockaddr_bt *sb)
{
	if (sa == NULL || len < sizeof (struct sockaddr_bt))
		return (EINVAL);
	bcopy(sa, sb, sizeof (*sb));
	/* callers on illumos may leave bt_len 0: it is implied */
	if (sb->bt_len == 0)
		sb->bt_len = sizeof (*sb);
	return (0);
}

static int
bt_sd_bind(sock_lower_handle_t lh, struct sockaddr *sa, socklen_t len,
    cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sockaddr_bt sb;
	int err;

	if ((err = bt_sockaddr_in(sa, len, &sb)) != 0)
		return (err);
	mutex_enter(bt_lock);
	err = bs->bs_so.so_usrreqs->pr_bind(&bs->bs_so,
	    (struct sockaddr *)&sb, curlwp);
	mutex_exit(bt_lock);
	return (err);
}

static int
bt_sd_listen(sock_lower_handle_t lh, int backlog, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	int err;

	mutex_enter(bt_lock);
	err = bs->bs_so.so_usrreqs->pr_listen(&bs->bs_so, curlwp);
	mutex_exit(bt_lock);
	return (err);
}

static int
bt_sd_connect(sock_lower_handle_t lh, const struct sockaddr *sa,
    socklen_t len, sock_connid_t *id, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sockaddr_bt sb;
	int err;

	if ((err = bt_sockaddr_in(sa, len, &sb)) != 0)
		return (err);
	mutex_enter(bt_lock);
	/* sockfs waits until su_connected() reports this id */
	*id = ++bs->bs_connid;
	err = bs->bs_so.so_usrreqs->pr_connect(&bs->bs_so,
	    (struct sockaddr *)&sb, curlwp);
	if (err == 0 && !(bs->bs_so.so_state & SS_ISCONNECTED))
		err = EINPROGRESS;	/* su_connected() follows */
	mutex_exit(bt_lock);
	return (err);
}

static int
bt_sd_getname(sock_lower_handle_t lh, struct sockaddr *sa, socklen_t *lenp,
    boolean_t peer)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sockaddr_bt sb;
	int err;

	bzero(&sb, sizeof (sb));
	mutex_enter(bt_lock);
	if (peer)
		err = bs->bs_so.so_usrreqs->pr_peeraddr(&bs->bs_so,
		    (struct sockaddr *)&sb);
	else
		err = bs->bs_so.so_usrreqs->pr_sockaddr(&bs->bs_so,
		    (struct sockaddr *)&sb);
	mutex_exit(bt_lock);
	if (err != 0)
		return (err);
	sb.bt_family = AF_BLUETOOTH;
	bcopy(&sb, sa, MIN(*lenp, sizeof (sb)));
	*lenp = sizeof (sb);
	return (0);
}

static int
bt_sd_getpeername(sock_lower_handle_t lh, struct sockaddr *sa,
    socklen_t *lenp, cred_t *cr)
{
	return (bt_sd_getname(lh, sa, lenp, B_TRUE));
}

static int
bt_sd_getsockname(sock_lower_handle_t lh, struct sockaddr *sa,
    socklen_t *lenp, cred_t *cr)
{
	return (bt_sd_getname(lh, sa, lenp, B_FALSE));
}

/*
 * SOL_SOCKET: what sockfs leaves to the protocol.  Buffer sizes are the
 * socket buffers' limits; SO_TIMESTAMP is the flag netbt tests; the rest
 * of the generic options are accepted (as by netbt's NetBSD socket layer)
 * and have no effect.
 */
static int
bt_sockopt_socket(bt_sock_t *bs, int name, const void *val, socklen_t len)
{
	int v;

	switch (name) {
	case SO_RCVTIMEO:
	case SO_SNDTIMEO:
	case SO_LINGER:
		return (0);
	default:
		break;
	}
	if (len < sizeof (int))
		return (EINVAL);
	v = *(const int *)val;
	switch (name) {
	case SO_RCVBUF:
		if (v <= 0)
			return (EINVAL);
		mutex_enter(bt_lock);
		bs->bs_so.so_rcv.sb_hiwat = v;
		mutex_exit(bt_lock);
		if (bs->bs_upcalls != NULL) {
			struct sock_proto_props sopp;

			bzero(&sopp, sizeof (sopp));
			sopp.sopp_flags = SOCKOPT_RCVHIWAT;
			sopp.sopp_rxhiwat = v;
			bs->bs_upcalls->su_set_proto_props(bs->bs_upper, &sopp);
		}
		return (0);
	case SO_SNDBUF:
		if (v <= 0)
			return (EINVAL);
		mutex_enter(bt_lock);
		bs->bs_so.so_snd.sb_hiwat = v;
		mutex_exit(bt_lock);
		return (0);
	case SO_TIMESTAMP:
	case SO_DEBUG:
	case SO_KEEPALIVE:
	case SO_DONTROUTE:
	case SO_BROADCAST:
	case SO_REUSEADDR:
	case SO_OOBINLINE:
		mutex_enter(bt_lock);
		if (v)
			bs->bs_so.so_options |= name;
		else
			bs->bs_so.so_options &= ~name;
		mutex_exit(bt_lock);
		return (0);
	default:
		return (ENOPROTOOPT);
	}
}

/* protocol levels go to netbt */
static int
bt_sd_getsockopt(sock_lower_handle_t lh, int level, int name, void *val,
    socklen_t *lenp, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sockopt sopt;
	int err;

	if (level == SOL_SOCKET) {
		int v;

		switch (name) {
		case SO_RCVBUF:
			v = bs->bs_so.so_rcv.sb_hiwat;
			break;
		case SO_SNDBUF:
			v = bs->bs_so.so_snd.sb_hiwat;
			break;
		case SO_TIMESTAMP:
			v = (bs->bs_so.so_options & SO_TIMESTAMP) != 0;
			break;
		default:
			return (ENOPROTOOPT);
		}
		if (*lenp < sizeof (int))
			return (EINVAL);
		*(int *)val = v;
		*lenp = sizeof (int);
		return (0);
	}
	if (bs->bs_ctloutput == NULL)
		return (ENOPROTOOPT);
	sopt.sopt_level = level;
	sopt.sopt_name = name;
	sopt.sopt_data = val;
	sopt.sopt_size = *lenp;
	mutex_enter(bt_lock);
	err = bs->bs_ctloutput(PRCO_GETOPT, &bs->bs_so, &sopt);
	mutex_exit(bt_lock);
	if (err == 0)
		*lenp = sopt.sopt_size;
	return (err);
}

static int
bt_sd_setsockopt(sock_lower_handle_t lh, int level, int name,
    const void *val, socklen_t len, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sockopt sopt;
	int err;

	if (level == SOL_SOCKET)
		return (bt_sockopt_socket(bs, name, val, len));
	if (bs->bs_ctloutput == NULL)
		return (ENOPROTOOPT);
	sopt.sopt_level = level;
	sopt.sopt_name = name;
	sopt.sopt_data = (void *)val;
	sopt.sopt_size = len;
	mutex_enter(bt_lock);
	err = bs->bs_ctloutput(PRCO_SETOPT, &bs->bs_so, &sopt);
	mutex_exit(bt_lock);
	return (err);
}

static int
bt_sd_send(sock_lower_handle_t lh, mblk_t *mp, struct nmsghdr *msg,
    cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	struct sockaddr_bt sb, *sbp = NULL;
	struct mbuf *m;
	mblk_t *bp;
	int off = 0, err;

	if (msg != NULL && msg->msg_name != NULL) {
		if ((err = bt_sockaddr_in(msg->msg_name, msg->msg_namelen,
		    &sb)) != 0) {
			freemsg(mp);
			return (err);
		}
		sbp = &sb;
	}

	if ((m = m_gethdr(M_WAITOK, MT_DATA)) == NULL) {
		freemsg(mp);
		return (ENOBUFS);
	}
	m->m_len = m->m_pkthdr.len = 0;
	for (bp = mp; bp != NULL; bp = bp->b_cont) {
		int l = MBLKL(bp);

		if (l > 0) {
			m_copyback(m, off, l, bp->b_rptr);
			off += l;
		}
	}
	freemsg(mp);
	if (m_length(m) != off) {
		m_freem(m);
		return (ENOBUFS);
	}

	mutex_enter(bt_lock);
	if (bs->bs_so.so_state & BT_SS_CANTSENDMORE)
		err = EPIPE;
	else if (sbspace(&bs->bs_so.so_snd) < off)
		err = ENOBUFS;
	else
		err = 0;
	if (err == 0) {
		err = bs->bs_so.so_usrreqs->pr_send(&bs->bs_so, m,
		    (struct sockaddr *)sbp, NULL, curlwp);
		m = NULL;		/* pr_send consumes it */
	}
	mutex_exit(bt_lock);
	if (m != NULL)
		m_freem(m);
	return (err);
}

static int
bt_sd_shutdown(sock_lower_handle_t lh, int how, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	int err = 0;

	if (how == SHUT_WR || how == SHUT_RDWR) {
		mutex_enter(bt_lock);
		err = bs->bs_so.so_usrreqs->pr_shutdown(&bs->bs_so);
		mutex_exit(bt_lock);
	}
	return (err);
}

static void
bt_sd_clr_flowctrl(sock_lower_handle_t lh)
{
	bt_sock_t *bs = (bt_sock_t *)lh;

	mutex_enter(bt_lock);
	bs->bs_flowctl = B_FALSE;
	mutex_exit(bt_lock);
}

/*
 * The Bluetooth ioctls ('b' group: SIOCGBTINFO, SIOCSBTFLAGS, ...) carry
 * a struct in the BSD way (size and direction in the command).
 */
static int
bt_sd_ioctl(sock_lower_handle_t lh, int cmd, intptr_t arg, int mode,
    int32_t *rvalp, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;
	size_t size = IOCPARM_LEN((uint_t)cmd);
	void *buf;
	int err;

	if (((cmd >> 8) & 0xff) != 'b')
		return (EINVAL);
	if (size == 0 || size > IOCPARM_MASK)
		return (EINVAL);
	buf = kmem_zalloc(size, KM_SLEEP);
	if ((cmd & IOC_IN) &&
	    ddi_copyin((void *)arg, buf, size, mode) != 0) {
		kmem_free(buf, size);
		return (EFAULT);
	}
	/*
	 * Without bt_lock: NetBSD calls pr_ioctl unlocked (ifioctl), and
	 * hci_ioctl takes bt_lock itself (holding it here was a recursive
	 * mutex_enter panic on the first SIOCGBTINFO).
	 */
	/*
	 * Sign-extended, as the int-valued _IOWR() constants netbt
	 * compares with (0xffffffffc0386205 for SIOCGBTINFO).
	 */
	err = bs->bs_so.so_usrreqs->pr_ioctl(&bs->bs_so,
	    (unsigned long)(long)cmd, buf, NULL);
	if (err == EPASSTHROUGH)
		err = EINVAL;
	if (err == 0 && (cmd & IOC_OUT) &&
	    ddi_copyout(buf, (void *)arg, size, mode) != 0)
		err = EFAULT;
	kmem_free(buf, size);
	*rvalp = 0;
	return (err);
}

static int
bt_sd_close(sock_lower_handle_t lh, int flag, cred_t *cr)
{
	bt_sock_t *bs = (bt_sock_t *)lh;

	mutex_enter(bt_lock);
	bs->bs_upcalls = NULL;		/* nothing goes up any more */
	bs->bs_so.so_usrreqs->pr_detach(&bs->bs_so);
	mutex_exit(bt_lock);
	crfree(bs->bs_cred);
	kmem_free(bs, sizeof (*bs));
	return (0);
}

static sock_downcalls_t bt_downcalls = {
	bt_sd_activate,
	sock_accept_notsupp,
	bt_sd_bind,
	bt_sd_listen,
	bt_sd_connect,
	bt_sd_getpeername,
	bt_sd_getsockname,
	bt_sd_getsockopt,
	bt_sd_setsockopt,
	bt_sd_send,
	NULL,
	NULL,
	NULL,		/* sd_poll: sockfs polls its own receive queue */
	bt_sd_shutdown,
	bt_sd_clr_flowctrl,
	bt_sd_ioctl,
	bt_sd_close,
};

smod_reg_t bt_smod_info = {
	SOCKMOD_VERSION,
	"bluetooth",
	SOCK_UC_VERSION,
	SOCK_DC_VERSION,
	bt_sock_create,
	NULL
};
