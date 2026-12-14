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
 * bt_compat.c: the NetBSD kernel interfaces of bt_compat.h for the netbt
 * protocol core, for the illumos kernel and for the userland unit test.
 */

#include "bt_compat.h"

/* the real ones here, not NetBSD's forms of bt_compat.h */
#undef malloc
#undef free
#undef mutex_init
#undef cv_init

/*
 * ------------------------------------------------------------------
 * allocation
 * ------------------------------------------------------------------
 */

#if defined(BT_USERTEST)
#define	BT_KALLOC(sz, sleep)	calloc(1, (sz))
#define	BT_KFREE(p, sz)		free((p))

/* kmem(9) for the netbt files that use it directly (hci_socket.c) */
void *
kmem_alloc(size_t sz, int fl)
{
	(void) fl;
	return (malloc(sz));
}

void *
kmem_zalloc(size_t sz, int fl)
{
	(void) fl;
	return (calloc(1, sz));
}

void
kmem_free(void *p, size_t sz)
{
	(void) sz;
	free(p);
}
#else
#define	BT_KALLOC(sz, sleep)	kmem_zalloc((sz), (sleep) ? KM_SLEEP : KM_NOSLEEP)
#define	BT_KFREE(p, sz)		kmem_free((p), (sz))
#endif

/* malloc(9): a size header in front, since free(9) has no size */
typedef struct bt_mhdr {
	size_t		bm_size;	/* whole allocation */
	uint64_t	bm_pad;		/* keeps the payload 16-byte aligned */
} bt_mhdr_t;

void *
bt_malloc(size_t sz, int flags)
{
	bt_mhdr_t *h;

	h = BT_KALLOC(sizeof (*h) + sz, (flags & M_WAITOK) != 0);
	if (h == NULL)
		return (NULL);
	h->bm_size = sizeof (*h) + sz;
	return (h + 1);		/* always zeroed: M_ZERO is free */
}

void
bt_free(void *p)
{
	bt_mhdr_t *h;

	if (p == NULL)
		return;
	h = (bt_mhdr_t *)p - 1;
	BT_KFREE(h, h->bm_size);
}

/* pool(9) */
void
bt_pool_init(struct pool *pp, size_t sz, const char *name)
{
	pp->pr_name = name;
	pp->pr_size = sz;
#if !defined(BT_USERTEST)
	pp->pr_cache = kmem_cache_create((char *)name, sz, 0, NULL, NULL,
	    NULL, NULL, NULL, 0);
#endif
}

void
bt_pool_destroy(struct pool *pp)
{
#if !defined(BT_USERTEST)
	if (pp->pr_cache != NULL)
		kmem_cache_destroy(pp->pr_cache);
	pp->pr_cache = NULL;
#endif
}

void *
bt_pool_get(struct pool *pp, int flags)
{
	void *p;

#if defined(BT_USERTEST)
	p = calloc(1, pp->pr_size);
#else
	p = kmem_cache_alloc(pp->pr_cache,
	    (flags & PR_WAITOK) ? KM_SLEEP : KM_NOSLEEP);
#endif
	if (p != NULL && (flags & PR_ZERO))
		bzero(p, pp->pr_size);
	return (p);
}

void
bt_pool_put(struct pool *pp, void *p)
{
#if defined(BT_USERTEST)
	free(p);
#else
	kmem_cache_free(pp->pr_cache, p);
#endif
}

/*
 * ------------------------------------------------------------------
 * mbuf
 * ------------------------------------------------------------------
 */

static struct mbuf *
m_alloc(int how, int type, int flags, size_t bufsize)
{
	struct mbuf *m;
	size_t sz = sizeof (struct mbuf);

	if (bufsize > MLEN)
		sz += bufsize;
	m = BT_KALLOC(sz, (how & M_WAITOK) != 0);
	if (m == NULL)
		return (NULL);
	if (bufsize > MLEN) {
		m->m_buf = (char *)(m + 1);
		m->m_bufsize = bufsize;
	} else {
		m->m_buf = m->m_dat;
		m->m_bufsize = MLEN;
	}
	m->m_data = m->m_buf;
	m->m_type = type;
	m->m_flags = flags;
	return (m);
}

