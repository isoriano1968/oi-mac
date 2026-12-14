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
 * bt_socket.h: the part of NetBSD's socket layer that netbt's
 * socket files (hci_socket.c, l2cap_socket.c, ...) use -- struct socket,
 * sockbuf, pr_usrreqs and the so/sb functions -- so they compile unmodified.  On illumos a struct socket
 * is the lower half of a sockfs socket (bt_sock.c): what NetBSD appends
 * to so_rcv goes up with su_recv(), soisconnected() is su_connected(),
 * and so on.  In the userland test the same functions report to the test.
 */

#ifndef _BT_SOCKET_H
#define	_BT_SOCKET_H

struct mbuf;
struct lwp;
struct ifnet;
struct stat;
struct socket;

/* a socket buffer: a list of records (m_nextpkt), only counted */
struct sockbuf {
	struct mbuf	*sb_mb;		/* first record */
	struct mbuf	**sb_lastrecord;
	unsigned long	sb_cc;		/* bytes queued */
	unsigned long	sb_hiwat;	/* limit */
	int		sb_rcv;		/* so_rcv: records go up to sockfs */
};

struct socket {
	void		*so_pcb;	/* the netbt protocol control block */
	kmutex_t	*so_lock;	/* bt_lock */
	short		so_type;	/* SOCK_RAW, SOCK_SEQPACKET, ... */
	short		so_proto;	/* BTPROTO_* */
	int		so_state;	/* SS_* (bt_socket.c) */
	int		so_options;	/* SO_* the protocols look at */
	int		so_linger;	/* SO_LINGER seconds (L2CAP disconnect) */
	int		so_error;	/* set by the protocol on disconnect */
	struct sockbuf	so_rcv;
	struct sockbuf	so_snd;
	const struct pr_usrreqs *so_usrreqs;
	void		*so_glue;	/* bt_sock.c's sockfs side / the test */
};

/* so_state bits netbt sets and tests (NetBSD values) */
#ifndef SS_ISCONNECTED
#define	SS_ISCONNECTED		0x0002
#endif
#define	BT_SS_ISCONNECTING	0x0004
#define	BT_SS_ISDISCONNECTING	0x0008
#define	BT_SS_CANTSENDMORE	0x0010

struct pr_usrreqs {
	int	(*pr_attach)(struct socket *, int);
	void	(*pr_detach)(struct socket *);
	int	(*pr_accept)(struct socket *, struct sockaddr *);
	int	(*pr_connect)(struct socket *, struct sockaddr *, struct lwp *);
	int	(*pr_connect2)(struct socket *, struct socket *);
	int	(*pr_bind)(struct socket *, struct sockaddr *, struct lwp *);
	int	(*pr_listen)(struct socket *, struct lwp *);
	int	(*pr_disconnect)(struct socket *);
	int	(*pr_shutdown)(struct socket *);
	int	(*pr_abort)(struct socket *);
	int	(*pr_ioctl)(struct socket *, unsigned long, void *,
		    struct ifnet *);
	int	(*pr_stat)(struct socket *, struct stat *);
	int	(*pr_peeraddr)(struct socket *, struct sockaddr *);
	int	(*pr_sockaddr)(struct socket *, struct sockaddr *);
	int	(*pr_rcvd)(struct socket *, int, struct lwp *);
	int	(*pr_recvoob)(struct socket *, struct mbuf *, int);
	int	(*pr_send)(struct socket *, struct mbuf *, struct sockaddr *,
		    struct mbuf *, struct lwp *);
	int	(*pr_sendoob)(struct socket *, struct mbuf *, struct mbuf *);
	int	(*pr_purgeif)(struct socket *, struct ifnet *);
};

/*
 * NetBSD's PR_WRAP_USRREQS(name) makes name_op_wrapper functions that
 * take the kernel lock around name_op; netbt then renames name_op to the
 * wrapper for its pr_usrreqs table.  Here the wrappers just call through.
 */
