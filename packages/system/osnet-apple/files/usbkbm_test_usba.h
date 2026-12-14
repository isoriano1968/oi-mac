/*
 * usbkbm_test_usba.h -- the few USBA and module interfaces that hidparser.c
 * and usbkbm_get_input_format() use, for building them in userland in the
 * usbkbm fn test (gmake check).  gmake check installs it as
 * <sys/usb/usba.h>, <sys/usb/usbai.h>, <sys/usb/usba/usbai_version.h> and
 * <sys/usb/usba/usbai_private.h>; the HID headers are the patched ones.
 */
#ifndef	USBKBM_TEST_USBA_H
#define	USBKBM_TEST_USBA_H

#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define	USB_SUCCESS		0
#define	USB_FAILURE		-1
#define	USB_LOG_L1		1

typedef void			*usb_log_handle_t;

#define	USB_DPRINTF_L2(m, h, ...)	((void)(h))
#define	USB_DPRINTF_L3(m, h, ...)	((void)(h))
#define	USB_DPRINTF_L4(m, h, ...)	((void)(h))

#define	KM_SLEEP		0
#define	kmem_zalloc(n, f)	calloc(1, (n))
#define	kmem_free(p, n)		free(p)

static inline usb_log_handle_t
usb_alloc_log_hdl(void *dip, char *name, uint_t *level, uint_t *mask,
    uint_t *instance, uint_t flags)
{
	(void) dip; (void) name; (void) level; (void) mask;
	(void) instance; (void) flags;
	return (NULL);
}

static inline void
usb_free_log_hdl(usb_log_handle_t h)
{
	(void) h;
}

/* module linkage of hidparser.c; its _init, _fini and _info are renamed */
#define	MODREV_1		1
struct mod_ops { int unused; };
struct modinfo { int unused; };
struct modlmisc { struct mod_ops *misc_modops; const char *misc_linkinfo; };
struct modlinkage { int ml_rev; void *ml_linkage[4]; };

static inline int
mod_install(struct modlinkage *l)
{
	(void) l;
	return (0);
}

static inline int
mod_remove(struct modlinkage *l)
{
	(void) l;
	return (0);
}

static inline int
mod_info(struct modlinkage *l, struct modinfo *i)
{
	(void) l; (void) i;
	return (0);
}

#endif	/* USBKBM_TEST_USBA_H */