static void
m_dealloc(struct mbuf *m)
{
	size_t sz = sizeof (struct mbuf);

	if (m->m_buf != m->m_dat)
		sz += m->m_bufsize;
	BT_KFREE(m, sz);
}

struct mbuf *
m_get(int how, int type)
{
	return (m_alloc(how, type, 0, MLEN));
}

struct mbuf *
m_gethdr(int how, int type)
{
	struct mbuf *m = m_alloc(how, type, M_PKTHDR, MLEN);

	if (m != NULL)
		m->m_data += M_LEADROOM;	/* room for M_PREPEND */
	return (m);
}

struct mbuf *
m_getcl(int how, int type, int flags)
{
	return (m_alloc(how, type, flags & M_PKTHDR, MCLBYTES));
}

struct mbuf *
m_free(struct mbuf *m)
{
	struct mbuf *n = m->m_next;

	m_dealloc(m);
	return (n);
}

void
m_freem(struct mbuf *m)
{
	while (m != NULL)
		m = m_free(m);
}

int
m_length(const struct mbuf *m)
{
	int len = 0;

	for (; m != NULL; m = m->m_next)
		len += m->m_len;
	return (len);
}

/* trim len bytes from the head (len > 0) or the tail (len < 0) */
void
m_adj(struct mbuf *mp, int req_len)
{
	struct mbuf *m;
	int len = req_len;

	if (mp == NULL)
		return;
	if (len >= 0) {
		for (m = mp; m != NULL && len > 0; m = m->m_next) {
			if (m->m_len <= len) {
				len -= m->m_len;
				m->m_data += m->m_len;
				m->m_len = 0;
			} else {
				m->m_data += len;
				m->m_len -= len;
				len = 0;
			}
		}
		if (mp->m_flags & M_PKTHDR)
			mp->m_pkthdr.len -= (req_len - len);
	} else {
		int total = m_length(mp);
		int keep = total + len;

		if (keep < 0)
			keep = 0;
		for (m = mp; m != NULL; m = m->m_next) {
			if (m->m_len >= keep) {
				m->m_len = keep;
				keep = 0;
			} else {
				keep -= m->m_len;
			}
		}
		if (mp->m_flags & M_PKTHDR)
			mp->m_pkthdr.len = m_length(mp);
	}
}

void
m_copydata(struct mbuf *m, int off, int len, void *vp)
{
	char *cp = vp;
	int count;

	ASSERT(off >= 0 && len >= 0);
	while (off > 0) {
		ASSERT(m != NULL);
		if (off < m->m_len)
			break;
		off -= m->m_len;
		m = m->m_next;
	}
	while (len > 0) {
		ASSERT(m != NULL);
		count = MIN(m->m_len - off, len);
		bcopy(mtod(m, char *) + off, cp, count);
		len -= count;
		cp += count;
		off = 0;
		m = m->m_next;
	}
}

/*
 * Copy len bytes from vp into the chain at off, extending the chain
 * (zero-filled) as needed.  NetBSD's m_copyback has no error return
 * either: a failed extension leaves the packet short, which the callers'
 * later length checks catch.
 */
void
m_copyback(struct mbuf *m0, int off, int len, const void *vp)
{
	const char *cp = vp;
	struct mbuf *m, *n;
	int total, need = off + len, count;

	if (m0 == NULL || len <= 0)
		return;
	/* extend the chain to off + len bytes */
	for (m = m0; m->m_next != NULL; m = m->m_next)
		;
	total = m_length(m0);
	while (total < need) {
		int grow = MIN(need - total, M_TRAILINGSPACE(m));

		if (grow > 0) {
			bzero(mtod(m, char *) + m->m_len, grow);
			m->m_len += grow;
			total += grow;
			continue;
		}
		if ((n = m_get(M_DONTWAIT, m->m_type)) == NULL)
			break;
		m->m_next = n;
		m = n;
	}
	if (total < need)
		need = total;
	len = need - off;
	/* copy */
	for (m = m0; m != NULL && off >= m->m_len; m = m->m_next)
		off -= m->m_len;
	while (len > 0 && m != NULL) {
		count = MIN(m->m_len - off, len);
		bcopy(cp, mtod(m, char *) + off, count);
		cp += count;
		len -= count;
		off = 0;
		m = m->m_next;
	}
	if (m0->m_flags & M_PKTHDR)
		m0->m_pkthdr.len = m_length(m0);
}

