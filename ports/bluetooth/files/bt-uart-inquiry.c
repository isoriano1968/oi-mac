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
 * bt-uart-inquiry: a Bluetooth inquiry straight over the controller's
 * serial line (bth4 in pass-through mode), without the HCI unit: power
 * cycle, HCI_Reset, extended inquiry mode, inquiry, names.  A bring-up
 * test tool, not installed by packages.
 *
 *   bt-uart-inquiry [-s seconds] [-l] [-L] [-r] tty speed
 *	-l  limited inquiry (LIAC) after the general one (GIAC)
 *	-L  LE scan (active) as well
 *	-r  print every event raw
 */

#include <sys/types.h>
#include <sys/termios.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stropts.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include <netbt/bth4.h>

#define	MAXDEV	32

static int fd;
static struct dev {
	uint8_t	addr[6];
	uint8_t	psrm;
	uint16_t clkoff;
	uint32_t cod;
	int	rssi;
	char	name[249];
} devs[MAXDEV];
static int ndevs;
static int raw;

static void
power(int on)
{
	struct strioctl ic;

	ic.ic_cmd = BTH4_POWER;
	ic.ic_timout = 0;
	ic.ic_len = sizeof (on);
	ic.ic_dp = (char *)&on;
	if (ioctl(fd, I_STR, &ic) < 0)
		perror("power");
}

static void
cmd(uint16_t op, const void *p, uint8_t len)
{
	uint8_t b[260];

	b[0] = 1;
	b[1] = op & 0xff;
	b[2] = op >> 8;
	b[3] = len;
	memcpy(b + 4, p, len);
	if (write(fd, b, 4 + len) != 4 + len)
		perror("write");
}

/* read exactly n bytes, -1 on timeout */
static int
rd(uint8_t *b, int n, int ms)
{
	int got = 0;

	while (got < n) {
		struct pollfd p = { fd, POLLIN, 0 };
		ssize_t r;

		if (poll(&p, 1, ms) <= 0)
			return (-1);
		if ((r = read(fd, b + got, n - got)) <= 0)
			return (-1);
		got += r;
	}
	return (0);
}

/* next event: code, params in p, length returned; -1 on timeout */
static int
event(uint8_t *code, uint8_t *p, int ms)
{
	uint8_t h[3];

	for (;;) {
		if (rd(h, 1, ms) < 0)
			return (-1);
		if (h[0] == 4)
			break;
		(void) fprintf(stderr, "skipping byte %02x\n", h[0]);
	}
	if (rd(h + 1, 2, ms) < 0 || rd(p, h[2], ms) < 0)
		return (-1);
	*code = h[1];
	if (raw) {
		int i;

		(void) printf("  event %02x len %d:", h[1], h[2]);
		for (i = 0; i < h[2]; i++)
			(void) printf(" %02x", p[i]);
		(void) printf("\n");
		(void) fflush(stdout);
	}
	return (h[2]);
}

static struct dev *
dev(const uint8_t *a)
{
	int i;

	for (i = 0; i < ndevs; i++)
		if (memcmp(devs[i].addr, a, 6) == 0)
			return (&devs[i]);
	if (ndevs == MAXDEV)
		return (NULL);
	memset(&devs[ndevs], 0, sizeof (devs[0]));
	memcpy(devs[ndevs].addr, a, 6);
	devs[ndevs].rssi = 127;
	return (&devs[ndevs++]);
}

static void
eir_name(struct dev *d, const uint8_t *e, int len)
{
	int i = 0;

	while (i < len && e[i] != 0) {
		int l = e[i], t = e[i + 1];

		if (i + 1 + l > len)
			break;
		if ((t == 0x08 || t == 0x09) && d->name[0] == '\0') {
			memcpy(d->name, e + i + 2, l - 1);
			d->name[l - 1] = '\0';
		}
		i += l + 1;
	}
}

/* wait for the Command Complete / Status of op */
static int
wait_cmd(uint16_t op, int ms)
{
	uint8_t code, p[256];
	int n;

	while ((n = event(&code, p, ms)) >= 0) {
		if (code == 0x0e && n >= 4 && (p[1] | p[2] << 8) == op)
			return (p[3]);
		if (code == 0x0f && n >= 4 && (p[2] | p[3] << 8) == op)
			return (p[0]);
	}
	return (-1);
}

