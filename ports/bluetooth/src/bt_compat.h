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
 * bt_compat.h: the NetBSD kernel interfaces that NetBSD's netbt protocol
 * core (sys/netbt hci_*.c, l2cap_*.c, sco_upper.c) uses, on illumos.
 *
 * Included first in every netbt file (gcc -include), before the file's
 * own includes; the NetBSD-only headers it then includes (sys/mbuf.h,
 * sys/device.h, ...) are the stubs in src/compat/, which come back here.
 *
 * Two builds:
 *   _KERNEL       the illumos kernel module (misc/bluetooth)
 *   BT_USERTEST   the userland unit test (files/bt_core_test.c): single
 *                 thread, a simulated clock, the same mbuf code
 *
 * What is mapped:
 *   mbuf        an own small mbuf implementation (bt_compat.c): chains of
 *               kmem buffers with a packet header; converted to and from
 *               mblk_t only at the edges (ubt, sockbt)
 *   MBUFQ       NetBSD's mbuf queue macros
 *   malloc/free NetBSD's malloc(9) with type and flags, over kmem with a
 *               size header (free(9) has no size)
 *   pool        pool(9) over kmem_cache
 *   callout     callout(9) with NetBSD's pending/invoking/ack semantics:
 *               a timeout(9F) trampoline that never blocks marks the
 *               callout invoking and hands it to the bt taskq, so
 *               callout_stop()/callout_destroy() under bt_lock cannot
 *               deadlock against a running handler; callout_halt()
 *               also waits for a queued or running handler, dropping
 *               the interlock (never from a bt taskq task)
 *   softint     softint(9) as a coalescing taskq dispatch
 *   mutex/cv    NetBSD's 3- and 2-argument forms
 *   device_t    struct bt_device (name for device_xname, the driver's dip
 *               and softc)
 *   sockopt     struct sockopt as the sockbt glue fills it
 *   kauth       privilege checks (secpolicy_net_rawaccess etc.)
 */

#ifndef _BT_COMPAT_H
#define	_BT_COMPAT_H

#if defined(BT_USERTEST)
#undef _KERNEL
#include <sys/types.h>
#include <sys/param.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/queue.h>
#include <sys/sysmacros.h>
#include <sys/ioccom.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <assert.h>
#define	_KERNEL		1	/* the netbt headers' kernel parts */
#else	/* the illumos kernel */
#include <sys/types.h>
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/stream.h>
#include <sys/stropts.h>
#include <sys/socketvar.h>
#include <sys/queue.h>
#include <sys/sysmacros.h>
#include <sys/stdbool.h>
#include <sys/errno.h>
#include <sys/debug.h>
#include <sys/kmem.h>
#include <sys/ksynch.h>
#include <sys/mutex.h>
#include <sys/condvar.h>
#include <sys/taskq.h>
#include <sys/taskq_impl.h>	/* taskq_ent_t, taskq_dispatch_ent */
#include <sys/disp.h>		/* minclsyspri */
#include <sys/cmn_err.h>
#include <sys/byteorder.h>
#include <sys/sunddi.h>
#include <sys/cred.h>
#include <sys/policy.h>
#include <sys/strsun.h>
#endif

#if defined(BT_USERTEST)
#include <stdarg.h>
#include <strings.h>
#else
#include <sys/varargs.h>
#endif

/*
 * illumos' sys/queue.h SIMPLEQ_REMOVE_AFTER passes one argument to the
 * two-argument SIMPLEQ_NEXT, so SIMPLEQ_REMOVE does not compile; the
 * NetBSD definition (to be fixed in illumos-gate as well).
 */
#undef SIMPLEQ_REMOVE_AFTER
#define	SIMPLEQ_REMOVE_AFTER(head, elm, field) do {			\
	if ((SIMPLEQ_NEXT((elm), field) =				\
	    SIMPLEQ_NEXT(SIMPLEQ_NEXT((elm), field), field)) == NULL)	\
		(head)->sqh_last = &SIMPLEQ_NEXT((elm), field);		\
} while (0)

/*
 * NetBSD's sys/cdefs.h
 */
#define	__KERNEL_RCSID(n, s)
#ifndef __packed
#define	__packed	__attribute__((__packed__))
#endif
#ifndef __unused
#define	__unused	__attribute__((__unused__))
#endif
#define	__diagused	__unused
#define	__predict_false(e)	__builtin_expect((e) != 0, 0)
#define	__predict_true(e)	__builtin_expect((e) != 0, 1)
#define	__arraycount(a)		(sizeof (a) / sizeof ((a)[0]))
#ifndef __aligned
#define	__aligned(x)	__attribute__((__aligned__(x)))
#endif