/* a deep copy of len bytes at off (the netbt core only copies whole) */
struct mbuf *
m_copym(struct mbuf *m, int off, int len, int how)
{
	struct mbuf *n;
	int total;

	total = m_length(m);
	if (len == M_COPYALL || off + len > total)
		len = total - off;
	if (len < 0)
		return (NULL);
	n = m_alloc(how, m->m_type, m->m_flags & M_PKTHDR,
	    MAX(len + M_LEADROOM, MLEN));
	if (n == NULL)
		return (NULL);
	n->m_data += M_LEADROOM;
	m_copydata(m, off, len, n->m_data);
	n->m_len = len;
	if (m->m_flags & M_PKTHDR) {
		n->m_pkthdr = m->m_pkthdr;
		n->m_pkthdr.len = len;
	}
	return (n);
}

struct mbuf *
m_copypacket(struct mbuf *m, int how)
{
	return (m_copym(m, 0, M_COPYALL, how));
}

/*
 * Split the packet at len0: m keeps the first len0 bytes, the returned
 * packet (with a packet header) holds the rest.
 */
struct mbuf *
m_split(struct mbuf *m0, int len0, int how)
{
	struct mbuf *n;
	int total = m_length(m0);
	int rest = total - len0;

	if (rest < 0)
		return (NULL);
	n = m_alloc(how, m0->m_type, M_PKTHDR, MAX(rest + M_LEADROOM, MLEN));
	if (n == NULL)
		return (NULL);
	n->m_data += M_LEADROOM;
	m_copydata(m0, len0, rest, n->m_data);
	n->m_len = rest;
	n->m_pkthdr.len = rest;
	m_adj(m0, -rest);
	return (n);
}

/* append n's data to m (n's packet header is dropped) */
void
m_cat(struct mbuf *m, struct mbuf *n)
{
	while (m->m_next != NULL)
		m = m->m_next;
	m->m_next = n;
	if (n != NULL)
		n->m_flags &= ~M_PKTHDR;
}

struct mbuf *
m_prepend(struct mbuf *m, int plen, int how)
{
	struct mbuf *mn;

	if (M_LEADINGSPACE(m) >= plen) {
		m->m_data -= plen;
		m->m_len += plen;
	} else {
		mn = m_alloc(how, m->m_type, m->m_flags & M_PKTHDR, MLEN);
		if (mn == NULL) {
			m_freem(m);
			return (NULL);
		}
		if (m->m_flags & M_PKTHDR) {
			mn->m_pkthdr = m->m_pkthdr;
			m->m_flags &= ~M_PKTHDR;
		}
		mn->m_next = m;
		mn->m_data = mn->m_buf + mn->m_bufsize - plen;
		mn->m_len = plen;
		m = mn;
	}
	if (m->m_flags & M_PKTHDR)
		m->m_pkthdr.len += plen;
	return (m);
}

/* make the first len bytes contiguous in the first buffer */
struct mbuf *
m_pullup(struct mbuf *m, int len)
{
	struct mbuf *n;

	if (m->m_len >= len)
		return (m);
	if (m_length(m) < len) {
		m_freem(m);
		return (NULL);
	}
	n = m_copypacket(m, M_DONTWAIT);
	m_freem(m);
	return (n);
}

/*
 * ------------------------------------------------------------------
 * sockopt
 * ------------------------------------------------------------------
 */

int
sockopt_get(const struct sockopt *sopt, void *buf, size_t len)
{
	if (sopt->sopt_size != len)
		return (EINVAL);
	bcopy(sopt->sopt_data, buf, len);
	return (0);
}

int
sockopt_getint(const struct sockopt *sopt, int *v)
{
	return (sockopt_get(sopt, v, sizeof (int)));
}

