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
 * bt_core_test: NetBSD's netbt protocol core (hci_*, l2cap_*, sco_upper),
 * unmodified, on bt_compat in userland, against a simulated controller.
 *
 *   1. hci_enable: Reset and the init sequence (bdaddr, buffer size,
 *      features, version, supported commands) until BTF_INIT clears
 *   2. Inquiry: Command Status, two Inquiry Results, Inquiry Complete;
 *      the memos (page scan mode, clock offset) for both devices
 *   3. L2CAP: an in-kernel client (as the HID driver will be) connects
 *      to PSM 0x11 (HID control) of a remote device: Create Connection,
 *      Connection Complete, L2CAP Connect/Config both ways, "connected";
 *      data both ways; disconnect; the link expires
 *   4. the mbuf code on its own (copyback, split, prepend, adj)
 */

#include <netbt/bluetooth.h>
#include <netbt/hci.h>
#include <netbt/l2cap.h>
#include <netbt/rfcomm.h>

/* the real libc ones in the test, not NetBSD's forms */
#undef malloc
#undef free

extern int (*bt_test_pump_hook)(void);
int bt_test_run_softints(void);
int bt_test_run_callouts(int64_t);
void l2cap_init(void);

static int failures;

#define	CHECK(e)	do {						\
	if (!(e)) {							\
		printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #e);	\
		failures++;						\
	}								\
} while (0)

/*
 * ------------------------------------------------------------------
 * a raw HCI socket (hci_socket.c through bt_socket.c), as btconfig
 * opens one: what sockfs would get up is counted here
 * ------------------------------------------------------------------
 */

extern const struct pr_usrreqs hci_usrreqs;
extern int hci_ctloutput(int, struct socket *, struct sockopt *);
extern int bt_test_unprivileged;

static struct socket tso;
static int so_events[256], so_records, so_connected;
static uint16_t so_last_compl;		/* opcode of the last CC event */

int
bt_so_deliver(struct socket *so, const struct sockaddr *sa, struct mbuf *m,
    struct mbuf *ctl)
{
	uint8_t hdr[6];

	(void) sa;
	CHECK(so == &tso);
	so_records++;
	m_copydata(m, 0, MIN(m_length(m), (int)sizeof (hdr)), hdr);
	if (hdr[0] == HCI_EVENT_PKT) {
		so_events[hdr[1]]++;
		if (hdr[1] == HCI_EVENT_COMMAND_COMPL)
			so_last_compl = hdr[4] | (hdr[5] << 8);
	}
	m_freem(m);
	m_freem(ctl);
	return (1);
}

void
bt_so_state(struct socket *so, int what)
{
	(void) so;
	if (what == BT_SO_CONNECTED)
		so_connected = 1;
	else if (what == BT_SO_DISCONNECTED)
		so_connected = 0;
}

struct socket *
bt_so_newconn(struct socket *head)
{
	(void) head;
	return (NULL);
}

/* an HCI command packet as userland writes it to the socket */
static int
so_send_cmd(uint16_t opcode, const void *p, uint8_t plen)
{
	hci_cmd_hdr_t hdr;
	struct mbuf *m;
	int err;

	hdr.type = HCI_CMD_PKT;
	hdr.opcode = htole16(opcode);
	hdr.length = plen;
	m = m_gethdr(M_WAITOK, MT_DATA);
	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, sizeof (hdr), &hdr);
	if (plen > 0)
		m_copyback(m, sizeof (hdr), plen, p);
	mutex_enter(bt_lock);
	err = tso.so_usrreqs->pr_send(&tso, m, NULL, NULL, curlwp);
	mutex_exit(bt_lock);
	return (err);
}

/* rfcomm is not in the core yet: hci_ioctl's session lists are empty */
struct rfcomm_session_list rfcomm_session_active =
    LIST_HEAD_INITIALIZER(rfcomm_session_active);
struct rfcomm_session_list rfcomm_session_listen =
    LIST_HEAD_INITIALIZER(rfcomm_session_listen);

/*
 * ------------------------------------------------------------------
 * the simulated controller
 * ------------------------------------------------------------------
 */