/*
 * Byte order (NetBSD sys/endian.h)
 */
#if defined(BT_USERTEST)
#include <sys/byteorder.h>
#endif
#ifdef _BIG_ENDIAN
#define	htole16(x)	BSWAP_16((uint16_t)(x))
#define	le16toh(x)	BSWAP_16((uint16_t)(x))
#define	htole32(x)	BSWAP_32((uint32_t)(x))
#define	le32toh(x)	BSWAP_32((uint32_t)(x))
#define	htobe16(x)	((uint16_t)(x))
#define	be16toh(x)	((uint16_t)(x))
#else
#define	htole16(x)	((uint16_t)(x))
#define	le16toh(x)	((uint16_t)(x))
#define	htole32(x)	((uint32_t)(x))
#define	le32toh(x)	((uint32_t)(x))
#define	htobe16(x)	BSWAP_16((uint16_t)(x))
#define	be16toh(x)	BSWAP_16((uint16_t)(x))
#endif

/* NetBSD sys/endian.h: unaligned little-endian stores */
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
	le16enc(p, v & 0xffff);
	le16enc((uint8_t *)p + 2, v >> 16);
}

static inline void
le64enc(void *p, uint64_t v)
{
	le32enc(p, v & 0xffffffffU);
	le32enc((uint8_t *)p + 4, v >> 32);
}

static inline uint16_t
le16dec(const void *p)
{
	const uint8_t *b = p;

	return (b[0] | (b[1] << 8));
}

#define	KASSERT(e)	ASSERT(e)
#if defined(BT_USERTEST)
#ifndef ASSERT
#define	ASSERT(e)	assert(e)
#endif
#endif

/*
 * Locking.  NetBSD's netbt runs under one global mutex, bt_lock (a
 * kmutex_t * from mutex_obj_alloc); the device queues have their own.
 */
#if defined(BT_USERTEST)
typedef struct { int m_held; } bt_kmutex_t;
typedef struct { int cv_dummy; } bt_kcondvar_t;
#define	kmutex_t	bt_kmutex_t
#define	kcondvar_t	bt_kcondvar_t
#define	MUTEX_DRIVER	0
#define	MUTEX_DEFAULT	0
#define	mutex_enter(m)	bt_mutex_enter(m)
#define	mutex_exit(m)	bt_mutex_exit(m)
#define	mutex_owned(m)	((m)->m_held)
#define	MUTEX_HELD(m)	((m)->m_held)
void	bt_mutex_enter(bt_kmutex_t *);
void	bt_mutex_exit(bt_kmutex_t *);
#define	cv_broadcast(c)		((void)(c))
#define	cv_destroy(c)		((void)(c))
#define	mutex_destroy(m)	((void)(m))
#define	panic(...)		(printf(__VA_ARGS__), abort())
#endif
/* NetBSD: mutex_init(m, type, ipl), cv_init(cv, wmesg) */
#undef mutex_init
#define	mutex_init(m, t, ipl)	bt_mutex_init((m))
#undef cv_init
#define	cv_init(c, wmesg)	bt_cv_init((c))
#define	cv_timedwait_sig(c, m, ticks)	bt_cv_timedwait_sig((c), (m), (ticks))
void	bt_mutex_init(kmutex_t *);
void	bt_cv_init(kcondvar_t *);
int	bt_cv_timedwait_sig(kcondvar_t *, kmutex_t *, int);

#define	IPL_NONE	0
#define	IPL_SOFTNET	1
#define	IPL_NET		2
#define	IPL_TTY		3
#define	IPL_USB		4
#define	IPL_SCHED	5

extern kmutex_t *bt_lock;

#if defined(BT_USERTEST)
extern int hz;
#endif

/*
 * printf: the kernel's printf(9F) exists on illumos; aprint_* go to it.
 */
#define	aprint_error(...)	printf(__VA_ARGS__)
#define	aprint_normal(...)	printf(__VA_ARGS__)
#define	aprint_verbose(...)	((void)0)
#define	aprint_error_dev(d, ...)	\
	(printf("%s: ", device_xname(d)), printf(__VA_ARGS__))
#define	aprint_normal_dev(d, ...)	\
	(printf("%s: ", device_xname(d)), printf(__VA_ARGS__))

/*
 * device_t: the attachment of a transport driver (ubt, bth4) to the core
 */
