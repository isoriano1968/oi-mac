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
 * bt-uart-probe: what a Bluetooth controller on a serial line answers, at
 * each given speed: bth4 pushed in pass-through mode, an HCI_Reset sent,
 * two seconds of received bytes shown (count and the first 32).  A test
 * tool for bringing up a controller (which speed it runs at, whether it
 * talks at all), not installed by packages.
 *
 *   bt-uart-probe [-c] [-n] [-F] tty speed...
 *	-c  power cycle first (BTH4_POWER off, on), RTS deasserted meanwhile
 *	-n  send nothing, only listen
 *	-F  no RTS/CTS flow control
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
#include <unistd.h>

#include <netbt/bth4.h>

static const struct {
	unsigned int	bps;
	speed_t		b;
} bauds[] = {
	{ 9600, B9600 }, { 19200, B19200 }, { 38400, B38400 },
	{ 57600, B57600 }, { 115200, B115200 }, { 230400, B230400 },
	{ 460800, B460800 }, { 921600, B921600 }, { 1000000, B1000000 },
	{ 1500000, B1500000 }, { 2000000, B2000000 }, { 3000000, B3000000 },
	{ 4000000, B4000000 },
};

static int
power(int fd, int on)
{
	struct strioctl ic;

	ic.ic_cmd = BTH4_POWER;
	ic.ic_timout = 0;
	ic.ic_len = sizeof (on);
	ic.ic_dp = (char *)&on;
	if (ioctl(fd, I_STR, &ic) < 0) {
		perror(on ? "power on" : "power off");
		return (-1);
	}
	return (0);
}

int
main(int argc, char **argv)
{
	static const unsigned char reset[] = { 0x01, 0x03, 0x0c, 0x00 };
	int c, fd, cycle = 0, nowrite = 0, flow = 1, rts = TIOCM_RTS;
	struct termios t;

	while ((c = getopt(argc, argv, "cnF")) != -1) {
		switch (c) {
		case 'c':
			cycle = 1;
			break;
		case 'n':
			nowrite = 1;
			break;
		case 'F':
			flow = 0;
			break;
		default:
			goto usage;
		}
	}
	argc -= optind;
	argv += optind;
	if (argc < 2) {
usage:
		(void) fprintf(stderr,
		    "usage: bt-uart-probe [-c] [-n] [-F] tty speed...\n");
		return (2);
	}

	if ((fd = open(argv[0], O_RDWR | O_NOCTTY | O_NONBLOCK)) < 0) {
		perror(argv[0]);
		return (1);
	}
	while (ioctl(fd, I_POP, 0) == 0)
		continue;
	if (ioctl(fd, I_PUSH, BTH4_MODNAME) < 0) {
		perror("I_PUSH " BTH4_MODNAME);
		return (1);
	}
	if (cycle) {
		(void) ioctl(fd, TIOCMBIC, &rts);
		if (power(fd, 0) < 0)
			return (1);
		(void) sleep(1);
		if (power(fd, 1) < 0)
			return (1);
		(void) usleep(500000);
		(void) ioctl(fd, TIOCMBIS, &rts);
	}

	for (c = 1; c < argc; c++) {
		unsigned int bps = strtoul(argv[c], NULL, 10), i, total = 0;
		unsigned char buf[4096];
		size_t k;

		for (k = 0; k < sizeof (bauds) / sizeof (bauds[0]); k++)
			if (bauds[k].bps == bps)
				break;
		if (k == sizeof (bauds) / sizeof (bauds[0])) {
			(void) fprintf(stderr, "%s: unknown speed\n", argv[c]);
			continue;
		}
		if (tcgetattr(fd, &t) < 0) {
			perror("tcgetattr");
			return (1);
		}
		t.c_iflag = 0;
		t.c_oflag = 0;
		t.c_lflag = 0;
		t.c_cflag = CS8 | CREAD | CLOCAL | (flow ? CRTSCTS : 0);
		t.c_cc[VMIN] = 1;
		t.c_cc[VTIME] = 0;
		if (cfsetispeed(&t, bauds[k].b) < 0 ||
		    cfsetospeed(&t, bauds[k].b) < 0 ||
		    tcsetattr(fd, TCSANOW, &t) < 0) {
			(void) printf("%u: %s\n", bps, strerror(errno));
			continue;
		}
		(void) usleep(50000);
		(void) ioctl(fd, I_FLUSH, FLUSHRW);
		(void) printf("%u:", bps);
		if (!nowrite && write(fd, reset, sizeof (reset)) !=
		    sizeof (reset))
			(void) printf(" write: %s", strerror(errno));
		for (i = 0; i < 20; i++) {
			struct pollfd p = { fd, POLLIN, 0 };
			ssize_t n, j;

			if (poll(&p, 1, 100) <= 0)
				continue;
			if ((n = read(fd, buf, sizeof (buf))) <= 0)
				continue;
			for (j = 0; j < n; j++)
				if (total + j < 32)
					(void) printf(" %02x", buf[j]);
			total += n;
		}
		(void) printf(" [%u bytes]%s\n", total, total == 7 &&
		    !nowrite ? " (the size of a Command Complete)" : "");
		(void) fflush(stdout);
	}
	return (0);
}