int
sockopt_set(struct sockopt *sopt, const void *buf, size_t len)
{
	if (sopt->sopt_size < len)
		return (EINVAL);
	bcopy(buf, sopt->sopt_data, len);
	sopt->sopt_size = len;
	return (0);
}

/* an option for a protocol's own get/set, kernel side (up to 32 bytes) */
void
sockopt_init(struct sockopt *sopt, int level, int name, size_t size)
{
	bzero(sopt, sizeof (*sopt));
	sopt->sopt_level = level;
	sopt->sopt_name = name;
	sopt->sopt_data = sopt->sopt_buf;
	sopt->sopt_size = size != 0 && size < sizeof (sopt->sopt_buf) ?
	    size : sizeof (sopt->sopt_buf);
}

void
sockopt_destroy(struct sockopt *sopt)
{
	(void) sopt;
}

int
sockopt_setint(struct sockopt *sopt, int v)
{
	return (sockopt_set(sopt, &v, sizeof (int)));
}

/*
 * ------------------------------------------------------------------
 * locks, privilege, time
 * ------------------------------------------------------------------
 */

#if defined(BT_USERTEST)

static bt_kmutex_t bt_lock_store;
kmutex_t *bt_lock = &bt_lock_store;
int hz = 100;
int64_t bt_test_ticks;		/* the simulated clock */

void
bt_mutex_enter(bt_kmutex_t *m)
{
	assert(!m->m_held);
	m->m_held = 1;
}

void
bt_mutex_exit(bt_kmutex_t *m)
{
	assert(m->m_held);
	m->m_held = 0;
}

void
bt_mutex_init(kmutex_t *m)
{
	m->m_held = 0;
}

void
bt_cv_init(kcondvar_t *c)
{
	(void) c;
}

/*
 * The test's controller runs while the core waits: drop the lock, let
 * the hook deliver the controller's events and run the soft interrupts.
 * Woken (0) if anything ran, else the timeout.
 */
int (*bt_test_pump_hook)(void);

int
bt_cv_timedwait_sig(kcondvar_t *c, kmutex_t *m, int ticks)
{
	int n;

	(void) c; (void) ticks;
	m->m_held = 0;
	n = (bt_test_pump_hook != NULL) ? bt_test_pump_hook() : 0;
	m->m_held = 1;
	return (n > 0 ? 0 : EWOULDBLOCK);
}

void
bt_microtime(struct timeval *tv)
{
	tv->tv_sec = bt_test_ticks / hz;
	tv->tv_usec = (bt_test_ticks % hz) * (1000000 / hz);
}

/* netbt checks permissions only for a non-NULL credential */
kauth_cred_t
bt_cred_get(void)
{
	static int bt_test_cred;

	return (&bt_test_cred);
}

kauth_cred_t
bt_cred_dup(kauth_cred_t c)
{
	return (c);
}

void
bt_cred_free(kauth_cred_t c)
{
	(void) c;
}

/* the test runs as the privileged user */
int bt_test_unprivileged;
static kauth_scope_callback_t bt_kauth_cb;

kauth_listener_t
bt_kauth_listen(kauth_scope_callback_t cb)
{
	bt_kauth_cb = cb;
	return ((kauth_listener_t)&bt_kauth_cb);
}

void
bt_kauth_unlisten(void)
{
	bt_kauth_cb = NULL;
}

int
bt_kauth_device(kauth_cred_t cr, kauth_action_t act, void *a0, void *a1,
    void *a2, void *a3)
{
	if (!bt_test_unprivileged)
		return (0);
	if (bt_kauth_cb != NULL &&
	    bt_kauth_cb(cr, act, NULL, a0, a1, a2, a3) == KAUTH_RESULT_ALLOW)
		return (0);
	return (EPERM);
}

#else	/* the kernel */

static kmutex_t bt_lock_store;
kmutex_t *bt_lock = &bt_lock_store;

void
bt_mutex_init(kmutex_t *m)
{
	mutex_init(m, NULL, MUTEX_DRIVER, NULL);
}
/* bt_compat.h maps the 3-argument form; the 4-argument one is above */

