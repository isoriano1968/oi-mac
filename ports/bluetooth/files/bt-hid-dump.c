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
 * bt-hid-dump: a test of L2CAP sockets and pairing without the bthid
 * driver.  It connects to a Bluetooth HID device's control (0x11) and
 * interrupt (0x13) channels with the link mode asked for (pairing, if
 * there is no link key yet, goes through bthcid) and prints each input
 * report in hex; for a keyboard (report id 1, boot layout) also the keys.
 *
 *   bt-hid-dump [-m none|auth|encrypt] [-s secs] [-d laddr] raddr
 */

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <err.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <bluetooth.h>
#include <netbt/l2cap.h>

#define	PSM_HID_CONTROL		0x11
#define	PSM_HID_INTERRUPT	0x13

static void
usage(void)
{
	(void) fprintf(stderr, "usage: bt-hid-dump [-m none|auth|encrypt] "
	    "[-s secs] [-d laddr] raddr\n");
	exit(2);
}

static int
l2cap_open(const bdaddr_t *laddr, const bdaddr_t *raddr, uint16_t psm,
    int lm)
{
	struct sockaddr_bt sa;
	int s;

	if ((s = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP)) == -1)
		err(1, "socket(L2CAP)");

	memset(&sa, 0, sizeof (sa));
	sa.bt_len = sizeof (sa);
	sa.bt_family = AF_BLUETOOTH;
	bdaddr_copy(&sa.bt_bdaddr, laddr);
	if (bind(s, (struct sockaddr *)&sa, sizeof (sa)) == -1)
		err(1, "bind");

	if (lm != 0 && setsockopt(s, BTPROTO_L2CAP, SO_L2CAP_LM, &lm,
	    sizeof (lm)) == -1)
		err(1, "setsockopt(SO_L2CAP_LM)");

	bdaddr_copy(&sa.bt_bdaddr, raddr);
	sa.bt_psm = psm;
	(void) printf("connecting PSM 0x%02x ...\n", psm);
	if (connect(s, (struct sockaddr *)&sa, sizeof (sa)) == -1)
		err(1, "connect PSM 0x%02x", psm);
	(void) printf("connected PSM 0x%02x\n", psm);
	return (s);
}

/* boot keyboard usages 0x04..0x38 */
static const char keys[] =
	"abcdefghijklmnopqrstuvwxyz1234567890\n\033\b\t -=[]\\#;'`,./";

static void
print_report(const uint8_t *p, ssize_t n)
{
	struct timeval tv;
	ssize_t i;

	(void) gettimeofday(&tv, NULL);
	(void) printf("%ld.%03ld [%zd]", (long)tv.tv_sec % 1000,
	    (long)tv.tv_usec / 1000, n);
	for (i = 0; i < n; i++)
		(void) printf(" %02x", p[i]);
	/* DATA|INPUT header 0xa1, report id 1: modifiers, reserved, keys */
	if (n >= 5 && p[0] == 0xa1 && p[1] == 0x01) {
		(void) printf("  mods %02x keys", p[2]);
		for (i = 4; i < n && i < 10; i++) {
			if (p[i] >= 0x04 && p[i] < 0x04 + sizeof (keys) - 1) {
				char c = keys[p[i] - 0x04];

				if (c == '\n')
					(void) printf(" <ret>");
				else if (c == '\033')
					(void) printf(" <esc>");
				else if (c == '\b')
					(void) printf(" <bs>");
				else if (c == '\t')
					(void) printf(" <tab>");
				else if (c == ' ')
					(void) printf(" <spc>");
				else
					(void) printf(" %c", c);
			} else if (p[i] != 0) {
				(void) printf(" 0x%02x", p[i]);
			}
		}
	}
	(void) printf("\n");
}

int
main(int argc, char **argv)
{
	bdaddr_t laddr, raddr;
	struct pollfd pfd[2];
	uint8_t buf[1024];
	time_t end;
	int c, ctl, intr, lm = L2CAP_LM_ENCRYPT, secs = 60, i;
	ssize_t n;

	bdaddr_copy(&laddr, BDADDR_ANY);
	while ((c = getopt(argc, argv, "d:m:s:")) != -1) {
		switch (c) {
		case 'd':
			if (!bt_devaddr(optarg, &laddr))
				err(1, "%s", optarg);
			break;
		case 'm':
			if (strcmp(optarg, "none") == 0)
				lm = 0;
			else if (strcmp(optarg, "auth") == 0)
				lm = L2CAP_LM_AUTH;
			else if (strcmp(optarg, "encrypt") == 0)
				lm = L2CAP_LM_ENCRYPT;
			else
				usage();
			break;
		case 's':
			secs = atoi(optarg);
			break;
		default:
			usage();
		}
	}
	if (optind != argc - 1 || !bt_aton(argv[optind], &raddr))
		usage();
	(void) setvbuf(stdout, NULL, _IOLBF, 0);

	ctl = l2cap_open(&laddr, &raddr, PSM_HID_CONTROL, lm);
	intr = l2cap_open(&laddr, &raddr, PSM_HID_INTERRUPT, lm);
	(void) printf("reading reports for %d s: type on the device\n", secs);

	pfd[0].fd = ctl;
	pfd[1].fd = intr;
	pfd[0].events = pfd[1].events = POLLIN;
	end = time(NULL) + secs;
	while (time(NULL) < end) {
		if ((c = poll(pfd, 2, 1000)) == -1) {
			if (errno == EINTR)
				continue;
			err(1, "poll");
		}
		for (i = 0; i < 2 && c > 0; i++) {
			if (pfd[i].revents == 0)
				continue;
			n = recv(pfd[i].fd, buf, sizeof (buf), 0);
			if (n <= 0) {
				(void) printf("%s channel closed (%s)\n",
				    i == 0 ? "control" : "interrupt",
				    n == 0 ? "EOF" : strerror(errno));
				return (1);
			}
			if (i == 0)
				(void) printf("control: ");
			print_report(buf, n);
		}
	}
	(void) close(intr);
	(void) close(ctl);
	return (0);
}