static struct hci_unit *sim_unit;
static MBUFQ_HEAD(simq) sim_evq, sim_aclq;
static uint16_t sim_cmds_seen[64];
static int sim_ncmds;
static int sim_lose_answer;	/* the next command gets no answer */
static const bdaddr_t sim_bdaddr = { { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 } };
static const bdaddr_t sim_remote1 = { { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 } };
static const bdaddr_t sim_remote2 = { { 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6 } };
#define	SIM_HANDLE	0x0042
#define	SIM_REMOTE_CID	0x0071
static int sim_acl_up;
static uint8_t sim_last_ident = 0x80;

static void
sim_event(uint8_t code, const void *p, size_t len)
{
	struct mbuf *m = m_gethdr(M_DONTWAIT, MT_DATA);
	uint8_t hdr[3] = { HCI_EVENT_PKT, code, (uint8_t)len };

	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, 3, hdr);
	if (len > 0)
		m_copyback(m, 3, len, p);
	MBUFQ_ENQUEUE(&sim_evq, m);
}

static void
sim_cc(uint16_t opcode, const void *rp, size_t rplen)
{
	uint8_t b[260];

	b[0] = 1;			/* num_cmd_pkts */
	b[1] = opcode & 0xff;
	b[2] = opcode >> 8;
	memcpy(b + 3, rp, rplen);
	sim_event(HCI_EVENT_COMMAND_COMPL, b, 3 + rplen);
}

static void
sim_cs(uint16_t opcode, uint8_t status)
{
	hci_command_status_ep ep;

	ep.status = status;
	ep.num_cmd_pkts = 1;
	ep.opcode = htole16(opcode);
	sim_event(HCI_EVENT_COMMAND_STATUS, &ep, sizeof (ep));
}

/* an L2CAP frame from the remote device on SIM_HANDLE */
static void
sim_acl(uint16_t cid, const void *p, size_t len)
{
	struct mbuf *m = m_gethdr(M_DONTWAIT, MT_DATA);
	uint8_t h[9];
	uint16_t aclen = len + 4;

	h[0] = HCI_ACL_DATA_PKT;
	h[1] = SIM_HANDLE & 0xff;
	h[2] = ((SIM_HANDLE >> 8) & 0x0f) | (0x02 << 4);	/* PB: first */
	h[3] = aclen & 0xff;
	h[4] = aclen >> 8;
	h[5] = len & 0xff;
	h[6] = len >> 8;
	h[7] = cid & 0xff;
	h[8] = cid >> 8;
	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, sizeof (h), h);
	m_copyback(m, sizeof (h), len, p);
	MBUFQ_ENQUEUE(&sim_aclq, m);
}

static void
sim_signal(uint8_t code, uint8_t ident, const void *p, uint16_t len)
{
	uint8_t b[64];

	b[0] = code;
	b[1] = ident;
	b[2] = len & 0xff;
	b[3] = len >> 8;
	memcpy(b + 4, p, len);
	sim_acl(L2CAP_SIGNAL_CID, b, 4 + len);
}

static int
sim_enable(device_t dev)
{
	(void) dev;
	return (0);
}

static void
sim_disable(device_t dev)
{
	(void) dev;
}

