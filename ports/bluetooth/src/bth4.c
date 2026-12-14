/*
 * Copyright (c) 2006, 2007 KIYOHARA Takashi
 * Copyright 2026 isoriano1968
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * bth4: Bluetooth HCI over a serial line (H4), as a STREAMS module.
 *
 * NetBSD's btuart(4) is a tty line discipline; on illumos the same job
 * is a module pushed on the tty (see bth4.h for its use).  The receive
 * side follows btuart's packet assembly (type byte, header, payload, then
 * hci_input_event/acl/sco); the transmit side sends netbt's packets, which
 * already start with the type byte, down the stream.
 *
 * Locking: netbt calls the hci_if functions with bt_lock held; they take
 * bth4_t's b_lock and queue on the write side (putq), never calling down
 * directly.  The read side holds b_lock while it hands packets to netbt,
 * which only takes the unit's hci_devlock there.  Order: bt_lock, b_lock,
 * hci_devlock.
 */

#include "bt_compat.h"
#include <sys/modctl.h>
#include <sys/conf.h>
#include <sys/stat.h>
#include <sys/ddi.h>
#include <sys/sunddi.h>
#include <sys/stream.h>
#include <sys/stropts.h>
#include <sys/termios.h>
#include <netbt/bluetooth.h>
#include <netbt/hci.h>
#include "bth4.h"

#if defined(__x86)
#include <sys/acpi/acpi.h>
#include <sys/acpica.h>
#endif

/* receive states */
#define	BTH4_RX_TYPE	0	/* packet type byte */
#define	BTH4_RX_HDR	1	/* header after the type byte */
#define	BTH4_RX_DATA	2	/* payload */

/* the longest packet accepted (ACL: 4 header bytes + length) */
#define	BTH4_RX_MAX	(4 + 4096)

#define	BTH4_MAXUNITS	8

typedef struct bth4 {
	queue_t			*b_rq;
	queue_t			*b_wq;
	kmutex_t		b_lock;
	struct bt_device	b_dev;		/* netbt's device_t */
	struct hci_unit		*b_unit;	/* after BTH4_ATTACH */
	int			b_unitno;
	bool			b_enabled;	/* hci_if enable .. disable */

	int			b_state;	/* BTH4_RX_* */
	uint8_t			b_hdr[5];	/* type byte + header */
	int			b_hlen;
	int			b_hwant;	/* header bytes in all */
	int			b_plen;		/* payload length */
	int			b_want;		/* payload bytes missing */
	struct mbuf		*b_rxp;		/* packet being received */

	struct bt_stats		b_stats;
} bth4_t;

static kmutex_t bth4_units_lock;
static uint_t bth4_units;		/* bit n: bth4_<n> in use */

/*
 * ------------------------------------------------------------------
 * hci_if: from netbt, bt_lock held
 * ------------------------------------------------------------------
 */

static int
bth4_enable(device_t dev)
{
	bth4_t *b = device_private(dev);

	mutex_enter(&b->b_lock);
	b->b_enabled = true;
	b->b_state = BTH4_RX_TYPE;
	mutex_exit(&b->b_lock);
	return (0);
}

static void
bth4_disable(device_t dev)
{
	bth4_t *b = device_private(dev);

	mutex_enter(&b->b_lock);
	b->b_enabled = false;
	m_freem(b->b_rxp);
	b->b_rxp = NULL;
	b->b_state = BTH4_RX_TYPE;
	mutex_exit(&b->b_lock);
}

/* a packet to the controller: as one message on the write queue */
static bool
bth4_output(bth4_t *b, struct mbuf *m, uint32_t *count)
{
	int len = m_length(m);
	mblk_t *mp;

	mutex_enter(&b->b_lock);
	if (!b->b_enabled || (mp = allocb(len, BPRI_HI)) == NULL) {
		b->b_stats.err_tx++;
		mutex_exit(&b->b_lock);
		return (false);
	}
	m_copydata(m, 0, len, mp->b_wptr);
	mp->b_wptr += len;
	(*count)++;
	b->b_stats.byte_tx += len;
	mutex_exit(&b->b_lock);
	(void) putq(b->b_wq, mp);
	return (true);
}

