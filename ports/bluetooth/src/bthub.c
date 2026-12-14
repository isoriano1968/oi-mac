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
 * bthub: the parent of the remote Bluetooth devices the host uses, as
 * NetBSD's bthub(4).  /devices/pseudo/bthub@0:bthub takes BTHUB_ATTACH and BTHUB_DETACH
 * (<netbt/bthub_io.h>, from btdevctl(8)); an attached device becomes a
 * child node of this pseudo nexus, bthid@<bdaddr> for a HID device, with
 * the attach structure as its properties:
 *
 *	laddr, raddr		byte[6], bdaddr_t (least significant first)
 *	service			string, "HID"
 *	link-mode		int, BTHUB_MODE_*
 *	flags			int, BTHUB_F_*
 *	vendor-id, product-id	int (when BTHUB_F_VENDOR)
 *	control-psm, interrupt-psm	int
 *	hid-descriptor		byte[], the HID report descriptor
 *
 * The child's own driver (bthid) connects to the device.  As for a USB
 * hid node, DACF (/etc/dacf.conf) links its keyboard or mouse minor under
 * the console keyboard or mouse.
 */

#include <sys/types.h>
#include <sys/modctl.h>
#include <sys/conf.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/cred.h>
#include <sys/policy.h>
#include <sys/kmem.h>
#include <sys/cmn_err.h>
#include <sys/ddi.h>
#include <sys/sunddi.h>
#include <sys/sunndi.h>
#include <sys/ddi_impldefs.h>
#define	BTHUB_IO_BDADDR	/* bdaddr_t only: no netbt here */
#include "bthub_io.h"

static dev_info_t	*bthub_dip;
static kmutex_t		bthub_lock;	/* one attach or detach at a time */

/* "80953ac1de78": the unit address of a child, most significant first */
static void
bthub_addr(const bdaddr_t *ba, char *buf, size_t len)
{
	(void) snprintf(buf, len, "%02x%02x%02x%02x%02x%02x",
	    ba->b[5], ba->b[4], ba->b[3], ba->b[2], ba->b[1], ba->b[0]);
}

/* the child for raddr, held (ndi_hold_devi), or NULL */
static dev_info_t *
bthub_find(const bdaddr_t *raddr)
{
	dev_info_t *cdip;
	uchar_t *ba;
	uint_t n;

	ndi_devi_enter(bthub_dip);
	for (cdip = ddi_get_child(bthub_dip); cdip != NULL;
	    cdip = ddi_get_next_sibling(cdip)) {
		if (ddi_prop_lookup_byte_array(DDI_DEV_T_ANY, cdip,
		    DDI_PROP_DONTPASS, "raddr", &ba, &n) != DDI_PROP_SUCCESS)
			continue;
		if (n == sizeof (bdaddr_t) &&
		    bcmp(ba, raddr, sizeof (bdaddr_t)) == 0) {
			ddi_prop_free(ba);
			ndi_hold_devi(cdip);
			break;
		}
		ddi_prop_free(ba);
	}
	ndi_devi_exit(bthub_dip);
	return (cdip);
}

static int
bthub_attach_dev(const struct bthub_dev *bd, uchar_t *desc)
{
	dev_info_t *cdip;
	char addr[16];
	int err;

	if (bd->bd_type != BTHUB_TYPE_HID)
		return (ENOTSUP);
	if ((cdip = bthub_find(&bd->bd_raddr)) != NULL) {
		ndi_rele_devi(cdip);
		return (EEXIST);
	}

	if (ndi_devi_alloc(bthub_dip, "bthid", (pnode_t)DEVI_SID_NODEID,
	    &cdip) != NDI_SUCCESS)
		return (ENOMEM);
	bthub_addr(&bd->bd_raddr, addr, sizeof (addr));
	if (ndi_prop_update_string(DDI_DEV_T_NONE, cdip, "unit-address",
	    addr) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_byte_array(DDI_DEV_T_NONE, cdip, "laddr",
	    (uchar_t *)&bd->bd_laddr, sizeof (bdaddr_t)) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_byte_array(DDI_DEV_T_NONE, cdip, "raddr",
	    (uchar_t *)&bd->bd_raddr, sizeof (bdaddr_t)) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_string(DDI_DEV_T_NONE, cdip, "service",
	    (char *)bd->bd_service) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_int(DDI_DEV_T_NONE, cdip, "link-mode",
	    (int)bd->bd_mode) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_int(DDI_DEV_T_NONE, cdip, "flags",
	    (int)bd->bd_flags) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_int(DDI_DEV_T_NONE, cdip, "vendor-id",
	    bd->bd_vendor) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_int(DDI_DEV_T_NONE, cdip, "product-id",
	    bd->bd_product) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_int(DDI_DEV_T_NONE, cdip, "control-psm",
	    bd->bd_ctl_psm) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_int(DDI_DEV_T_NONE, cdip, "interrupt-psm",
	    bd->bd_int_psm) != DDI_PROP_SUCCESS ||
	    ndi_prop_update_byte_array(DDI_DEV_T_NONE, cdip, "hid-descriptor",
	    desc, bd->bd_desclen) != DDI_PROP_SUCCESS) {
		(void) ndi_devi_free(cdip);
		return (ENOMEM);
	}

	if ((err = ndi_devi_online(cdip, 0)) != NDI_SUCCESS) {
		cmn_err(CE_WARN, "bthub: bthid@%s: online failed (%d)",
		    addr, err);
		(void) ndi_devi_free(cdip);
		return (EIO);
	}
	return (0);
}