static void
sim_output_cmd(device_t dev, struct mbuf *m)
{
	hci_cmd_hdr_t hdr;
	uint16_t opcode;
	uint8_t rp[256];

	(void) dev;
	m_copydata(m, 0, sizeof (hdr), &hdr);
	opcode = le16toh(hdr.opcode);
	if (sim_ncmds < 64)
		sim_cmds_seen[sim_ncmds++] = opcode;
	if (sim_lose_answer) {
		/* as a Command Complete lost in a UART overrun */
		sim_lose_answer = 0;
		m_freem(m);
		return;
	}
	bzero(rp, sizeof (rp));

	switch (opcode) {
	case HCI_CMD_RESET:
		sim_cc(opcode, rp, 1);
		break;
	case HCI_CMD_READ_BDADDR:
		memcpy(rp + 1, &sim_bdaddr, 6);
		sim_cc(opcode, rp, 7);
		break;
	case HCI_CMD_READ_BUFFER_SIZE: {
		hci_read_buffer_size_rp *b = (void *)rp;

		b->max_acl_size = htole16(1021);
		b->max_sco_size = 64;
		b->num_acl_pkts = htole16(8);
		b->num_sco_pkts = htole16(8);
		sim_cc(opcode, rp, sizeof (*b));
		break;
	}
	case HCI_CMD_READ_LOCAL_FEATURES:
		/* 3-slot, 5-slot, encryption, switch, sniff; EDR; no ext */
		rp[1] = 0xff; rp[2] = 0xfe; rp[3] = 0x0f; rp[4] = 0xfe;
		rp[5] = 0xdb; rp[6] = 0xff; rp[7] = 0x7b; rp[8] = 0x07;
		sim_cc(opcode, rp, 9);
		break;
	case HCI_CMD_READ_LOCAL_VER: {
		hci_read_local_ver_rp *v = (void *)rp;

		v->hci_version = 0x06;		/* 4.0 */
		v->hci_revision = htole16(0x0016);
		v->lmp_version = 0x06;
		v->manufacturer = htole16(0x000f);	/* Broadcom */
		v->lmp_subversion = htole16(0x4103);
		sim_cc(opcode, rp, sizeof (*v));
		break;
	}
	case HCI_CMD_READ_LOCAL_COMMANDS:
		memset(rp + 1, 0xff, HCI_COMMANDS_SIZE);
		sim_cc(opcode, rp, 1 + HCI_COMMANDS_SIZE);
		break;
	case HCI_CMD_INQUIRY: {
		uint8_t ir[1 + 2 * sizeof (hci_inquiry_response)];
		hci_inquiry_response *r = (void *)(ir + 1);

		sim_cs(opcode, 0);
		bzero(ir, sizeof (ir));
		ir[0] = 2;
		bdaddr_copy(&r[0].bdaddr, &sim_remote1);
		r[0].page_scan_rep_mode = 1;
		r[0].uclass[0] = 0x40; r[0].uclass[1] = 0x05;	/* keyboard */
		r[0].clock_offset = htole16(0x1234);
		bdaddr_copy(&r[1].bdaddr, &sim_remote2);
		r[1].page_scan_rep_mode = 1;
		r[1].uclass[0] = 0x80; r[1].uclass[1] = 0x05;	/* mouse */
		r[1].clock_offset = htole16(0x5678);
		sim_event(HCI_EVENT_INQUIRY_RESULT, ir, sizeof (ir));
		rp[0] = 0;
		sim_event(HCI_EVENT_INQUIRY_COMPL, rp, 1);
		break;
	}
	case HCI_CMD_CREATE_CON: {
		hci_create_con_cp cp;
		hci_con_compl_ep ep;

		m_copydata(m, sizeof (hdr), sizeof (cp), &cp);
		sim_cs(opcode, 0);
		bzero(&ep, sizeof (ep));
		ep.status = 0;
		ep.con_handle = htole16(SIM_HANDLE);
		bdaddr_copy(&ep.bdaddr, &cp.bdaddr);
		ep.link_type = HCI_LINK_ACL;
		sim_event(HCI_EVENT_CON_COMPL, &ep, sizeof (ep));
		sim_acl_up = 1;
		break;
	}
	case HCI_CMD_DISCONNECT: {
		hci_discon_compl_ep ep;

		sim_cs(opcode, 0);
		ep.status = 0;
		ep.con_handle = htole16(SIM_HANDLE);
		ep.reason = 0x16;
		sim_event(HCI_EVENT_DISCON_COMPL, &ep, sizeof (ep));
		sim_acl_up = 0;
		break;
	}
	default:
		/* status-only completion for everything else */
		sim_cc(opcode, rp, 1);
		break;
	}
	m_freem(m);
}

static int host_cid;		/* the host's CID of the HID control channel */
static int sim_cfg_from_host, sim_cfg_rsp_from_host, sim_data_from_host;
static int sim_disc_from_host;

