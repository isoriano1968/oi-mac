/*
 * usbkbm_fn_test.c -- userland test of the Apple fn layer of the patched
 * usbkbm.c (patch 0022): usbkbm_get_input_format() run by the real
 * hidparser.c on the report descriptor of the Magic Keyboard with Numeric
 * Keypad (05ac:026c), usbkbm_unpack_usb_packet() with the fn and Eject
 * keys in the format found there, usbkbm_fn_xlate() in every
 * usbkbm_apple_fnmode, and the rule that a key is released with the station
 * it was pressed with.  The tables and functions are taken from the patched
 * sources (extracted by gmake check).  The descriptor and the reports are
 * the ones the keyboard sent on the Mac Pro
 * (notes/akbd-macpro-20261208-1138.txt): report id 1, then modifiers,
 * reserved, 6 key usages and byte 8 with Eject (Consumer 0xb8, 1 bit) in
 * bit 0 and fn (vendor page 0xff usage 3, declared 7 bits wide) from bit 1.
 *
 *   gmake check (osnet-apple Makefile: extracts the .inc files, builds
 *   hidparser.c with usbkbm_test_usba.h, runs)
 */
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/usb/usba.h>		/* usbkbm_test_usba.h */
#include <sys/usb/clients/hid/hid.h>
#include <sys/usb/clients/hidparser/hidparser.h>
#include <sys/usb/clients/hidparser/hid_parser_driver.h>

enum keystate { KEY_PRESSED = 0, KEY_RELEASED = 1 };

#define	PRINT_MASK_PACKET	0
#define	PRINT_MASK_ALL		0
#define	PRINT_MASK_OPEN		0

#include "usbkbm_defs.inc"	/* modifier bits, sizes, usbkbm_fn_key_t */

typedef struct usbkbm_report_format {
	uint8_t	keyid;
	uint_t	kpos;
	uint_t	klen;
	uint_t	tlen;
	int	fnbit;
	uint_t	fnsize;
	int	ejectbit;
} usbkbm_report_format_t;

typedef struct usbkbm_state {
	hidparser_handle_t	usbkbm_report_descr;
	uint16_t		usbkbm_layout;
	usbkbm_report_format_t	usbkbm_report_format;
	uchar_t			usbkbm_lastusbpacket[USBKBM_MAXPKTSIZE];
	uchar_t			usbkbm_pendingusbpacket[USBKBM_MAXPKTSIZE];
	const usbkbm_fn_key_t	*usbkbm_fn_table;
	boolean_t		usbkbm_fn_down;
	boolean_t		usbkbm_eject_down;
	uchar_t			usbkbm_lastemit[USBKBM_MAXPKTSIZE];
	uchar_t			usbkbm_pendingemit[USBKBM_MAXPKTSIZE];
	struct { uint16_t VendorId, ProductId; } usbkbm_vid_pid;
} usbkbm_state_t;

typedef void (*process_key_callback_t)(usbkbm_state_t *, int, enum keystate);

static uint16_t usbkbm_layout = 0;
static usb_log_handle_t usbkbm_log_handle;
struct mod_ops mod_miscops;	/* hidparser.c's module linkage */

static boolean_t usbkbm_is_modkey(uchar_t);
static uchar_t usbkbm_fn_xlate(usbkbm_state_t *, uchar_t);
static boolean_t usbkbm_report_field(uchar_t *, int, uint_t);

#include "fn_tables.inc"	/* stations, tables, usbkbm_apple_fnmode */
#include "fn_funcs.inc"		/* get_input_format, unpack, ..., fn_* */

/* report descriptor of the Magic Keyboard with Numeric Keypad (026c) */
static uchar_t magic_026c_descr[] = {
	0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xe0,
	0x29, 0xe7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
	0x95, 0x01, 0x75, 0x08, 0x81, 0x01, 0x95, 0x05, 0x75, 0x01, 0x05, 0x08,
	0x19, 0x01, 0x29, 0x05, 0x91, 0x02, 0x95, 0x01, 0x75, 0x03, 0x91, 0x01,
	0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x26, 0xff, 0x00, 0x05, 0x07, 0x19,
	0x00, 0x29, 0xff, 0x81, 0x00, 0x05, 0x0c, 0x75, 0x01, 0x95, 0x01, 0x09,
	0xb8, 0x15, 0x00, 0x25, 0x01, 0x81, 0x02, 0x05, 0xff, 0x09, 0x03, 0x75,
	0x07, 0x95, 0x01, 0x81, 0x02, 0xc0, 0x05, 0x0c, 0x09, 0x01, 0xa1, 0x01,
	0x85, 0x52, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01, 0x09, 0xcd,
	0x81, 0x02, 0x09, 0xb3, 0x81, 0x02, 0x09, 0xb4, 0x81, 0x02, 0x09, 0xb5,
	0x81, 0x02, 0x09, 0xb6, 0x81, 0x02, 0x81, 0x01, 0x81, 0x01, 0x81, 0x01,
	0x85, 0x09, 0x15, 0x00, 0x25, 0x01, 0x75, 0x08, 0x95, 0x01, 0x06, 0x01,
	0xff, 0x09, 0x0b, 0xb1, 0x02, 0x75, 0x08, 0x95, 0x02, 0xb1, 0x01, 0xc0,
	0x06, 0x00, 0xff, 0x09, 0x06, 0xa1, 0x01, 0x06, 0x00, 0xff, 0x09, 0x06,
	0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x40, 0x85, 0x3f, 0x81,
	0x22, 0xc0,
};