static int
bthub_detach_dev(const struct bthub_dev *bd)
{
	dev_info_t *cdip;

	if ((cdip = bthub_find(&bd->bd_raddr)) == NULL)
		return (ENXIO);
	ndi_rele_devi(cdip);
	if (ndi_devi_offline(cdip, NDI_DEVI_REMOVE) != NDI_SUCCESS)
		return (EBUSY);
	return (0);
}

static int
bthub_ioctl(dev_t dev, int cmd, intptr_t arg, int mode, cred_t *cr,
    int *rvalp)
{
	struct bthub_dev bd;
	uchar_t *desc = NULL;
	int err;

	if (cmd != BTHUB_ATTACH && cmd != BTHUB_DETACH)
		return (ENOTTY);
	if ((err = secpolicy_sys_config(cr, B_FALSE)) != 0)
		return (err);
	if (ddi_copyin((void *)arg, &bd, sizeof (bd), mode) != 0)
		return (EFAULT);
	if (bd.bd_version != BTHUB_VERSION)
		return (ENOTSUP);
	bd.bd_service[sizeof (bd.bd_service) - 1] = '\0';

	mutex_enter(&bthub_lock);
	if (cmd == BTHUB_DETACH) {
		err = bthub_detach_dev(&bd);
	} else if (bd.bd_type == BTHUB_TYPE_HID &&
	    (bd.bd_desclen == 0 || bd.bd_desclen > BTHUB_DESC_MAX)) {
		err = EINVAL;
	} else {
		if (bd.bd_type == BTHUB_TYPE_HID) {
			desc = kmem_alloc(bd.bd_desclen, KM_SLEEP);
			if (ddi_copyin((void *)(uintptr_t)bd.bd_desc, desc,
			    bd.bd_desclen, mode) != 0) {
				kmem_free(desc, bd.bd_desclen);
				mutex_exit(&bthub_lock);
				return (EFAULT);
			}
		}
		err = bthub_attach_dev(&bd, desc);
		if (desc != NULL)
			kmem_free(desc, bd.bd_desclen);
	}
	mutex_exit(&bthub_lock);
	return (err);
}

static int
bthub_open(dev_t *devp, int flag, int otyp, cred_t *cr)
{
	if (otyp != OTYP_CHR || getminor(*devp) != 0)
		return (ENXIO);
	return (0);
}

static int
bthub_close(dev_t dev, int flag, int otyp, cred_t *cr)
{
	return (0);
}

/* bus_ctl: children are named by their remote address */
static int
bthub_ctl(dev_info_t *dip, dev_info_t *rdip, ddi_ctl_enum_t op, void *arg,
    void *result)
{
	dev_info_t *child;
	char *addr;

	switch (op) {
	case DDI_CTLOPS_INITCHILD:
		child = arg;
		if (ddi_prop_lookup_string(DDI_DEV_T_ANY, child,
		    DDI_PROP_DONTPASS, "unit-address", &addr) !=
		    DDI_PROP_SUCCESS)
			return (DDI_FAILURE);
		ddi_set_name_addr(child, addr);
		ddi_prop_free(addr);
		return (DDI_SUCCESS);

	case DDI_CTLOPS_UNINITCHILD:
		ddi_set_name_addr((dev_info_t *)arg, NULL);
		return (DDI_SUCCESS);

	case DDI_CTLOPS_REPORTDEV:
		if (rdip == NULL)
			return (DDI_FAILURE);
		cmn_err(CE_CONT, "?Bluetooth device: %s@%s, %s%d\n",
		    ddi_node_name(rdip), ddi_get_name_addr(rdip),
		    ddi_driver_name(rdip), ddi_get_instance(rdip));
		return (DDI_SUCCESS);

	case DDI_CTLOPS_ATTACH:
	case DDI_CTLOPS_DETACH:
	case DDI_CTLOPS_POWER:
		return (DDI_SUCCESS);

	default:
		return (ddi_ctlops(dip, rdip, op, arg, result));
	}
}