static void
pr(const char *what, struct dev *d)
{
	(void) printf("%s %02x:%02x:%02x:%02x:%02x:%02x", what,
	    d->addr[5], d->addr[4], d->addr[3], d->addr[2], d->addr[1],
	    d->addr[0]);
	if (d->cod != 0)
		(void) printf(" class 0x%06x", d->cod);
	if (d->rssi != 127)
		(void) printf(" rssi %d", d->rssi);
	if (d->name[0] != '\0')
		(void) printf(" \"%s\"", d->name);
	(void) printf("\n");
	(void) fflush(stdout);
}

int
main(int argc, char **argv)
{
	static const speed_t sp[][2] = {
		{ 115200, B115200 }, { 921600, B921600 },
		{ 1500000, B1500000 }, { 3000000, B3000000 },
	};
	int c, i, n, secs = 10, rts = TIOCM_RTS, liac = 0, le = 0, pass;
	unsigned int bps;
	speed_t b = B0;
	struct termios t;
	uint8_t code, p[256], v;

	while ((c = getopt(argc, argv, "s:lLr")) != -1) {
		switch (c) {
		case 's':
			secs = atoi(optarg);
			break;
		case 'l':
			liac = 1;
			break;
		case 'L':
			le = 1;
			break;
		case 'r':
			raw = 1;
			break;
		default:
			goto usage;
		}
	}
	argc -= optind;
	argv += optind;
	if (argc != 2) {
usage:
		(void) fprintf(stderr,
		    "usage: bt-uart-inquiry [-s seconds] [-l] [-L] [-r] "
		    "tty speed\n");
		return (2);
	}
	bps = strtoul(argv[1], NULL, 10);
	for (i = 0; i < 4; i++)
		if (sp[i][0] == bps)
			b = sp[i][1];
	if (b == B0)
		goto usage;

	if ((fd = open(argv[0], O_RDWR | O_NOCTTY | O_NONBLOCK)) < 0) {
		perror(argv[0]);
		return (1);
	}
	while (ioctl(fd, I_POP, 0) == 0)
		continue;
	if (ioctl(fd, I_PUSH, BTH4_MODNAME) < 0) {
		perror("I_PUSH");
		return (1);
	}
	(void) ioctl(fd, TIOCMBIC, &rts);
	power(0);
	(void) sleep(1);
	power(1);
	(void) usleep(500000);
	(void) ioctl(fd, TIOCMBIS, &rts);
	(void) tcgetattr(fd, &t);
	t.c_iflag = t.c_oflag = t.c_lflag = 0;
	t.c_cflag = CS8 | CREAD | CLOCAL | CRTSCTS;
	t.c_cc[VMIN] = 1;
	t.c_cc[VTIME] = 0;
	(void) cfsetispeed(&t, b);
	(void) cfsetospeed(&t, b);
	if (tcsetattr(fd, TCSANOW, &t) < 0) {
		perror("tcsetattr");
		return (1);
	}
	(void) usleep(50000);
	(void) ioctl(fd, I_FLUSH, FLUSHRW);

	cmd(0x0c03, NULL, 0);				/* Reset */
	if ((c = wait_cmd(0x0c03, 2000)) != 0) {
		(void) printf("reset: %s %d\n", c < 0 ? "no answer" :
		    "status", c);
		power(0);
		return (1);
	}
	cmd(0x1009, NULL, 0);				/* Read BD_ADDR */
	while ((n = event(&code, p, 2000)) >= 0)
		if (code == 0x0e && (p[1] | p[2] << 8) == 0x1009)
			break;
	if (n >= 10)
		(void) printf("controller %02x:%02x:%02x:%02x:%02x:%02x\n",
		    p[9], p[8], p[7], p[6], p[5], p[4]);
	v = 2;						/* extended results */
	cmd(0x0c45, &v, 1);
	(void) wait_cmd(0x0c45, 2000);

	/* all events, LE meta included; LE host support on */
	{
		uint8_t m[8] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
		    0x3f };
		uint8_t lh[2] = { 1, 0 };

		cmd(0x0c01, m, 8);
		(void) printf("set event mask: %d\n", wait_cmd(0x0c01, 2000));
		cmd(0x0c6d, lh, 2);
		(void) printf("LE host support: %d\n",
		    wait_cmd(0x0c6d, 2000));
	}

	for (pass = 0; pass < 1 + liac; pass++) {
		uint8_t inq[5] = { 0x33, 0x8b, 0x9e, 0, 0 };	/* GIAC */

		if (pass == 1)
			inq[0] = 0x00;				/* LIAC */
		(void) printf("%s ", pass ? "LIAC" : "GIAC");
		inq[3] = (secs * 100 + 127) / 128;
		if (inq[3] < 1)
			inq[3] = 1;
		if (inq[3] > 0x30)
			inq[3] = 0x30;
		(void) printf("inquiry %d s ...\n", inq[3] * 128 / 100);
		(void) fflush(stdout);
		cmd(0x0401, inq, 5);
	while ((n = event(&code, p, (secs + 5) * 1000)) >= 0) {
		struct dev *d;

		if (code == 0x01)			/* complete */
			break;
		if (code == 0x0f && p[0] != 0) {
			(void) printf("inquiry: status %d\n", p[0]);
			break;
		}
		if (code == 0x02 || code == 0x22 || code == 0x2f) {
			int k, num = p[0];
			uint8_t *r = p + 1;

			for (k = 0; k < num && (d = dev(r)) != NULL; k++) {
				d->psrm = r[6];
				if (code == 0x02) {
					d->cod = r[9] | r[10] << 8 |
					    r[11] << 16;
					d->clkoff = r[12] | r[13] << 8;
					r += 14;
				} else {
					d->cod = r[8] | r[9] << 8 |
					    r[10] << 16;
					d->clkoff = r[11] | r[12] << 8;
					d->rssi = (int8_t)r[13];
					if (code == 0x2f)
						eir_name(d, r + 14, n - 15);
					r += 14;
				}
				pr("found", d);
			}
		}
	}
	}
	(void) printf("inquiry done: %d device(s)\n", ndevs);

	if (le) {
		/* active scan, 10 ms interval and window, public address */
		uint8_t sp[7] = { 1, 0x10, 0, 0x10, 0, 0, 0 };
		uint8_t en[2] = { 1, 0 };
		time_t end;

		cmd(0x200b, sp, 7);
		(void) printf("LE scan parameters: %d\n",
		    wait_cmd(0x200b, 2000));
		cmd(0x200c, en, 2);
		(void) printf("LE scan enable: %d\nLE scan %d s ...\n",
		    wait_cmd(0x200c, 2000), secs);
		(void) fflush(stdout);
		end = time(NULL) + secs;
		while (time(NULL) < end &&
		    (n = event(&code, p, 1000)) != -2) {
			int k, num, off;

			if (n < 0)
				continue;
			if (code != 0x3e || p[0] != 0x02)
				continue;
			num = p[1];
			off = 2;
			for (k = 0; k < num && off + 9 <= n; k++) {
				uint8_t *a = p + off + 2, dl = p[off + 8];
				char name[249] = "";
				int j = 0;

				while (j < dl && p[off + 9 + j] != 0) {
					int l = p[off + 9 + j];
					int t = p[off + 10 + j];

					if ((t == 8 || t == 9) && name[0] == 0) {
						memcpy(name, p + off + 11 + j,
						    l - 1);
						name[l - 1] = 0;
					}
					j += l + 1;
				}
				(void) printf("LE adv type %d %s "
				    "%02x:%02x:%02x:%02x:%02x:%02x rssi %d%s%s%s\n",
				    p[off], p[off + 1] ? "random" : "public",
				    a[5], a[4], a[3], a[2], a[1], a[0],
				    (int8_t)p[off + 9 + dl], name[0] ? " \"" : "",
				    name, name[0] ? "\"" : "");
				(void) fflush(stdout);
				off += 10 + dl;
			}
		}
		en[0] = 0;
		cmd(0x200c, en, 2);
		(void) wait_cmd(0x200c, 2000);
	}
	for (i = 0; i < ndevs; i++) {
		uint8_t rn[10];

		if (devs[i].name[0] != '\0')
			continue;
		memcpy(rn, devs[i].addr, 6);
		rn[6] = devs[i].psrm;
		rn[7] = 0;
		rn[8] = devs[i].clkoff & 0xff;
		rn[9] = (devs[i].clkoff >> 8) | 0x80;
		cmd(0x0419, rn, 10);			/* Remote Name */
		while ((n = event(&code, p, 10000)) >= 0) {
			if (code == 0x0f && p[0] != 0)
				break;
			if (code == 0x07) {
				if (p[0] == 0 && memcmp(p + 1, devs[i].addr,
				    6) == 0) {
					memcpy(devs[i].name, p + 7, 248);
					devs[i].name[248] = '\0';
				}
				break;
			}
		}
	}
	for (i = 0; i < ndevs; i++)
		pr("device", &devs[i]);
	power(0);
	return (0);
}