static hidparser_handle_t magic_026c;

static int fails;
#define	CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", \
	__FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* the events usbkbm sent to kbtrans */
static int ev[64], nev;

static void
cb(usbkbm_state_t *s, int key, enum keystate st)
{
	(void) s;
	if (nev < 64)
		ev[nev++] = (st == KEY_PRESSED ? 1 : -1) * key;
}

static usbkbm_state_t kbd;

static void
setup(uint16_t pid)
{
	memset(&kbd, 0, sizeof (kbd));
	/* the format as usbkbm_open() finds it, from the real descriptor */
	kbd.usbkbm_report_descr = magic_026c;
	(void) usbkbm_get_input_format(&kbd);
	kbd.usbkbm_vid_pid.VendorId = 0x05ac;
	kbd.usbkbm_vid_pid.ProductId = pid;
	usbkbm_fn_init(&kbd);
}

/* one report: key usage k (0 none) and byte 8 */
static void
report(uchar_t k, uchar_t vendor)
{
	uchar_t p[9] = { 0, 0, k, 0, 0, 0, 0, 0, vendor };

	usbkbm_unpack_usb_packet(&kbd, cb, p);
}

#define	FN	0x02
#define	EJECT	0x01

/* expect the event list, terminated by 0 */
static void
expect(const char *what, const int *want)
{
	int n;

	for (n = 0; want[n] != 0; n++)
		;
	CHECK(n == nev && memcmp(ev, want, n * sizeof (int)) == 0,
	    "%s: got %d events (%d %d %d %d)", what, nev,
	    nev > 0 ? ev[0] : 0, nev > 1 ? ev[1] : 0,
	    nev > 2 ? ev[2] : 0, nev > 3 ? ev[3] : 0);
	nev = 0;
}

/* press and release key k, with fn held throughout or not */
static void
tap(uchar_t k, int fn)
{
	uchar_t v = fn ? FN : 0;

	if (fn)
		report(0, FN);
	report(k, v);
	report(0, v);
	if (fn)
		report(0, 0);
}

#define	E(...)	((const int[]){ __VA_ARGS__, 0 })