void
bt_cv_init(kcondvar_t *c)
{
	cv_init(c, NULL, CV_DRIVER, NULL);
}

/*
 * NetBSD: 0 when woken, EWOULDBLOCK on timeout, EINTR/ERESTART on a
 * signal.  illumos cv_reltimedwait_sig: >0 woken, 0 signal, -1 timeout.
 */
int
bt_cv_timedwait_sig(kcondvar_t *c, kmutex_t *m, int ticks)
{
	clock_t r;

	r = cv_reltimedwait_sig(c, m, (clock_t)ticks, TR_CLOCK_TICK);
	if (r > 0)
		return (0);
	return (r == 0 ? EINTR : EWOULDBLOCK);
}

void
bt_microtime(struct timeval *tv)
{
	timestruc_t ts;

	gethrestime(&ts);
	tv->tv_sec = ts.tv_sec;
	tv->tv_usec = ts.tv_nsec / 1000;
}

kauth_cred_t
bt_cred_get(void)
{
	return (CRED());
}

kauth_cred_t
bt_cred_dup(kauth_cred_t c)
{
	crhold((cred_t *)c);
	return (c);
}

void
bt_cred_free(kauth_cred_t c)
{
	crfree((cred_t *)c);
}

static kauth_scope_callback_t bt_kauth_cb;

kauth_listener_t
bt_kauth_listen(kauth_scope_callback_t cb)
{
	bt_kauth_cb = cb;
	return ((kauth_listener_t)&bt_kauth_cb);
}

void
bt_kauth_unlisten(void)
{
	bt_kauth_cb = NULL;
}

/*
 * The network configuration privilege may do everything (NetBSD: root);
 * others what hci_socket.c's listener allows.
 */
int
bt_kauth_device(kauth_cred_t cr, kauth_action_t act, void *a0, void *a1,
    void *a2, void *a3)
{
	if (secpolicy_net_config((cred_t *)cr, B_TRUE) == 0)
		return (0);
	if (bt_kauth_cb != NULL &&
	    bt_kauth_cb(cr, act, NULL, a0, a1, a2, a3) == KAUTH_RESULT_ALLOW)
		return (0);
	return (EPERM);
}

#endif

/*
 * ------------------------------------------------------------------
 * callout and softint
 * ------------------------------------------------------------------
 */

#if defined(BT_USERTEST)

static LIST_HEAD(, callout) bt_test_callouts =
    LIST_HEAD_INITIALIZER(bt_test_callouts);

void
bt_callout_init(callout_t *c)
{
	bzero(c, sizeof (*c));
}

void
bt_callout_setfunc(callout_t *c, void (*fn)(void *), void *arg)
{
	c->c_func = fn;
	c->c_arg = arg;
}

void
bt_callout_schedule(callout_t *c, int ticks)
{
	if (c->c_flags & CALLOUT_PENDING)
		LIST_REMOVE(c, c_list);
	c->c_flags |= CALLOUT_PENDING;
	c->c_due = bt_test_ticks + MAX(ticks, 1);
	LIST_INSERT_HEAD(&bt_test_callouts, c, c_list);
}

bool
bt_callout_stop(callout_t *c)
{
	bool expired = (c->c_flags & CALLOUT_INVOKING) != 0;

	if (c->c_flags & CALLOUT_PENDING) {
		LIST_REMOVE(c, c_list);
		c->c_flags &= ~CALLOUT_PENDING;
	}
	return (expired);
}

/* the test runs handlers synchronously: none is ever queued */
bool
bt_callout_halt(callout_t *c, kmutex_t *lock)
{
	(void) lock;
	return (bt_callout_stop(c));
}

void
bt_callout_destroy(callout_t *c)
{
	assert(!(c->c_flags & (CALLOUT_PENDING | CALLOUT_INVOKING)));
}

/* the test: advance the clock and run what expired */
int
bt_test_run_callouts(int64_t ticks)
{
	callout_t *c;
	int n = 0;

	bt_test_ticks += ticks;
again:
	LIST_FOREACH(c, &bt_test_callouts, c_list) {
		if (c->c_due <= bt_test_ticks) {
			LIST_REMOVE(c, c_list);
			c->c_flags &= ~CALLOUT_PENDING;
			c->c_flags |= CALLOUT_INVOKING;
			c->c_func(c->c_arg);
			n++;
			goto again;
		}
	}
	return (n);
}