/* L2CAP from the host: answer the signalling, count data */
static void
sim_output_acl(device_t dev, struct mbuf *m)
{
	uint8_t b[1100];
	int len = m_length(m);
	uint16_t cid, l2len;
	uint8_t nc[5];

	(void) dev;
	CHECK(len <= (int)sizeof (b));
	m_copydata(m, 0, len, b);
	m_freem(m);

	/* number of completed packets: one per ACL fragment */
	nc[0] = 1;
	nc[1] = SIM_HANDLE & 0xff; nc[2] = SIM_HANDLE >> 8;
	nc[3] = 1; nc[4] = 0;
	sim_event(HCI_EVENT_NUM_COMPL_PKTS, nc, sizeof (nc));

	l2len = b[5] | (b[6] << 8);
	cid = b[7] | (b[8] << 8);
	if (cid != L2CAP_SIGNAL_CID) {
		sim_data_from_host += l2len;
		return;
	}

	{
		uint8_t code = b[9], ident = b[10];
		uint8_t *p = b + 13;
		uint8_t r[16];

		switch (code) {
		case L2CAP_CONNECT_REQ:
			host_cid = p[2] | (p[3] << 8);		/* scid */
			r[0] = SIM_REMOTE_CID & 0xff;		/* dcid */
			r[1] = SIM_REMOTE_CID >> 8;
			r[2] = p[2]; r[3] = p[3];		/* scid */
			r[4] = r[5] = 0;			/* success */
			r[6] = r[7] = 0;
			sim_signal(L2CAP_CONNECT_RSP, ident, r, 8);
			/* and our own configuration request */
			r[0] = p[2]; r[1] = p[3];		/* dcid */
			r[2] = r[3] = 0;			/* flags */
			sim_signal(L2CAP_CONFIG_REQ, ++sim_last_ident, r, 4);
			break;
		case L2CAP_CONFIG_REQ:
			sim_cfg_from_host++;
			r[0] = host_cid & 0xff; r[1] = host_cid >> 8;
			r[2] = r[3] = 0;			/* flags */
			r[4] = r[5] = 0;			/* success */
			sim_signal(L2CAP_CONFIG_RSP, ident, r, 6);
			break;
		case L2CAP_CONFIG_RSP:
			sim_cfg_rsp_from_host++;
			break;
		case L2CAP_DISCONNECT_REQ:
			sim_disc_from_host++;
			r[0] = p[0]; r[1] = p[1]; r[2] = p[2]; r[3] = p[3];
			sim_signal(L2CAP_DISCONNECT_RSP, ident, r, 4);
			break;
		case L2CAP_INFO_REQ:
			r[0] = p[0]; r[1] = p[1];
			r[2] = 1; r[3] = 0;			/* not supported */
			sim_signal(L2CAP_INFO_RSP, ident, r, 4);
			break;
		default:
			break;
		}
	}
}

static void
sim_output_sco(device_t dev, struct mbuf *m)
{
	(void) dev;
	m_freem(m);
}

static void
sim_get_stats(device_t dev, struct bt_stats *st, int flush)
{
	(void) dev; (void) st; (void) flush;
}

static const struct hci_if sim_if = {
	.enable = sim_enable,
	.disable = sim_disable,
	.output_cmd = sim_output_cmd,
	.output_acl = sim_output_acl,
	.output_sco = sim_output_sco,
	.get_stats = sim_get_stats,
	.ipl = IPL_USB,
};

/* deliver what the controller has queued, run the soft interrupts */
static int
sim_pump(void)
{
	struct mbuf *m;
	int n = 0, k;

	do {
		k = 0;
		for (;;) {
			MBUFQ_DEQUEUE(&sim_evq, m);
			if (m == NULL)
				break;
			if (!hci_input_event(sim_unit, m))
				m_freem(m);
			k++;
		}
		for (;;) {
			MBUFQ_DEQUEUE(&sim_aclq, m);
			if (m == NULL)
				break;
			if (!hci_input_acl(sim_unit, m))
				m_freem(m);
			k++;
		}
		k += bt_test_run_softints();
		n += k;
	} while (k > 0);
	return (n);
}

/*
 * ------------------------------------------------------------------
 * an in-kernel L2CAP client, as bthidhc will be
 * ------------------------------------------------------------------
 */