static void
bth4_output_cmd(device_t dev, struct mbuf *m)
{
	bth4_t *b = device_private(dev);

	(void) bth4_output(b, m, &b->b_stats.cmd_tx);
	m_freem(m);
}

static void
bth4_output_acl(device_t dev, struct mbuf *m)
{
	bth4_t *b = device_private(dev);

	(void) bth4_output(b, m, &b->b_stats.acl_tx);
	m_freem(m);
}

/* SCO packets go back to netbt when sent, for its flow control */
static void
bth4_output_sco(device_t dev, struct mbuf *m)
{
	bth4_t *b = device_private(dev);

	if (!bth4_output(b, m, &b->b_stats.sco_tx))
		m_freem(m);
	else if (!hci_complete_sco(b->b_unit, m))	/* frees m */
		b->b_stats.err_tx++;
}

static void
bth4_stats(device_t dev, struct bt_stats *dest, int flush)
{
	bth4_t *b = device_private(dev);

	mutex_enter(&b->b_lock);
	bcopy(&b->b_stats, dest, sizeof (*dest));
	if (flush)
		bzero(&b->b_stats, sizeof (b->b_stats));
	mutex_exit(&b->b_lock);
}

static const struct hci_if bth4_hci = {
	.enable =	bth4_enable,
	.disable =	bth4_disable,
	.output_cmd =	bth4_output_cmd,
	.output_acl =	bth4_output_acl,
	.output_sco =	bth4_output_sco,
	.get_stats =	bth4_stats,
	.ipl =		IPL_TTY,
};

/*
 * ------------------------------------------------------------------
 * receive: H4 packets from the UART, b_lock held
 * ------------------------------------------------------------------
 */

static void
bth4_rx_drop(bth4_t *b)
{
	m_freem(b->b_rxp);
	b->b_rxp = NULL;
	b->b_state = BTH4_RX_TYPE;
	b->b_stats.err_rx++;
}

static void
bth4_rx_done(bth4_t *b)
{
	struct mbuf *m = b->b_rxp;
	bool ok;

	b->b_rxp = NULL;
	b->b_state = BTH4_RX_TYPE;
	switch (b->b_hdr[0]) {
	case HCI_EVENT_PKT:
		ok = hci_input_event(b->b_unit, m);
		b->b_stats.evt_rx++;
		break;
	case HCI_ACL_DATA_PKT:
		ok = hci_input_acl(b->b_unit, m);
		b->b_stats.acl_rx++;
		break;
	default:
		ok = hci_input_sco(b->b_unit, m);
		b->b_stats.sco_rx++;
		break;
	}
	if (!ok)
		b->b_stats.err_rx++;	/* netbt freed it */
}

static void
bth4_rx(bth4_t *b, const uint8_t *p, size_t n)
{
	size_t k;

	b->b_stats.byte_rx += n;
	while (n > 0) {
		switch (b->b_state) {
		case BTH4_RX_TYPE:
			b->b_hdr[0] = *p++;
			n--;
			b->b_hlen = 1;
			switch (b->b_hdr[0]) {
			case HCI_EVENT_PKT:
				b->b_hwant = sizeof (hci_event_hdr_t);
				break;
			case HCI_ACL_DATA_PKT:
				b->b_hwant = sizeof (hci_acldata_hdr_t);
				break;
			case HCI_SCO_DATA_PKT:
				b->b_hwant = sizeof (hci_scodata_hdr_t);
				break;
			default:
				/* lost sync: skip until a known type */
				b->b_stats.err_rx++;
				continue;
			}
			b->b_state = BTH4_RX_HDR;
			break;

		case BTH4_RX_HDR:
			k = MIN(n, (size_t)(b->b_hwant - b->b_hlen));
			bcopy(p, b->b_hdr + b->b_hlen, k);
			b->b_hlen += k;
			p += k;
			n -= k;
			if (b->b_hlen < b->b_hwant)
				break;
			/* netbt's header types include the type byte */
			switch (b->b_hdr[0]) {
			case HCI_EVENT_PKT:	/* type, event, length */
				b->b_plen = b->b_hdr[2];
				break;
			case HCI_ACL_DATA_PKT:	/* type, handle, length16 */
				b->b_plen = b->b_hdr[3] | (b->b_hdr[4] << 8);
				break;
			default:		/* type, handle, length */
				b->b_plen = b->b_hdr[3];
				break;
			}
			b->b_want = b->b_plen;
			if (b->b_hwant + b->b_want > BTH4_RX_MAX ||
			    (b->b_rxp = m_gethdr(M_DONTWAIT, MT_DATA)) ==
			    NULL) {
				bth4_rx_drop(b);
				break;
			}
			b->b_rxp->m_len = b->b_rxp->m_pkthdr.len = 0;
			m_copyback(b->b_rxp, 0, b->b_hwant, b->b_hdr);
			if (b->b_rxp->m_pkthdr.len != b->b_hwant)
				bth4_rx_drop(b);
			else if (b->b_want == 0)
				bth4_rx_done(b);
			else
				b->b_state = BTH4_RX_DATA;
			break;

		case BTH4_RX_DATA:
			k = MIN(n, (size_t)b->b_want);
			m_copyback(b->b_rxp, b->b_rxp->m_pkthdr.len, k, p);
			p += k;
			n -= k;
			b->b_want -= k;
			if (b->b_want > 0)
				break;
			if (b->b_rxp->m_pkthdr.len != b->b_hwant + b->b_plen) {
				bth4_rx_drop(b);	/* out of memory */
				break;
			}
			bth4_rx_done(b);
			break;
		}
	}
}

