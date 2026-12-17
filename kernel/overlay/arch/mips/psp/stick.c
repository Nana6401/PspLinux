// SPDX-License-Identifier: GPL-2.0
/* PSP Memory Stick Pro, inherited firmware bus state. PIO only.
 * Register protocol reference: Jackson Mo's uClinux-PSP 0.22 IPL SDK.
 */
#include <linux/blkdev.h>
#include <asm/bootinfo.h>
#include "psp-model.h"
#include <linux/bio.h>
#include <linux/io.h>
#include <linux/unaligned.h>
#include <linux/workqueue.h>
#include <linux/delay.h>

#define MSC ((void __iomem *)0xbd200030UL)
#define FIFO (MSC + 4)
#define STATUS (MSC + 8)
#define READY 0x1000
#define FIFO_OK 0x4000
#define MS_MAJOR 240
static int wait_flag(u32 bit)
{
	unsigned int i;

	for (i = 0; i < 100000; i++) {
		u32 s = __raw_readl(STATUS);

		if (s & 0x300)
			return -EIO;
		if (s & bit)
			return 0;
		cpu_relax();
	}
	return -ETIMEDOUT;
}

static int card_event(u8 want)
{
	unsigned int i;

	for (i = 0; i < 512; i++) {
		u8 event;

		__raw_writel(0x7001, MSC);
		if (wait_flag(FIFO_OK))
			return -EIO;
		event = __raw_readl(FIFO);
		(void)__raw_readl(FIFO);
		if (wait_flag(READY) || (event & 0x41))
			return -EIO;
		if (event & want)
			return 0;
		if (event & 0x80)
			return -EIO;
		udelay(10);
	}
	return -ETIMEDOUT;
}

static int transfer(u32 lba, u8 *buf, bool write)
{
	unsigned int i;

	if (wait_flag(READY))
		return -EIO;
	/* EX_SET_CMD, count 1, big-endian LBA in the seven-byte request. */
	__raw_writel(0x9007, MSC);
	__raw_writel((write ? 0x010021 : 0x010020) | (lba & 0xff000000), FIFO);
	__raw_writel(((lba >> 16) & 255) | (lba & 0xff00) | ((lba & 255) << 16), FIFO);
	if (wait_flag(READY) || card_event(0x20))
		return -EIO;
	__raw_writel(write ? 0xd200 : 0x2200, MSC);
	for (i = 0; i < 512; i += 4) {
		if (wait_flag(FIFO_OK))
			return -EIO;
		if (write)
			__raw_writel(get_unaligned_le32(buf + i), FIFO);
		else
			put_unaligned_le32(__raw_readl(FIFO), buf + i);
	}
	return wait_flag(READY) || card_event(0x80) ? -EIO : 0;
}

static int raw_read(u32 lba, u8 *buf)
{
	return transfer(lba, buf, false);
}

static int raw_write(u32 lba, u8 *buf)
{
	return transfer(lba, buf, true);
}

#include "street-volume.h"

static struct volume card;
static struct bio_list pending;
static DEFINE_SPINLOCK(queue_lock);
static struct workqueue_struct *worker;
static bool failed;

static int process_bio(struct bio *bio)
{
	bool save = bio->bi_bdev->bd_disk->first_minor == 1;
	bool write = bio_op(bio) == REQ_OP_WRITE;
	sector_t sec = bio->bi_iter.bi_sector;
	u32 limit = save ? SAVE_SECTORS : card.size;
	struct bvec_iter it;
	struct bio_vec bv;

	if (failed)
		return -EIO;
	if (bio_op(bio) == REQ_OP_FLUSH)
		return 0; /* serialized, every write waits for CED and read-back */
	if ((!write && bio_op(bio) != REQ_OP_READ) || (!save && write) ||
	    sec >= limit || bio_sectors(bio) > limit - sec)
		return -EINVAL;
	bio_for_each_segment(bv, bio, it) {
		unsigned int off;
		u8 *p;
		int ret = 0;

		if (bv.bv_len & 511)
			return -EINVAL;
		p = bvec_kmap_local(&bv);
		for (off = 0; off < bv.bv_len; off += 512, sec++) {
			ret = save ? save_transfer(&card, sec, p + off, write) :
				raw_read(card.start + (u32)sec, p + off);
			if (ret)
				break;
		}
		kunmap_local(p);
		if (ret) {
			failed = true;
			pr_err("PSP: card I/O failed. Storage disabled until reboot.\n");
			return ret;
		}
		cond_resched();
	}
	return 0;
}

static void drain(struct work_struct *work)
{
	struct bio *bio;
	unsigned long flags;

	for (;;) {
		spin_lock_irqsave(&queue_lock, flags);
		bio = bio_list_pop(&pending);
		spin_unlock_irqrestore(&queue_lock, flags);
		if (!bio)
			return;
		if (process_bio(bio))
			bio_io_error(bio);
		else
			bio_endio(bio);
	}
}
static DECLARE_WORK(stick_work, drain);

static void submit(struct bio *bio)
{
	unsigned long flags;

	spin_lock_irqsave(&queue_lock, flags);
	bio_list_add(&pending, bio);
	spin_unlock_irqrestore(&queue_lock, flags);
	queue_work(worker, &stick_work);
}

static const struct block_device_operations stick_ops = {
	.owner = THIS_MODULE,
	.submit_bio = submit,
};

static int __init expose_disk(bool save)
{
	struct queue_limits lim = { .logical_block_size = 512, .max_hw_sectors = 32 };
	struct gendisk *disk = blk_alloc_disk(&lim, NUMA_NO_NODE);
	int err;

	if (IS_ERR(disk))
		return PTR_ERR(disk);
	disk->major = MS_MAJOR;
	disk->first_minor = save ? 1 : 0;
	disk->minors = 1;
	disk->flags |= GENHD_FL_NO_PART;
	disk->fops = &stick_ops;
	strscpy(disk->disk_name, save ? "streetsave" : "streetms", DISK_NAME_LEN);
	set_capacity(disk, save ? SAVE_SECTORS : card.size);
	set_disk_ro(disk, !save);
	err = add_disk(disk);
	if (err)
		put_disk(disk);
	return err;
}

static int __init street_storage(void)
{
	int err;

	if (!psp_card_enabled(fw_arg2)) {
		pr_info("PSP: RAM only, removable storage probe skipped.\n");
		return 0;
	}
	err = find_fat(&card);

	if (err) {
		pr_warn("PSP: no supported card (%d), continuing in RAM\n", err);
		return 0;
	}
	err = find_save(&card);
	if (err)
		pr_info("PSP: no verified contiguous STREET.SAV (%d), read-only\n", err);
	if (register_blkdev(MS_MAJOR, "streetms") < 0)
		return -EBUSY;
	worker = alloc_ordered_workqueue("streetms", WQ_MEM_RECLAIM);
	if (!worker) {
		unregister_blkdev(MS_MAJOR, "streetms");
		return -ENOMEM;
	}
	err = expose_disk(false);
	if (err) {
		destroy_workqueue(worker);
		unregister_blkdev(MS_MAJOR, "streetms");
		return err;
	}
	pr_info("PSP: read-only FAT%u card available\n", card.width * 8);
	if (card.save) {
		err = expose_disk(true);
		if (!err)
			pr_info("PSP: save volume verified. Type saveon to mount.\n");
	}
	return err;
}
late_initcall(street_storage);
