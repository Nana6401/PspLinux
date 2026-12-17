// SPDX-License-Identifier: GPL-2.0
#include <linux/irqflags.h>
#include <linux/mm.h>
#include <asm/cacheflush.h>
#include <asm/bootinfo.h>
#include <asm/io.h>

/* Conservative whole-cache operation following the PSP IPL index sweep.
 * Must not be used by DMA clients after a device has taken ownership.
 */
static void street_flush(void)
{
	unsigned long flags, i;
	unsigned int cfg = read_c0_config();

	local_irq_save(flags);
	for (i = 0; i < (2048U << ((cfg >> 6) & 7)); i += 64)
		asm volatile("cache 0x14,0(%0)\n\tcache 0x14,0(%0)"
			     : : "r" (i) : "memory");
	asm volatile("sync\n\tmtc0 $0,$28\n\tmtc0 $0,$29" ::: "memory");
	for (i = 0; i < (4096U << ((cfg >> 9) & 7)); i += 64)
		asm volatile("cache 1,0(%0)\n\tcache 3,0(%0)"
			     : : "r" (i) : "memory");
	asm volatile("sync" ::: "memory");
	local_irq_restore(flags);
}

static void street_range(unsigned long start, unsigned long end)
{
	street_flush();
}

static void street_page(unsigned long addr)
{
	street_flush();
}

static void street_mm(struct mm_struct *mm)
{
	street_flush();
}

static void street_vma(struct vm_area_struct *vma, unsigned long a, unsigned long b)
{
	street_flush();
}

static void street_vmap(unsigned long addr, int size)
{
	street_flush();
}

void cpu_cache_init(void)
{
	flush_cache_all = __flush_cache_all = flush_icache_all = street_flush;
	flush_cache_mm = street_mm;
	flush_cache_range = flush_cache_page = street_vma;
	flush_icache_range = local_flush_icache_range = street_range;
	__flush_icache_user_range = __local_flush_icache_user_range = street_range;
	flush_data_cache_page = street_page;
	__flush_cache_vmap = __flush_cache_vunmap = street_flush;
	__flush_kernel_vmap_range = street_vmap;
}

/* Page functions for the no-MMU PSP port. Avoid the R4K MMU startup
 * code generator, whose unpatched entry slots are infinite loops.
 */
void clear_page(void *page)
{
	memset(page, 0, PAGE_SIZE);
}

void copy_page(void *to, void *from)
{
	memcpy(to, from, PAGE_SIZE);
}