struct bt_device {
	char		bd_name[32];	/* "ubt0" */
	void		*bd_dip;	/* dev_info_t * of the driver */
	void		*bd_softc;	/* the driver's soft state */
};
typedef struct bt_device *device_t;
#define	device_xname(d)		((d) != NULL ? (d)->bd_name : "bt?")
#define	device_private(d)	((d)->bd_softc)
/* bthub(4) (the per-unit autoconf parent of bthidev/btsco) is not used */
#define	config_found(p, a, pr, f)	((device_t)NULL)
#define	config_detach(d, f)		bt_config_detach((d))
static inline int
bt_config_detach(device_t d)
{
	(void) d;
	return (0);
}
#define	DETACH_FORCE		1
#define	CFARGS(...)		0
#define	CFARGS_NONE		0

/*
 * time
 */
#define	microtime(tv)	bt_microtime((tv))
void	bt_microtime(struct timeval *);

/*
 * malloc(9) / free(9)
 */
#define	M_NOWAIT	0x0001
#define	M_WAITOK	0x0002
#define	M_ZERO		0x0100
#define	MALLOC_DECLARE(t)	extern int t ## _dummy
#define	MALLOC_DEFINE(t, s, l)	int t ## _dummy
#undef malloc
#undef free
#define	malloc(sz, type, fl)	bt_malloc((sz), (fl))
#define	free(p, type)		bt_free((p))
void	*bt_malloc(size_t, int);
void	bt_free(void *);

/*
 * pool(9)
 */
struct pool {
	const char	*pr_name;
	size_t		pr_size;
#if !defined(BT_USERTEST)
	kmem_cache_t	*pr_cache;
#endif
};
#define	PR_NOWAIT	0x0001
#define	PR_WAITOK	0x0002
#define	PR_ZERO		0x0100
#define	pool_init(pp, sz, al, ao, fl, name, pa, ipl)	\
	bt_pool_init((pp), (sz), (name))
#define	pool_destroy(pp)	bt_pool_destroy((pp))
#define	pool_get(pp, fl)	bt_pool_get((pp), (fl))
#define	pool_put(pp, p)		bt_pool_put((pp), (p))
void	bt_pool_init(struct pool *, size_t, const char *);
void	bt_pool_destroy(struct pool *);
void	*bt_pool_get(struct pool *, int);
void	bt_pool_put(struct pool *, void *);

/*
 * callout(9)
 */
typedef struct callout {
	void		(*c_func)(void *);
	void		*c_arg;
	int		c_flags;	/* CALLOUT_PENDING | CALLOUT_INVOKING */
	uint64_t	c_gen;		/* bumped by every schedule/stop */
#if defined(BT_USERTEST)
	int64_t		c_due;		/* simulated ticks */
	LIST_ENTRY(callout) c_list;
#else
	timeout_id_t	c_tid;
	uint64_t	c_armgen;	/* c_gen when c_tid was armed */
	bool		c_queued;	/* c_tqent dispatched, not yet run */
	taskq_ent_t	c_tqent;	/* zeroed: taskq_dispatch_ent */
#endif
} callout_t;
#define	CALLOUT_PENDING		0x01
#define	CALLOUT_INVOKING	0x02
#define	CALLOUT_MPSAFE		0
#define	callout_init(c, fl)		bt_callout_init((c))
#define	callout_setfunc(c, f, a)	bt_callout_setfunc((c), (f), (a))
#define	callout_schedule(c, ticks)	bt_callout_schedule((c), (ticks))
#define	callout_reset(c, ticks, f, a)	\
	(bt_callout_setfunc((c), (f), (a)), bt_callout_schedule((c), (ticks)))
#define	callout_stop(c)			bt_callout_stop((c))
#define	callout_halt(c, l)		bt_callout_halt((c), (l))
#define	callout_destroy(c)		bt_callout_destroy((c))
#define	callout_pending(c)		(((c)->c_flags & CALLOUT_PENDING) != 0)
#define	callout_invoking(c)		(((c)->c_flags & CALLOUT_INVOKING) != 0)
#define	callout_ack(c)			((c)->c_flags &= ~CALLOUT_INVOKING)
void	bt_callout_init(callout_t *);
void	bt_callout_setfunc(callout_t *, void (*)(void *), void *);
void	bt_callout_schedule(callout_t *, int);
bool	bt_callout_stop(callout_t *);
bool	bt_callout_halt(callout_t *, kmutex_t *);
void	bt_callout_destroy(callout_t *);

/*
 * softint(9)
 */