static int up_connecting, up_connected, up_disconnected, up_complete;
static int up_input_bytes;

static void up_connecting_cb(void *a) { (void) a; up_connecting++; }
static void up_connected_cb(void *a) { (void) a; up_connected++; }
static void up_disconnected_cb(void *a, int e) { (void) a; (void) e; up_disconnected++; }
static void *up_newconn_cb(void *a, struct sockaddr_bt *l, struct sockaddr_bt *r)
{ (void) a; (void) l; (void) r; return (NULL); }
static void up_complete_cb(void *a, int n) { (void) a; up_complete += n; }
static void up_linkmode_cb(void *a, int m) { (void) a; (void) m; }
static void up_input_cb(void *a, struct mbuf *m)
{
	(void) a;
	up_input_bytes += m_length(m);
	m_freem(m);
}

static const struct btproto up_proto = {
	.connecting = up_connecting_cb,
	.connected = up_connected_cb,
	.disconnected = up_disconnected_cb,
	.newconn = up_newconn_cb,
	.complete = up_complete_cb,
	.linkmode = up_linkmode_cb,
	.input = up_input_cb,
};

/*
 * ------------------------------------------------------------------
 * tests
 * ------------------------------------------------------------------
 */

static void
test_mbuf(void)
{
	struct mbuf *m, *n;
	uint8_t buf[3000], out[3000];
	int i;

	for (i = 0; i < (int)sizeof (buf); i++)
		buf[i] = (uint8_t)(i * 7);

	m = m_gethdr(M_DONTWAIT, MT_DATA);
	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, sizeof (buf), buf);		/* grows a chain */
	CHECK(m->m_pkthdr.len == (int)sizeof (buf));
	CHECK(m_length(m) == (int)sizeof (buf));
	CHECK(m->m_next != NULL);
	m_copydata(m, 0, sizeof (buf), out);
	CHECK(memcmp(buf, out, sizeof (buf)) == 0);

	m_adj(m, 10);					/* head */
	CHECK(m->m_pkthdr.len == (int)sizeof (buf) - 10);
	m_copydata(m, 0, 100, out);
	CHECK(memcmp(buf + 10, out, 100) == 0);
	m_adj(m, -90);					/* tail */
	CHECK(m->m_pkthdr.len == (int)sizeof (buf) - 100);
	CHECK(m_length(m) == (int)sizeof (buf) - 100);

	n = m_split(m, 1000, M_DONTWAIT);
	CHECK(n != NULL && m_length(m) == 1000);
	CHECK(n->m_pkthdr.len == (int)sizeof (buf) - 1100);
	m_copydata(n, 0, 50, out);
	CHECK(memcmp(buf + 1010, out, 50) == 0);

	M_PREPEND(n, 4, M_DONTWAIT);			/* leading room */
	CHECK(n != NULL && n->m_pkthdr.len == (int)sizeof (buf) - 1096);
	M_PREPEND(n, 200, M_DONTWAIT);			/* a new buffer */
	CHECK(n != NULL && n->m_pkthdr.len == (int)sizeof (buf) - 896);
	m_copydata(n, 204, 50, out);
	CHECK(memcmp(buf + 1010, out, 50) == 0);

	m_cat(m, n);
	m->m_pkthdr.len = m_length(m);
	m_copydata(m, 1204, 50, out);
	CHECK(memcmp(buf + 1010, out, 50) == 0);
	m_freem(m);
}

static int
cmd_seen(uint16_t op)
{
	int i;

	for (i = 0; i < sim_ncmds; i++)
		if (sim_cmds_seen[i] == op)
			return (1);
	return (0);
}

static struct bt_device sim_dev = { "simbt0", NULL, NULL };