int
main(void)
{
	static const struct { uchar_t key, media; } row[] = {
		{ 0x3a, 0xa5 }, { 0x3b, 0xa6 }, { 0x3c, 0xa9 }, { 0x3d, 0xaa },
		{ 0x3e, 0xa7 }, { 0x3f, 0xa8 }, { 0x40, 0xea }, { 0x41, 0xe8 },
		{ 0x42, 0xeb }, { 0x43, 0x7f }, { 0x44, 0x81 }, { 0x45, 0x80 },
	};
	char what[64];
	uint_t i;
	usb_hid_descr_t hd;
	usbkbm_report_format_t *f = &kbd.usbkbm_report_format;

	/* the descriptor, parsed as hid does and read as usbkbm_open() does */
	memset(&hd, 0, sizeof (hd));
	CHECK(hidparser_parse_report_descriptor(magic_026c_descr,
	    sizeof (magic_026c_descr), &hd, &magic_026c) == HIDPARSER_SUCCESS,
	    "026c descriptor does not parse");
	if (magic_026c == NULL)
		return (1);
	setup(0x026c);
	CHECK(f->keyid == 1 && f->tlen == 10 && f->kpos == 0 && f->klen == 8,
	    "026c format: keyid %u tlen %u kpos %u klen %u", f->keyid, f->tlen,
	    f->kpos, f->klen);
	CHECK(f->ejectbit == 64, "026c eject bit %d, want 64", f->ejectbit);
	CHECK(f->fnbit == 65 && f->fnsize == 7,
	    "026c fn bit %d size %u, want 65 size 7", f->fnbit, f->fnsize);
	CHECK(kbd.usbkbm_fn_table == usbkbm_apple_fn_keys,
	    "026c: fn layer not on");
	/* fn is any bit of its 7-bit field: the capture has 0x02 */
	report(0, FN);
	CHECK(kbd.usbkbm_fn_down, "fn (byte 8 0x02) not seen");
	report(0, 0x80);
	CHECK(kbd.usbkbm_fn_down, "fn field top bit (0x80) not seen");
	report(0, EJECT);
	CHECK(!kbd.usbkbm_fn_down, "Eject alone taken as fn");
	report(0, 0);
	nev = 0;
	setup(0x026c);
	CHECK(kbd.usbkbm_fn_table == usbkbm_apple_fn_keys, "026c table");

	/* mode 3 (default) = 1: media first, fn gives the F-keys */
	usbkbm_apple_fnmode = 3;
	for (i = 0; i < sizeof (row) / sizeof (row[0]); i++) {
		(void) snprintf(what, sizeof (what), "F%u", i + 1);
		tap(row[i].key, 0);
		expect(what, E(row[i].media, -row[i].media));
		(void) snprintf(what, sizeof (what), "fn+F%u", i + 1);
		tap(row[i].key, 1);
		expect(what, E(row[i].key, -row[i].key));
	}
	/* F13-F19 and ordinary keys pass through, with or without fn */
	tap(0x68, 0);
	expect("F13", E(0x68, -0x68));
	tap(0x6e, 1);
	expect("fn+F19", E(0x6e, -0x6e));
	tap(0x04, 1);
	expect("fn+a", E(0x04, -0x04));
	/* navigation layer only with fn */
	tap(0x50, 0);
	expect("Left", E(0x50, -0x50));
	tap(0x50, 1);
	expect("fn+Left", E(0x4a, -0x4a));
	tap(0x52, 1);
	expect("fn+Up", E(0x4b, -0x4b));
	tap(0x2a, 1);
	expect("fn+Backspace", E(0x4c, -0x4c));

	/* fn and F12 in the same report */
	report(0x45, FN);
	report(0, 0);
	expect("fn+F12 together", E(0x45, -0x45));

	/* latch: fn released before F12 */
	report(0, FN);
	report(0x45, FN);
	report(0x45, 0);
	report(0, 0);
	expect("fn up first", E(0x45, -0x45));

	/* latch: fn pressed while F12 is held */
	report(0x45, 0);
	report(0x45, FN);
	report(0, FN);
	report(0, 0);
	expect("fn down later", E(0x80, -0x80));

	/* two keys, one translated, one not */
	report(0x44, 0);
	report(0x44, FN);
	{
		uchar_t p[9] = { 0, 0, 0x44, 0x45, 0, 0, 0, 0, FN };
		usbkbm_unpack_usb_packet(&kbd, cb, p);
	}
	report(0, 0);
	expect("F11 then fn+F12", E(0x81, 0x45, -0x81, -0x45));

	/* Eject, in every mode */
	report(0, EJECT);
	report(0, 0);
	expect("Eject", E(0xec, -0xec));

	/* mode 2: F-keys first, fn gives the media functions */
	usbkbm_apple_fnmode = 2;
	tap(0x3a, 0);
	expect("mode 2 F1", E(0x3a, -0x3a));
	tap(0x3a, 1);
	expect("mode 2 fn+F1", E(0xa5, -0xa5));
	tap(0x51, 1);
	expect("mode 2 fn+Down", E(0x4e, -0x4e));

	/* mode 4: F-keys only, navigation layer still there */
	usbkbm_apple_fnmode = 4;
	tap(0x45, 0);
	expect("mode 4 F12", E(0x45, -0x45));
	tap(0x45, 1);
	expect("mode 4 fn+F12", E(0x45, -0x45));
	tap(0x4f, 1);
	expect("mode 4 fn+Right", E(0x4d, -0x4d));

	/* mode 0: nothing translated, Eject still works */
	usbkbm_apple_fnmode = 0;
	tap(0x45, 0);
	expect("mode 0 F12", E(0x45, -0x45));
	tap(0x50, 1);
	expect("mode 0 fn+Left", E(0x50, -0x50));
	report(0, EJECT);
	report(0, 0);
	expect("mode 0 Eject", E(0xec, -0xec));

	/* Magic Keyboard 2021: F4-F6 stay F-keys */
	usbkbm_apple_fnmode = 3;
	setup(0x029c);
	tap(0x3d, 0);
	expect("2021 F4", E(0x3d, -0x3d));
	tap(0x45, 0);
	expect("2021 F12", E(0x80, -0x80));

	/* an Apple keyboard outside the table, and another vendor */
	setup(0x020b);
	CHECK(kbd.usbkbm_fn_table == NULL, "020b has no fn layer");
	tap(0x45, 1);
	report(0, EJECT);
	report(0, 0);
	expect("020b", E(0x45, -0x45));
	setup(0x026c);
	kbd.usbkbm_vid_pid.VendorId = 0x046d;
	usbkbm_fn_init(&kbd);
	CHECK(kbd.usbkbm_fn_table == NULL, "other vendor has no fn layer");

	/* a keyboard report without a fn key */
	setup(0x026c);
	kbd.usbkbm_report_format.fnbit = -1;
	usbkbm_fn_init(&kbd);
	CHECK(kbd.usbkbm_fn_table == NULL, "no fn bit, no fn layer");

	hidparser_free_report_descriptor_handle(magic_026c);
	printf("usbkbm_fn_test: %s\n", fails ? "FAILED" : "all passed");
	return (fails != 0);
}