#define	SOFTINT_NET	0
#define	SOFTINT_SERIAL	1
#define	SOFTINT_MPSAFE	0
#define	softint_establish(lvl, fn, arg)	bt_softint_establish((fn), (arg))
#define	softint_schedule(si)		bt_softint_schedule((si))
#define	softint_disestablish(si)	bt_softint_disestablish((si))
void	*bt_softint_establish(void (*)(void *), void *);
void	bt_softint_schedule(void *);
void	bt_softint_disestablish(void *);

/*
 * mbuf(9): an own minimal implementation (bt_compat.c)
 */
#define	MT_DATA		1
#define	MT_HEADER	2
#define	M_DONTWAIT	M_NOWAIT
#define	M_WAIT		M_WAITOK
#define	M_PKTHDR	0x0001
#define	M_EOR		0x0002
#define	M_PROTO1	0x0010		/* netbt: first ACL fragment */
#define	M_LINK0		0x0020		/* netbt: incoming packet (hci_mtap) */
#define	MLEN		512		/* buffer of an mbuf */
#define	MHLEN		(MLEN - 64)	/* usable after the prepend room */
#define	MCLBYTES	2048
#define	M_LEADROOM	64

struct pkthdr {
	int		len;		/* length of the whole packet */
	void		*ctx;		/* M_SETCTX/M_GETCTX */
};

struct mbuf {
	struct mbuf	*m_next;	/* next buffer of this packet */
	struct mbuf	*m_nextpkt;	/* next packet (MBUFQ) */
	char		*m_data;	/* start of the data */
	int		m_len;		/* bytes in this buffer */
	int		m_flags;
	short		m_type;
	struct pkthdr	m_pkthdr;
	size_t		m_bufsize;
	char		*m_buf;		/* m_bufsize bytes */
	char		m_dat[MLEN];	/* the default buffer */
};

#define	mtod(m, t)		((t)((m)->m_data))
#define	M_LEADINGSPACE(m)	((m)->m_data - (m)->m_buf)
#define	M_TRAILINGSPACE(m)	\
	((int)((m)->m_buf + (m)->m_bufsize - ((m)->m_data + (m)->m_len)))
#define	M_GETCTX(m, t)		((t)(m)->m_pkthdr.ctx)
#define	M_SETCTX(m, c)		((void)((m)->m_pkthdr.ctx = (void *)(c)))
#define	M_PREPEND(m, plen, how)	((m) = m_prepend((m), (plen), (how)))
#define	M_ALIGN(m, len)		\
	((m)->m_data = (m)->m_buf + (((m)->m_bufsize - (len)) & ~(sizeof (long) - 1)))
#define	MH_ALIGN(m, len)	M_ALIGN((m), (len))

struct mbuf	*m_get(int, int);
struct mbuf	*m_gethdr(int, int);
struct mbuf	*m_getcl(int, int, int);
struct mbuf	*m_free(struct mbuf *);
void		m_freem(struct mbuf *);
void		m_adj(struct mbuf *, int);
void		m_copydata(struct mbuf *, int, int, void *);
void		m_copyback(struct mbuf *, int, int, const void *);
struct mbuf	*m_copypacket(struct mbuf *, int);
struct mbuf	*m_copym(struct mbuf *, int, int, int);
struct mbuf	*m_split(struct mbuf *, int, int);
void		m_cat(struct mbuf *, struct mbuf *);
struct mbuf	*m_prepend(struct mbuf *, int, int);
struct mbuf	*m_pullup(struct mbuf *, int);
int		m_length(const struct mbuf *);
#define	M_COPYALL	1000000000

/* NetBSD sys/mbuf.h MBUFQ */
#define	MBUFQ_HEAD(name)					\
	struct name { struct mbuf *mq_first; struct mbuf **mq_last; }
#define	MBUFQ_INIT(q)	do {					\
	(q)->mq_first = NULL;					\
	(q)->mq_last = &(q)->mq_first;				\
} while (0)
#define	MBUFQ_ENQUEUE(q, m)	do {				\
	(m)->m_nextpkt = NULL;					\
	*(q)->mq_last = (m);					\
	(q)->mq_last = &(m)->m_nextpkt;				\
} while (0)
#define	MBUFQ_PREPEND(q, m)	do {				\
	if (((m)->m_nextpkt = (q)->mq_first) == NULL)		\
		(q)->mq_last = &(m)->m_nextpkt;			\
	(q)->mq_first = (m);					\
} while (0)
#define	MBUFQ_DEQUEUE(q, m)	do {				\
	if (((m) = (q)->mq_first) != NULL) {			\
		if (((q)->mq_first = (m)->m_nextpkt) == NULL)	\
			(q)->mq_last = &(q)->mq_first;		\
		else						\
			(m)->m_nextpkt = NULL;			\
	}							\
} while (0)
#define	MBUFQ_DRAIN(q)	do {					\
	struct mbuf *__m0;					\
	while ((__m0 = (q)->mq_first) != NULL) {		\
		(q)->mq_first = __m0->m_nextpkt;		\
		m_freem(__m0);					\
	}							\
	(q)->mq_last = &(q)->mq_first;				\
} while (0)
#define	MBUFQ_FIRST(q)		((q)->mq_first)
#define	MBUFQ_NEXT(m)		((m)->m_nextpkt)
#define	MBUFQ_LAST(q)		\
	((q)->mq_first == NULL ? NULL :				\
	    (struct mbuf *)((char *)(q)->mq_last -			\
	    offsetof(struct mbuf, m_nextpkt)))