/*
 * ------------------------------------------------------------------
 * the controller's power
 * ------------------------------------------------------------------
 */

#if defined(__x86)
/*
 * Apple Macs: the Bluetooth device in ACPI (_HID BCM2E7C, under the UART)
 * has methods for the power (BTPU/BTPD: the embedded controller's BTPC)
 * and the device wake line (BTLP 0 = awake), as Linux' hci_bcm uses them.
 */
static ACPI_STATUS
bth4_acpi_found(ACPI_HANDLE h, UINT32 level, void *ctx, void **rv)
{
	*(ACPI_HANDLE *)ctx = h;
	return (AE_CTRL_TERMINATE);
}

static int
bth4_acpi_eval(ACPI_HANDLE h, const char *method, int arg)
{
	ACPI_OBJECT_LIST args;
	ACPI_OBJECT obj;

	obj.Type = ACPI_TYPE_INTEGER;
	obj.Integer.Value = arg;
	args.Count = 1;
	args.Pointer = &obj;
	return (ACPI_SUCCESS(AcpiEvaluateObject(h, (char *)method,
	    arg >= 0 ? &args : NULL, NULL)) ? 0 : EIO);
}

static int
bth4_power(int on)
{
	ACPI_HANDLE h = NULL, m;
	int err;

	if (ACPI_FAILURE(AcpiGetDevices("BCM2E7C", bth4_acpi_found, &h,
	    NULL)) || h == NULL)
		return (ENODEV);
	if (ACPI_FAILURE(AcpiGetHandle(h, "BTPU", &m)))
		return (ENOTSUP);
	if (on) {
		if ((err = bth4_acpi_eval(h, "BTPU", -1)) != 0)
			return (err);
		(void) bth4_acpi_eval(h, "BTLP", 0);	/* awake */
	} else {
		(void) bth4_acpi_eval(h, "BTLP", 1);
		if ((err = bth4_acpi_eval(h, "BTPD", -1)) != 0)
			return (err);
	}
	return (0);
}
#else
static int
bth4_power(int on)
{
	return (ENOTSUP);
}
#endif

/*
 * ------------------------------------------------------------------
 * STREAMS
 * ------------------------------------------------------------------
 */

static int
bth4_attach_unit(bth4_t *b, struct bth4_attach *ba)
{
	struct hci_unit *unit;
	int n;

	if (b->b_unit != NULL)
		return (EBUSY);
	mutex_enter(&bth4_units_lock);
	for (n = 0; n < BTH4_MAXUNITS && (bth4_units & (1U << n)); n++)
		;
	if (n == BTH4_MAXUNITS) {
		mutex_exit(&bth4_units_lock);
		return (ENOSPC);
	}
	bth4_units |= 1U << n;
	mutex_exit(&bth4_units_lock);

	b->b_unitno = n;
	(void) snprintf(b->b_dev.bd_name, sizeof (b->b_dev.bd_name),
	    "bth4_%d", n);
	b->b_dev.bd_softc = b;
	unit = hci_attach_pcb(&bth4_hci, &b->b_dev, (uint16_t)ba->ba_flags);
	if (unit == NULL) {
		mutex_enter(&bth4_units_lock);
		bth4_units &= ~(1U << n);
		mutex_exit(&bth4_units_lock);
		return (ENOMEM);
	}
	mutex_enter(&b->b_lock);
	b->b_unit = unit;
	b->b_state = BTH4_RX_TYPE;
	mutex_exit(&b->b_lock);
	(void) strlcpy(ba->ba_name, b->b_dev.bd_name, sizeof (ba->ba_name));
	return (0);
}

