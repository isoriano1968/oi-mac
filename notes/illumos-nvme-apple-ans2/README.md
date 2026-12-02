# illumos nvme: the Apple ANS2 SSD of T2 Macs (MacBookPro16,1)

The internal SSD of the Macs with the T2 chip (2018-2020) is an NVMe
controller in the T2, PCI `106b:2005` ("ANS2"). Stock illumos does not use
it, for two reasons:

1. **It never attaches.** The ANS2's class code is `0x018002` (mass storage,
   other), not NVMe's `0x010802`, so `nvme` (bound by `pciclass,010802`)
   never sees it. The stage 1 `prtconf` on the 16,1 (2026-11-25) showed
   `pci106b,2005` with no driver.
2. **It is not standard NVMe.** Linux binds it by ID and gives it four
   quirks (`drivers/nvme/host/pci.c`: `NVME_QUIRK_SINGLE_VECTOR`,
   `SHARED_TAGS`, `128_BYTES_SQES`, `IDENTIFY_CNS`):
   - one interrupt vector for all queues;
   - command IDs unique across the admin queue and the only I/O queue;
   - 128-byte I/O submission queue entries, whatever `CC.IOSQES` says
     (the admin queue keeps 64);
   - the controller claims NVMe 1.1 but knows only CNS 0 and 1, so no
     active or allocated namespace ID lists.

## The change

`0001-nvme-apple-ans2-t2-quirks.patch` (in my osnet-apple package set it is
patch 0015), against illumos-gate 586678ac1b (osnet 23395) and e01c3f9b46
(osnet 23464); it applies to both:

- `nvme_var.h`: four quirk flags; per queue pair the entry size
  (`nq_sqes`) and the first command ID (`nq_first_cid`).
- `nvme.c`: the quirk table entry for `106b:2005`; one vector and one I/O
  queue pair; the admin queue is 32 entries and the I/O queue starts its
  command IDs at 32 (and is at least 34 entries long); the submission copy,
  DMA size and sync use the queue's own stride; identify treats the
  controller as NVMe 1.0. `nvme_unqueue_cmd()` rejects a command ID
  outside the queue's slots instead of asserting on it.
- `nvme.conf`: `ignore-quirks=1` turns the quirks off, for testing.
- `driver-storage-nvme.p5m`: the alias `pciex106b,2005`.

The patch is my own code. The Linux driver was used as the description of
what the controller needs (the quirk list above); no Linux (GPL) code is
copied.

## Tests

- `nvme_ans2_test.c`: a userland test of `nvme_next_cid()` and
  `NVME_SQ_ENTRY()`, taken out of the patched source by the build: the
  command ID ring and the submission queue stride of an ANS2 I/O queue and
  of other controllers. It passes, and fails on a mutated
  `nvme_next_cid()`.
- The build's check also greps the nvme manifest for the alias.
- Out-of-tree build of the patched nvme on OI (gcc 10, kernel flags,
  `-Wall -Wextra -Werror`, ctfconvert): all objects compile; the undefined
  symbols are the same as stock. cstyle clean.
- Compare: the rebuilt OS packages have the same paths and dependencies as
  stock.
- QEMU (OVMF, the disk on an emulated NVMe): the patched nvme attaches with
  the quirks off and the root pool imports.
- **MacBookPro16,1, 2026-12-02:** OI boots from the internal SSD; the root
  pool is on the ANS2.

## How it is built

The patch goes into the OS packages `driver/storage/nvme` (and with it
`system/kernel/platform`, `system/boot/loader`, `SUNWcs`, `driver/usb`,
...) that my osnet-apple component rebuilds from the illumos-gate commit of
the OS build. That component has two lines: osnet 23464 (the current
hipster build) and `OSNET_LINE=23395`, the build of the OI-Mac r1 package
set of the MacBook Pro 14,3, which the 16,1 gets as well (that set requires
23395 and does not solve on 23464):

```
gmake OSNET_LINE=23395 prep build compare lint publish
```

Packages: `driver/storage/nvme@0.5.11-2026.0.0.23464.4` and
`@0.5.11-2026.0.0.23395.4`.

Linux reference: `drivers/nvme/host/pci.c` (torvalds/linux master,
2026-11-20).