static void
test_init(void)
{
	int err;

	MBUFQ_INIT(&sim_evq);
	MBUFQ_INIT(&sim_aclq);
	bt_test_pump_hook = sim_pump;
	l2cap_init();
	hci_init();

	sim_unit = hci_attach_pcb(&sim_if, &sim_dev, 0);
	CHECK(sim_unit != NULL);
	/* as "btconfig simbt0 up": SIOCSBTFLAGS with BTF_UP */
	{
		struct btreq btr;

		bzero(&btr, sizeof (btr));
		strlcpy(btr.btr_name, "simbt0", sizeof (btr.btr_name));
		mutex_enter(bt_lock);
		err = hci_ioctl_pcb(SIOCGBTINFO, &btr);
		CHECK(err == 0);
		btr.btr_flags |= BTF_UP;
		err = hci_ioctl_pcb(SIOCSBTFLAGS, &btr);
		mutex_exit(bt_lock);
		CHECK(err == 0);
		CHECK(sim_unit->hci_flags & BTF_UP);
	}
	CHECK((sim_unit->hci_flags & BTF_INIT) == 0);
	CHECK(bdaddr_same(&sim_unit->hci_bdaddr, &sim_bdaddr));
	CHECK(sim_unit->hci_max_acl_size == 1021);
	CHECK(sim_unit->hci_num_acl_pkts == 8);
	CHECK(cmd_seen(HCI_CMD_RESET) && cmd_seen(HCI_CMD_READ_BDADDR));
	CHECK(cmd_seen(HCI_CMD_READ_LOCAL_COMMANDS));
	CHECK(hci_unit_lookup(&sim_bdaddr) == sim_unit);
	printf("init: %d commands, bdaddr %02x:..:%02x, acl mtu %d x %d\n",
	    sim_ncmds, sim_unit->hci_bdaddr.b[5], sim_unit->hci_bdaddr.b[0],
	    sim_unit->hci_max_acl_size, sim_unit->hci_max_acl_pkts);
}

static void
test_socket(void)
{
	struct sockaddr_bt sa;
	struct hci_filter f;
	struct sockopt sopt;
	int err;

	mutex_enter(bt_lock);
	tso.so_usrreqs = &hci_usrreqs;
	tso.so_type = SOCK_RAW;
	tso.so_proto = BTPROTO_HCI;
	tso.so_lock = bt_lock;
	err = tso.so_usrreqs->pr_attach(&tso, BTPROTO_HCI);
	CHECK(err == 0 && tso.so_pcb != NULL);
	CHECK(tso.so_snd.sb_hiwat > 0 && tso.so_rcv.sb_hiwat > 0);

	/* all events (default: Command Complete and Status only) */
	memset(&f, 0xff, sizeof (f));
	sopt.sopt_level = BTPROTO_HCI;
	sopt.sopt_name = SO_HCI_EVT_FILTER;
	sopt.sopt_data = &f;
	sopt.sopt_size = sizeof (f);
	err = hci_ctloutput(PRCO_SETOPT, &tso, &sopt);
	CHECK(err == 0);

	/* to the unit, as btconfig does */
	bzero(&sa, sizeof (sa));
	sa.bt_len = sizeof (sa);
	sa.bt_family = AF_BLUETOOTH;
	bdaddr_copy(&sa.bt_bdaddr, &sim_bdaddr);
	err = tso.so_usrreqs->pr_bind(&tso, (struct sockaddr *)&sa, curlwp);
	CHECK(err == 0);
	err = tso.so_usrreqs->pr_connect(&tso, (struct sockaddr *)&sa,
	    curlwp);
	CHECK(err == 0);
	mutex_exit(bt_lock);

	/* an unprivileged user may not reset the controller */
	bt_test_unprivileged = 1;
	err = so_send_cmd(HCI_CMD_RESET, NULL, 0);
	CHECK(err == EPERM);
	bt_test_unprivileged = 0;

	/* a privileged one may read the address; the answer comes back */
	err = so_send_cmd(HCI_CMD_READ_BDADDR, NULL, 0);
	CHECK(err == 0);
	sim_pump();
	CHECK(so_last_compl == HCI_CMD_READ_BDADDR);
	CHECK(tso.so_snd.sb_cc == 0);

	/*
	 * ioctls as btconfig sends them: pr_ioctl is called without
	 * bt_lock (as bt_sd_ioctl does), it takes the lock itself
	 */
	{
		struct btreq btr;

		bzero(&btr, sizeof (btr));
		strlcpy(btr.btr_name, "simbt0", sizeof (btr.btr_name));
		CHECK(!mutex_owned(bt_lock));
		int icmd = SIOCGBTINFO;	/* an int, as sockfs passes it */

		err = tso.so_usrreqs->pr_ioctl(&tso,
		    (unsigned long)(long)icmd, &btr, NULL);
		CHECK(err == 0);
		CHECK(bdaddr_same(&btr.btr_bdaddr, &sim_bdaddr));
	}
	printf("socket: raw HCI socket, %d record(s) up, unprivileged reset "
	    "refused, SIOCGBTINFO\n", so_records);
}