typedef struct bt_softint {
	void	(*si_fn)(void *);
	void	*si_arg;
	int	si_pending;
	LIST_ENTRY(bt_softint) si_list;
} bt_softint_t;

static LIST_HEAD(, bt_softint) bt_test_softints =
    LIST_HEAD_INITIALIZER(bt_test_softints);

void *
bt_softint_establish(void (*fn)(void *), void *arg)
{
	bt_softint_t *si = calloc(1, sizeof (*si));

	si->si_fn = fn;
	si->si_arg = arg;
	LIST_INSERT_HEAD(&bt_test_softints, si, si_list);
	return (si);
}

void
bt_softint_schedule(void *p)
{
	((bt_softint_t *)p)->si_pending = 1;
}

void
bt_softint_disestablish(void *p)
{
	bt_softint_t *si = p;

	LIST_REMOVE(si, si_list);
	free(si);
}

/* the test: run the pending soft interrupts until none is left */
int
bt_test_run_softints(void)
{
	bt_softint_t *si;
	int n = 0;

again:
	LIST_FOREACH(si, &bt_test_softints, si_list) {
		if (si->si_pending) {
			si->si_pending = 0;
			si->si_fn(si->si_arg);
			n++;
			goto again;
		}
	}
	return (n);
}

int
bt_core_init(void)
{
	return (0);
}

void
bt_core_fini(void)
{
}

#else	/* the kernel */

/*
 * One single-threaded taskq runs every callout handler and soft
 * interrupt, as NetBSD's softnet context: handlers take bt_lock
 * themselves.
 */
static taskq_t *bt_tq;
static kmutex_t bt_callout_lock;	/* c_flags/c_gen/c_tid; never blocks */

static void
bt_callout_task(void *arg)
{
	callout_t *c = arg;

	mutex_enter(&bt_callout_lock);
	c->c_queued = false;
	mutex_exit(&bt_callout_lock);
	c->c_func(c->c_arg);	/* the handler takes bt_lock, acks */
}

/* timeout(9F) context: decide, never block, never take bt_lock */
static void
bt_callout_fire(void *arg)
{
	callout_t *c = arg;
	bool run = false;

	mutex_enter(&bt_callout_lock);
	if ((c->c_flags & CALLOUT_PENDING) && c->c_armgen == c->c_gen) {
		c->c_flags &= ~CALLOUT_PENDING;
		c->c_flags |= CALLOUT_INVOKING;
		c->c_tid = 0;
		/* one queued run covers a refire before it ran */
		run = !c->c_queued;
		c->c_queued = true;
	}
	mutex_exit(&bt_callout_lock);
	if (run)
		taskq_dispatch_ent(bt_tq, bt_callout_task, c, 0, &c->c_tqent);
}

void
bt_callout_init(callout_t *c)
{
	bzero(c, sizeof (*c));		/* also c_tqent */
}

void
bt_callout_setfunc(callout_t *c, void (*fn)(void *), void *arg)
{
	c->c_func = fn;
	c->c_arg = arg;
}

/* untimeout an armed id; the trampoline never blocks, so this is safe */
static void
bt_callout_disarm(callout_t *c)
{
	timeout_id_t tid;

	mutex_enter(&bt_callout_lock);
	tid = c->c_tid;
	c->c_tid = 0;
	c->c_gen++;
	mutex_exit(&bt_callout_lock);
	if (tid != 0)
		(void) untimeout(tid);
}

void
bt_callout_schedule(callout_t *c, int ticks)
{
	timeout_id_t tid;

	bt_callout_disarm(c);
	mutex_enter(&bt_callout_lock);
	c->c_flags |= CALLOUT_PENDING;
	c->c_armgen = c->c_gen;
	mutex_exit(&bt_callout_lock);
	tid = timeout(bt_callout_fire, c, (clock_t)MAX(ticks, 1));
	mutex_enter(&bt_callout_lock);
	if (c->c_armgen == c->c_gen && (c->c_flags & CALLOUT_PENDING))
		c->c_tid = tid;
	mutex_exit(&bt_callout_lock);
}