static void
bth4_detach_unit(bth4_t *b)
{
	struct hci_unit *unit;

	mutex_enter(&b->b_lock);
	unit = b->b_unit;
	mutex_exit(&b->b_lock);
	if (unit == NULL)
		return;
	hci_detach_pcb(unit);		/* bt_lock; calls bth4_disable */
	mutex_enter(&b->b_lock);
	b->b_unit = NULL;
	mutex_exit(&b->b_lock);
	mutex_enter(&bth4_units_lock);
	bth4_units &= ~(1U << b->b_unitno);
	mutex_exit(&bth4_units_lock);
}

static void
bth4_ioctl(queue_t *q, mblk_t *mp)
{
	bth4_t *b = q->q_ptr;
	struct iocblk *ioc = (struct iocblk *)mp->b_rptr;
	int err;

	switch (ioc->ioc_cmd) {
	case BTH4_ATTACH:
		if ((err = secpolicy_net_config(ioc->ioc_cr, B_FALSE)) != 0)
			break;
		if (ioc->ioc_count != sizeof (struct bth4_attach) ||
		    (err = miocpullup(mp, sizeof (struct bth4_attach))) != 0) {
			err = EINVAL;
			break;
		}
		err = bth4_attach_unit(b,
		    (struct bth4_attach *)mp->b_cont->b_rptr);
		if (err == 0) {
			miocack(q, mp, sizeof (struct bth4_attach), 0);
			return;
		}
		break;

	case BTH4_POWER:
		if ((err = secpolicy_net_config(ioc->ioc_cr, B_FALSE)) != 0)
			break;
		if (ioc->ioc_count != sizeof (int) ||
		    miocpullup(mp, sizeof (int)) != 0) {
			err = EINVAL;
			break;
		}
		err = bth4_power(*(int *)mp->b_cont->b_rptr);
		if (err == 0) {
			miocack(q, mp, 0, 0);
			return;
		}
		break;

	case TCFLSH: {
		/*
		 * tcflush(3C): ldterm's job, which bth4 replaces; the serial
		 * driver below only knows M_FLUSH (and reflects FLUSHR up).
		 */
		static const uchar_t flag[] = { FLUSHR, FLUSHW, FLUSHRW };
		int arg;

		if ((err = miocpullup(mp, sizeof (int))) != 0)
			break;
		arg = *(int *)mp->b_cont->b_rptr;
		if (arg < 0 || arg > 2) {
			err = EINVAL;
			break;
		}
		if (flag[arg] & FLUSHW)
			flushq(q, FLUSHDATA);
		if (!putnextctl1(q, M_FLUSH, flag[arg])) {
			err = EAGAIN;
			break;
		}
		miocack(q, mp, 0, 0);
		return;
	}

	default:
		/* termios and the rest: for the serial driver */
		putnext(q, mp);
		return;
	}
	miocnak(q, mp, 0, err);
}

static int
bth4_wput(queue_t *q, mblk_t *mp)
{
	bth4_t *b = q->q_ptr;

	switch (DB_TYPE(mp)) {
	case M_IOCTL:
		bth4_ioctl(q, mp);
		break;

	case M_DATA:
		/* the user's data: only in pass-through mode */
		if (b->b_unit != NULL) {
			freemsg(mp);
			break;
		}
		if (q->q_first == NULL && canputnext(q))
			putnext(q, mp);
		else
			(void) putq(q, mp);
		break;

	case M_FLUSH:
		if (*mp->b_rptr & FLUSHW)
			flushq(q, FLUSHDATA);
		putnext(q, mp);
		break;

	default:
		putnext(q, mp);
		break;
	}
	return (0);
}