static void
test_socket_close(void)
{
	mutex_enter(bt_lock);
	tso.so_usrreqs->pr_detach(&tso);
	mutex_exit(bt_lock);
	CHECK(tso.so_pcb == NULL);
}

static void
test_inquiry(void)
{
	hci_inquiry_cp cp;
	struct hci_memo *memo;
	int err;

	cp.lap[0] = 0x33; cp.lap[1] = 0x8b; cp.lap[2] = 0x9e;	/* GIAC */
	cp.inquiry_length = 8;
	cp.num_responses = 0;
	/* as "btconfig simbt0 inquiry": through the raw socket */
	err = so_send_cmd(HCI_CMD_INQUIRY, &cp, sizeof (cp));
	CHECK(err == 0);
	sim_pump();
	CHECK(tso.so_snd.sb_cc == 0);	/* hci_drop: the controller took it */
	CHECK(so_events[HCI_EVENT_INQUIRY_RESULT] == 1);
	CHECK(so_events[HCI_EVENT_INQUIRY_COMPL] == 1);
	mutex_enter(bt_lock);
	memo = hci_memo_find(sim_unit, (bdaddr_t *)&sim_remote1);
	CHECK(memo != NULL && memo->clock_offset == htole16(0x1234));
	memo = hci_memo_find(sim_unit, (bdaddr_t *)&sim_remote2);
	CHECK(memo != NULL && memo->clock_offset == htole16(0x5678));
	mutex_exit(bt_lock);
	printf("inquiry: %d result event(s) on the socket, memos for 2 "
	    "devices\n", so_events[HCI_EVENT_INQUIRY_RESULT]);
}

static void
test_l2cap(void)
{
	struct l2cap_channel *chan = NULL;
	struct sockaddr_bt sa;
	struct mbuf *m;
	uint8_t report[] = { 0xa1, 0x01, 0x00, 0x00, 0x04, 0, 0, 0, 0, 0 };
	uint8_t setrep[] = { 0x52, 0x01, 0x02 };
	int err;

	mutex_enter(bt_lock);
	err = l2cap_attach_pcb(&chan, &up_proto, &up_input_bytes);
	CHECK(err == 0 && chan != NULL);
	bzero(&sa, sizeof (sa));
	sa.bt_len = sizeof (sa);
	sa.bt_family = AF_BLUETOOTH;
	bdaddr_copy(&sa.bt_bdaddr, &sim_bdaddr);
	err = l2cap_bind_pcb(chan, &sa);
	CHECK(err == 0);
	bdaddr_copy(&sa.bt_bdaddr, &sim_remote1);
	sa.bt_psm = L2CAP_PSM_HID_CNTL;
	err = l2cap_connect_pcb(chan, &sa);
	mutex_exit(bt_lock);
	CHECK(err == 0);
	sim_pump();

	CHECK(cmd_seen(HCI_CMD_CREATE_CON));
	CHECK(sim_acl_up);
	CHECK(host_cid != 0);
	CHECK(sim_cfg_from_host == 1 && sim_cfg_rsp_from_host == 1);
	CHECK(up_connecting == 0 || up_connecting == 1);
	CHECK(up_connected == 1);
	printf("l2cap: connected to PSM 0x11, host cid 0x%04x, remote 0x%04x\n",
	    host_cid, SIM_REMOTE_CID);

	/* remote -> host: an input report on the channel */
	sim_acl(host_cid, report, sizeof (report));
	sim_pump();
	CHECK(up_input_bytes == (int)sizeof (report));

	/* host -> remote: SET_REPORT */
	m = m_gethdr(M_DONTWAIT, MT_DATA);
	m->m_len = m->m_pkthdr.len = 0;
	m_copyback(m, 0, sizeof (setrep), setrep);
	mutex_enter(bt_lock);
	err = l2cap_send_pcb(chan, m);
	mutex_exit(bt_lock);
	CHECK(err == 0);
	sim_pump();
	CHECK(sim_data_from_host == (int)sizeof (setrep));
	CHECK(up_complete == 1);
	printf("l2cap: %d bytes in, %d bytes out\n", up_input_bytes,
	    sim_data_from_host);

	/* disconnect, detach; the ACL link expires after hci_acl_expiry */
	mutex_enter(bt_lock);
	err = l2cap_disconnect_pcb(chan, 0);
	mutex_exit(bt_lock);
	CHECK(err == 0);
	sim_pump();
	CHECK(sim_disc_from_host == 1);
	CHECK(up_disconnected == 1);
	mutex_enter(bt_lock);
	l2cap_detach_pcb(&chan);
	mutex_exit(bt_lock);
	(void) bt_test_run_callouts(11 * hz);
	sim_pump();
	CHECK(cmd_seen(HCI_CMD_DISCONNECT));
	CHECK(!sim_acl_up);
	CHECK(hci_link_lookup_handle(sim_unit, SIM_HANDLE) == NULL);
	printf("l2cap: disconnected, link expired and closed\n");
}