/*
 * sockopt(9): filled by the sockbt glue from setsockopt/getsockopt
 */
struct sockopt {
	int	sopt_level;
	int	sopt_name;
	void	*sopt_data;	/* kernel buffer */
	size_t	sopt_size;	/* set: bytes given; get: room, then used */
	uint64_t sopt_buf[4];	/* sockopt_init()'s small buffer */
};
void	sockopt_init(struct sockopt *, int, int, size_t);
void	sockopt_destroy(struct sockopt *);
int	sockopt_get(const struct sockopt *, void *, size_t);
int	sockopt_getint(const struct sockopt *, int *);
int	sockopt_set(struct sockopt *, const void *, size_t);
int	sockopt_setint(struct sockopt *, int);
#define	PRCO_GETOPT	0
#define	PRCO_SETOPT	1

/*
 * kauth(9): privilege for HCI commands and unit configuration.
 * NetBSD: root may do everything (secmodel_suser), and hci_socket.c's
 * listener on the device scope allows unprivileged users the harmless
 * commands and events.  Here: the network configuration privilege may
 * do everything, else the registered listener decides.
 */
#if defined(BT_USERTEST)
typedef const void *kauth_cred_t;
#else
typedef const struct cred *kauth_cred_t;
#endif
typedef int kauth_action_t;
typedef int (*kauth_scope_callback_t)(kauth_cred_t, kauth_action_t, void *,
    void *, void *, void *, void *);
typedef void *kauth_listener_t;
#define	KAUTH_SCOPE_DEVICE			"org.netbsd.kauth.device"
#define	KAUTH_RESULT_ALLOW			0
#define	KAUTH_RESULT_DENY			1
#define	KAUTH_RESULT_DEFER			2
#define	KAUTH_DEVICE_BLUETOOTH_SETPRIV		1
#define	KAUTH_DEVICE_BLUETOOTH_SEND		2
#define	KAUTH_DEVICE_BLUETOOTH_RECV		3
#define	KAUTH_DEVICE_BLUETOOTH_BCSP		4
#define	KAUTH_DEVICE_BLUETOOTH_BTUART		5
#define	KAUTH_ARG(x)	((void *)(uintptr_t)(x))
#define	kauth_cred_get()		bt_cred_get()
#define	kauth_cred_dup(c)		bt_cred_dup((c))
#define	kauth_cred_free(c)		bt_cred_free((c))
#define	kauth_listen_scope(s, cb, cookie)	bt_kauth_listen((cb))
#define	kauth_unlisten_scope(l)		bt_kauth_unlisten()
#define	kauth_authorize_device(cr, act, a0, a1, a2, a3)	\
	bt_kauth_device((cr), (act), (a0), (a1), (a2), (a3))
kauth_cred_t	bt_cred_get(void);
kauth_cred_t	bt_cred_dup(kauth_cred_t);
void		bt_cred_free(kauth_cred_t);
kauth_listener_t bt_kauth_listen(kauth_scope_callback_t);
void		bt_kauth_unlisten(void);
int		bt_kauth_device(kauth_cred_t, kauth_action_t, void *, void *,
		    void *, void *);

/*
 * AF_BLUETOOTH: not in illumos' sys/socket.h yet; 33 (AF_MAX 32 + 1) as
 * the osnet patch will add it
 */
#ifndef AF_BLUETOOTH
#define	AF_BLUETOOTH	33
#endif

/* NetBSD errno values illumos lacks */
#ifndef EPASSTHROUGH
#define	EPASSTHROUGH	(-4)
#endif

#include "bt_socket.h"

/* the global init of the protocol core (bt_compat.c) */
int	bt_core_init(void);
void	bt_core_fini(void);

#endif	/* _BT_COMPAT_H */