bool
bt_callout_stop(callout_t *c)
{
	bool expired;

	bt_callout_disarm(c);
	mutex_enter(&bt_callout_lock);
	c->c_flags &= ~CALLOUT_PENDING;
	expired = (c->c_flags & CALLOUT_INVOKING) != 0;
	mutex_exit(&bt_callout_lock);
	return (expired);
}

/*
 * callout_stop(), then wait for a handler already queued or running (it
 * takes the interlock, bt_lock: drop it for the wait).  Never from a
 * bt_tq task.
 */
bool
bt_callout_halt(callout_t *c, kmutex_t *lock)
{
	bool expired, locked;

	expired = bt_callout_stop(c);
	if (!expired)
		return (false);
	locked = lock != NULL && mutex_owned(lock);
	if (locked)
		mutex_exit(lock);
	taskq_wait(bt_tq);
	if (locked)
		mutex_enter(lock);
	return (true);
}

void
bt_callout_destroy(callout_t *c)
{
	bt_callout_disarm(c);
	ASSERT(!(c->c_flags & (CALLOUT_PENDING | CALLOUT_INVOKING)));
}

typedef struct bt_softint {
	void		(*si_fn)(void *);
	void		*si_arg;
	kmutex_t	si_lock;
	bool		si_pending;
	bool		si_dying;
	taskq_ent_t	si_tqent;
} bt_softint_t;

static void
bt_softint_task(void *arg)
{
	bt_softint_t *si = arg;

	mutex_enter(&si->si_lock);
	si->si_pending = false;
	mutex_exit(&si->si_lock);
	si->si_fn(si->si_arg);
}

void *
bt_softint_establish(void (*fn)(void *), void *arg)
{
	bt_softint_t *si = kmem_zalloc(sizeof (*si), KM_SLEEP);

	si->si_fn = fn;
	si->si_arg = arg;
	mutex_init(&si->si_lock, NULL, MUTEX_DRIVER, NULL);
	return (si);
}

/* from any context, coalescing as NetBSD's softint_schedule */
void
bt_softint_schedule(void *p)
{
	bt_softint_t *si = p;
	bool dispatch;

	mutex_enter(&si->si_lock);
	dispatch = !si->si_pending && !si->si_dying;
	si->si_pending = true;
	mutex_exit(&si->si_lock);
	if (dispatch)
		taskq_dispatch_ent(bt_tq, bt_softint_task, si, 0,
		    &si->si_tqent);
}

void
bt_softint_disestablish(void *p)
{
	bt_softint_t *si = p;

	bool locked = mutex_owned(bt_lock);

	mutex_enter(&si->si_lock);
	si->si_dying = true;
	mutex_exit(&si->si_lock);
	/*
	 * Wait for a queued or running handler; never called from a bt_tq
	 * task.  hci_disable() comes here holding bt_lock, which the handler
	 * (hci_intr) and the callouts in the same taskq take: drop it for
	 * the wait, as hci_disable() itself does around config_detach().
	 */
	if (locked)
		mutex_exit(bt_lock);
	taskq_wait(bt_tq);
	if (locked)
		mutex_enter(bt_lock);
	mutex_destroy(&si->si_lock);
	kmem_free(si, sizeof (*si));
}

int
bt_core_init(void)
{
	mutex_init(&bt_lock_store, NULL, MUTEX_DRIVER, NULL);
	mutex_init(&bt_callout_lock, NULL, MUTEX_DRIVER, NULL);
	bt_tq = taskq_create("bluetooth", 1, minclsyspri, 4, 64,
	    TASKQ_PREPOPULATE);
	return (bt_tq != NULL ? 0 : ENOMEM);
}

void
bt_core_fini(void)
{
	taskq_destroy(bt_tq);
	mutex_destroy(&bt_callout_lock);
	mutex_destroy(&bt_lock_store);
}

#endif