static void
test_fini(void)
{
	struct btreq btr;
	int err;

	/* "btconfig simbt0 down", then the driver detaches */
	bzero(&btr, sizeof (btr));
	strlcpy(btr.btr_name, "simbt0", sizeof (btr.btr_name));
	mutex_enter(bt_lock);
	err = hci_ioctl_pcb(SIOCGBTINFO, &btr);
	btr.btr_flags &= ~BTF_UP;
	err |= hci_ioctl_pcb(SIOCSBTFLAGS, &btr);
	mutex_exit(bt_lock);
	CHECK(err == 0 && (sim_unit->hci_flags & BTF_UP) == 0);
	hci_detach_pcb(sim_unit);
	CHECK(SIMPLEQ_EMPTY(&hci_unit_list));
}

/*
 * A lost Command Complete: the unit must not stall.  The next command
 * waits for the credit until hci_cmd_expiry, then goes out.
 */
static void
test_cmd_timeout(void)
{
	int n0;

	mutex_enter(bt_lock);
	sim_lose_answer = 1;
	n0 = sim_ncmds;
	CHECK(hci_send_cmd(sim_unit, HCI_CMD_READ_LOCAL_NAME, NULL, 0) == 0);
	CHECK(hci_send_cmd(sim_unit, HCI_CMD_READ_BDADDR, NULL, 0) == 0);
	mutex_exit(bt_lock);
	(void) sim_pump();
	CHECK(sim_ncmds == n0 + 1);
	CHECK(sim_unit->hci_num_cmd_pkts == 0);
	CHECK(MBUFQ_FIRST(&sim_unit->hci_cmdwait) != NULL);

	(void) bt_test_run_callouts(hci_cmd_expiry * hz - 1);
	CHECK(sim_ncmds == n0 + 1);	/* not yet */
	(void) bt_test_run_callouts(1);
	(void) sim_pump();
	CHECK(sim_ncmds == n0 + 2);
	CHECK(sim_cmds_seen[n0 + 1] == HCI_CMD_READ_BDADDR);
	CHECK(sim_unit->hci_num_cmd_pkts == 1);
	CHECK(MBUFQ_FIRST(&sim_unit->hci_cmdwait) == NULL);
	CHECK(!callout_pending(&sim_unit->hci_cmdtimer));
	printf("command timeout: credit back after %d s, queue moved on\n",
	    hci_cmd_expiry);
}

int
main(void)
{
	test_mbuf();
	test_init();
	test_cmd_timeout();
	test_socket();
	test_inquiry();
	test_l2cap();
	test_socket_close();
	test_fini();
	if (failures != 0) {
		printf("bt_core_test: %d FAILURES\n", failures);
		return (1);
	}
	printf("bt_core_test: all passed\n");
	return (0);
}