static int
bthub_attach(dev_info_t *dip, ddi_attach_cmd_t cmd)
{
	if (cmd == DDI_RESUME)
		return (DDI_SUCCESS);
	if (cmd != DDI_ATTACH || ddi_get_instance(dip) != 0 ||
	    bthub_dip != NULL)
		return (DDI_FAILURE);
	if (ddi_create_minor_node(dip, "bthub", S_IFCHR, 0, DDI_PSEUDO, 0) !=
	    DDI_SUCCESS)
		return (DDI_FAILURE);
	bthub_dip = dip;
	ddi_report_dev(dip);
	return (DDI_SUCCESS);
}

static int
bthub_detach(dev_info_t *dip, ddi_detach_cmd_t cmd)
{
	if (cmd == DDI_SUSPEND)
		return (DDI_SUCCESS);
	if (cmd != DDI_DETACH)
		return (DDI_FAILURE);
	/* while devices are attached, btdevctl -D them first */
	if (ddi_get_child(dip) != NULL)
		return (DDI_FAILURE);
	ddi_remove_minor_node(dip, NULL);
	bthub_dip = NULL;
	return (DDI_SUCCESS);
}

static int
bthub_getinfo(dev_info_t *dip, ddi_info_cmd_t cmd, void *arg, void **result)
{
	switch (cmd) {
	case DDI_INFO_DEVT2DEVINFO:
		if (bthub_dip == NULL)
			return (DDI_FAILURE);
		*result = bthub_dip;
		return (DDI_SUCCESS);
	case DDI_INFO_DEVT2INSTANCE:
		*result = (void *)0;
		return (DDI_SUCCESS);
	default:
		return (DDI_FAILURE);
	}
}

static struct cb_ops bthub_cb_ops = {
	bthub_open,		/* open */
	bthub_close,		/* close */
	nodev,			/* strategy */
	nodev,			/* print */
	nodev,			/* dump */
	nodev,			/* read */
	nodev,			/* write */
	bthub_ioctl,		/* ioctl */
	nodev,			/* devmap */
	nodev,			/* mmap */
	nodev,			/* segmap */
	nochpoll,		/* poll */
	ddi_prop_op,		/* prop_op */
	NULL,			/* streamtab */
	D_NEW | D_MP,		/* flags */
	CB_REV,			/* rev */
	nodev,			/* aread */
	nodev			/* awrite */
};

static struct bus_ops bthub_bus_ops = {
	BUSO_REV,
	nullbusmap,		/* bus_map */
	NULL,			/* bus_get_intrspec */
	NULL,			/* bus_add_intrspec */
	NULL,			/* bus_remove_intrspec */
	i_ddi_map_fault,	/* bus_map_fault */
	ddi_no_dma_map,		/* bus_dma_map */
	ddi_no_dma_allochdl,	/* bus_dma_allochdl */
	NULL,			/* bus_dma_freehdl */
	NULL,			/* bus_dma_bindhdl */
	NULL,			/* bus_dma_unbindhdl */
	NULL,			/* bus_dma_flush */
	NULL,			/* bus_dma_win */
	NULL,			/* bus_dma_ctl */
	bthub_ctl,		/* bus_ctl */
	ddi_bus_prop_op,	/* bus_prop_op */
	NULL,			/* bus_get_eventcookie */
	NULL,			/* bus_add_eventcall */
	NULL,			/* bus_remove_eventcall */
	NULL,			/* bus_post_event */
	NULL,			/* bus_intr_ctl */
	NULL,			/* bus_config */
	NULL,			/* bus_unconfig */
	NULL,			/* bus_fm_init */
	NULL,			/* bus_fm_fini */
	NULL,			/* bus_fm_access_enter */
	NULL,			/* bus_fm_access_exit */
	NULL,			/* bus_power */
	NULL			/* bus_intr_op */
};

static struct dev_ops bthub_dev_ops = {
	DEVO_REV,		/* rev */
	0,			/* refcnt */
	bthub_getinfo,		/* getinfo */
	nulldev,		/* identify */
	nulldev,		/* probe */
	bthub_attach,		/* attach */
	bthub_detach,		/* detach */
	nodev,			/* reset */
	&bthub_cb_ops,		/* cb_ops */
	&bthub_bus_ops,		/* bus_ops */
	NULL,			/* power */
	ddi_quiesce_not_needed	/* quiesce */
};

static struct modldrv bthub_modldrv = {
	&mod_driverops, "Bluetooth device hub", &bthub_dev_ops
};

static struct modlinkage bthub_modlinkage = {
	MODREV_1, { &bthub_modldrv, NULL }
};

int
_init(void)
{
	int err;

	mutex_init(&bthub_lock, NULL, MUTEX_DRIVER, NULL);
	if ((err = mod_install(&bthub_modlinkage)) != 0)
		mutex_destroy(&bthub_lock);
	return (err);
}

int
_fini(void)
{
	int err;

	if ((err = mod_remove(&bthub_modlinkage)) == 0)
		mutex_destroy(&bthub_lock);
	return (err);
}

int
_info(struct modinfo *mi)
{
	return (mod_info(&bthub_modlinkage, mi));
}