#define	PR_WRAP_USRREQS(name)						\
static int name##_attach_wrapper(struct socket *a, int b)		\
	{ return (name##_attach(a, b)); }				\
static void name##_detach_wrapper(struct socket *a)			\
	{ name##_detach(a); }						\
static int name##_accept_wrapper(struct socket *a, struct sockaddr *b) \
	{ return (name##_accept(a, b)); }				\
static int name##_bind_wrapper(struct socket *a, struct sockaddr *b,	\
    struct lwp *c) { return (name##_bind(a, b, c)); }			\
static int name##_listen_wrapper(struct socket *a, struct lwp *b)	\
	{ return (name##_listen(a, b)); }				\
static int name##_connect_wrapper(struct socket *a, struct sockaddr *b, \
    struct lwp *c) { return (name##_connect(a, b, c)); }		\
static int name##_connect2_wrapper(struct socket *a, struct socket *b) \
	{ return (name##_connect2(a, b)); }				\
static int name##_disconnect_wrapper(struct socket *a)			\
	{ return (name##_disconnect(a)); }				\
static int name##_shutdown_wrapper(struct socket *a)			\
	{ return (name##_shutdown(a)); }				\
static int name##_abort_wrapper(struct socket *a)			\
	{ return (name##_abort(a)); }					\
static int name##_ioctl_wrapper(struct socket *a, unsigned long b,	\
    void *c, struct ifnet *d) { return (name##_ioctl(a, b, c, d)); }	\
static int name##_stat_wrapper(struct socket *a, struct stat *b)	\
	{ return (name##_stat(a, b)); }					\
static int name##_peeraddr_wrapper(struct socket *a, struct sockaddr *b) \
	{ return (name##_peeraddr(a, b)); }				\
static int name##_sockaddr_wrapper(struct socket *a, struct sockaddr *b) \
	{ return (name##_sockaddr(a, b)); }				\
static int name##_rcvd_wrapper(struct socket *a, int b, struct lwp *c) \
	{ return (name##_rcvd(a, b, c)); }				\
static int name##_recvoob_wrapper(struct socket *a, struct mbuf *b,	\
    int c) { return (name##_recvoob(a, b, c)); }			\
static int name##_send_wrapper(struct socket *a, struct mbuf *b,	\
    struct sockaddr *c, struct mbuf *d, struct lwp *e)			\
	{ return (name##_send(a, b, c, d, e)); }			\
static int name##_sendoob_wrapper(struct socket *a, struct mbuf *b,	\
    struct mbuf *c) { return (name##_sendoob(a, b, c)); }		\
static int name##_purgeif_wrapper(struct socket *a, struct ifnet *b)	\
	{ return (name##_purgeif(a, b)); }

/* the calling thread: only its credential is used */
struct lwp {
	kauth_cred_t	l_cred;
};
/* only curlwp->l_cred is read: a compound literal of this expression */
#define	curlwp		(&(struct lwp){ .l_cred = bt_cred_get() })

/* socket locking: every netbt socket uses bt_lock */
#define	solock(so)		mutex_enter((so)->so_lock)
#define	sounlock(so)		mutex_exit((so)->so_lock)
#define	solocked(so)		mutex_owned((so)->so_lock)
#define	mutex_obj_hold(m)	((void)(m))
#define	mutex_obj_free(m)	((void)(m))

/*
 * illumos sockfs has functions of the same names on its own sonodes
 * (soisconnected, socantsendmore, ...): ours are bt_ functions.
 */
#define	soreserve		bt_soreserve
#define	sbspace			bt_sbspace
#define	sbappendrecord		bt_sbappendrecord
#define	sbappendstream		bt_sbappendstream
#define	sbappendaddr		bt_sbappendaddr
#define	sbdroprecord		bt_sbdroprecord
#define	sbdrop			bt_sbdrop
#define	sbcreatecontrol		bt_sbcreatecontrol
#define	sorwakeup		bt_sorwakeup
#define	sowwakeup		bt_sowwakeup
#define	soisconnecting		bt_soisconnecting
#define	soisconnected		bt_soisconnected
#define	soisdisconnecting	bt_soisdisconnecting
#define	soisdisconnected	bt_soisdisconnected
#define	socantsendmore		bt_socantsendmore
#define	soabort			bt_soabort
#define	sonewconn		bt_sonewconn

int		soreserve(struct socket *, unsigned long, unsigned long);
long		sbspace(const struct sockbuf *);
void		sbappendrecord(struct sockbuf *, struct mbuf *);
void		sbappendstream(struct sockbuf *, struct mbuf *);
int		sbappendaddr(struct sockbuf *, const struct sockaddr *,
		    struct mbuf *, struct mbuf *);
void		sbdroprecord(struct sockbuf *);
void		sbdrop(struct sockbuf *, int);
struct mbuf	*sbcreatecontrol(void *, int, int, int);
void		sorwakeup(struct socket *);
void		sowwakeup(struct socket *);
void		soisconnecting(struct socket *);
void		soisconnected(struct socket *);
void		soisdisconnecting(struct socket *);
void		soisdisconnected(struct socket *);
void		socantsendmore(struct socket *);
void		soabort(struct socket *);
struct socket	*sonewconn(struct socket *, bool);

/*
 * What bt_socket.c hands to the other side (bt_sock.c in the kernel,
 * the test in userland): a record for the receive side, connection
 * state changes, and new connections on a listening socket.
 */
int	bt_so_deliver(struct socket *, const struct sockaddr *,
	    struct mbuf *, struct mbuf *);
void	bt_so_state(struct socket *, int);
struct socket *bt_so_newconn(struct socket *);

#define	BT_SO_CONNECTED		1
#define	BT_SO_DISCONNECTED	2
#define	BT_SO_CANTSENDMORE	3
#define	BT_SO_WRITABLE		4

#endif	/* _BT_SOCKET_H */