/* the write queue: packets from netbt and held user data */
static int
bth4_wsrv(queue_t *q)
{
	mblk_t *mp;

	while ((mp = getq(q)) != NULL) {
		if (!canputnext(q)) {
			(void) putbq(q, mp);
			break;
		}
		putnext(q, mp);
	}
	return (0);
}

static int
bth4_rput(queue_t *q, mblk_t *mp)
{
	bth4_t *b = q->q_ptr;
	mblk_t *bp;

	if (DB_TYPE(mp) != M_DATA) {
		if (DB_TYPE(mp) == M_FLUSH && (*mp->b_rptr & FLUSHR)) {
			mutex_enter(&b->b_lock);
			if (b->b_rxp != NULL)
				bth4_rx_drop(b);
			mutex_exit(&b->b_lock);
		}
		putnext(q, mp);
		return (0);
	}

	mutex_enter(&b->b_lock);
	if (b->b_unit == NULL) {
		/* pass-through mode: the data is the user's */
		mutex_exit(&b->b_lock);
		putnext(q, mp);
		return (0);
	}
	if (b->b_enabled) {
		for (bp = mp; bp != NULL; bp = bp->b_cont) {
			if (DB_TYPE(bp) == M_DATA && MBLKL(bp) > 0)
				bth4_rx(b, bp->b_rptr, MBLKL(bp));
		}
	}
	mutex_exit(&b->b_lock);
	freemsg(mp);
	return (0);
}

static int
bth4_open(queue_t *q, dev_t *devp, int flag, int sflag, cred_t *cr)
{
	bth4_t *b;

	if (sflag != MODOPEN)
		return (EINVAL);
	if (q->q_ptr != NULL)
		return (0);
	if (secpolicy_net_config(cr, B_FALSE) != 0)
		return (EPERM);

	b = kmem_zalloc(sizeof (*b), KM_SLEEP);
	mutex_init(&b->b_lock, MUTEX_DRIVER, IPL_TTY);
	b->b_rq = q;
	b->b_wq = WR(q);
	q->q_ptr = WR(q)->q_ptr = b;
	qprocson(q);
	return (0);
}

static int
bth4_close(queue_t *q, int flag, cred_t *cr)
{
	bth4_t *b = q->q_ptr;

	bth4_detach_unit(b);		/* netbt calls us no more */
	qprocsoff(q);
	mutex_enter(&b->b_lock);
	m_freem(b->b_rxp);
	b->b_rxp = NULL;
	mutex_exit(&b->b_lock);
	mutex_destroy(&b->b_lock);
	q->q_ptr = WR(q)->q_ptr = NULL;
	kmem_free(b, sizeof (*b));
	return (0);
}

static struct module_info bth4_minfo = {
	0x6234,			/* mi_idnum */
	BTH4_MODNAME,
	0,			/* mi_minpsz */
	INFPSZ,			/* mi_maxpsz */
	16384,			/* mi_hiwat */
	2048			/* mi_lowat */
};

static struct qinit bth4_rinit = {
	bth4_rput, NULL, bth4_open, bth4_close, NULL, &bth4_minfo
};

static struct qinit bth4_winit = {
	bth4_wput, bth4_wsrv, NULL, NULL, NULL, &bth4_minfo
};

static struct streamtab bth4_info = {
	&bth4_rinit, &bth4_winit, NULL, NULL
};

static struct fmodsw bth4_fmodsw = {
	BTH4_MODNAME, &bth4_info, D_MP
};

static struct modlstrmod bth4_modlstrmod = {
	&mod_strmodops, "Bluetooth HCI over UART (H4)", &bth4_fmodsw
};

static struct modlinkage bth4_modlinkage = {
	MODREV_1, { &bth4_modlstrmod, NULL }
};

int
_init(void)
{
	int err;

	mutex_init(&bth4_units_lock, MUTEX_DRIVER, IPL_NONE);
	if ((err = mod_install(&bth4_modlinkage)) != 0)
		mutex_destroy(&bth4_units_lock);
	return (err);
}

int
_fini(void)
{
	int err;

	if ((err = mod_remove(&bth4_modlinkage)) == 0)
		mutex_destroy(&bth4_units_lock);
	return (err);
}

int
_info(struct modinfo *mi)
{
	return (mod_info(&bth4_modlinkage, mi));
}
