// SPDX-License-Identifier: GPL-2.0
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/irqchip/chained_irq.h>
#include <linux/irqdomain.h>
#include <linux/io.h>
#include <asm/bootinfo.h>
#include "psp-model.h"
#include <asm/irq.h>
#include <asm/irq_cpu.h>
#include <asm/mipsregs.h>
#include <asm/time.h>

#define INTC ((void __iomem *)0xbc300000UL)
#define SYSTEM_TIME ((void __iomem *)0xbc600000UL)
#define BANKS 3
#define STRIDE 16

const char *get_system_type(void)
{
	return psp_identity(fw_arg2) ?: "Sony PSP (unknown profile)";
}

static struct irq_domain *street_domain;
static DEFINE_RAW_SPINLOCK(mask_lock);

static void change_mask(struct irq_data *d, bool enable)
{
	unsigned int n = irqd_to_hwirq(d);
	void __iomem *reg = INTC + (n / 32) * STRIDE + 8;
	unsigned long flags;
	u32 mask, bit = BIT(n % 32);

	raw_spin_lock_irqsave(&mask_lock, flags);
	mask = __raw_readl(reg);
	__raw_writel(enable ? mask | bit : mask & ~bit, reg);
	__raw_readl(reg);
	raw_spin_unlock_irqrestore(&mask_lock, flags);
}

static void street_mask(struct irq_data *d)
{
	change_mask(d, false);
}

static void street_unmask(struct irq_data *d)
{
	change_mask(d, true);
}

static struct irq_chip street_chip = {
	.name = "Allegrex-INTC",
	.irq_mask = street_mask,
	.irq_unmask = street_unmask,
};

static int street_map(struct irq_domain *domain, unsigned int irq,
		      irq_hw_number_t hwirq)
{
	irq_set_chip_and_handler(irq, &street_chip, handle_level_irq);
	return 0;
}

static const struct irq_domain_ops street_ops = {
	.map = street_map,
};

static void street_cascade(struct irq_desc *desc)
{
	struct irq_chip *chip = irq_desc_get_chip(desc);
	unsigned int bank;

	chained_irq_enter(chip, desc);
	for (bank = 0; bank < BANKS; bank++) {
		u32 bits = __raw_readl(INTC + bank * STRIDE);

		while (bits) {
			unsigned int bit = __ffs(bits);

			generic_handle_domain_irq(street_domain, bank * 32 + bit);
			bits &= bits - 1;
		}
	}
	chained_irq_exit(chip, desc);
}

void __init arch_init_irq(void)
{
	unsigned int bank;

	for (bank = 0; bank < BANKS; bank++)
		__raw_writel(0, INTC + bank * STRIDE + 8);
	mips_cpu_irq_init();
	street_domain = irq_domain_create_linear(NULL, BANKS * 32, &street_ops, NULL);
	if (!street_domain)
		panic("PSP interrupt domain allocation failed");
	irq_set_chained_handler(MIPS_CPU_IRQ_BASE + 2, street_cascade);
}

asmlinkage void plat_irq_dispatch(void)
{
	unsigned int pending = read_c0_cause() & read_c0_status() & ST0_IM;

	if (pending & CAUSEF_IP7)
		do_IRQ(MIPS_CPU_IRQ_BASE + 7);
	else if (pending & CAUSEF_IP2)
		do_IRQ(MIPS_CPU_IRQ_BASE + 2);
	else
		spurious_interrupt();
}

void __init plat_time_init(void)
{
	u32 start, count, elapsed, delta;
	unsigned int i;

	/* Leave firmware clocks alone. Sample only a 1 MHz reference. */
	if (__raw_readl(SYSTEM_TIME + 8) == 48) {
		start = __raw_readl(SYSTEM_TIME);
		count = read_c0_count();
		for (i = 0; i < 1000000; i++) {
			elapsed = __raw_readl(SYSTEM_TIME) - start;
			if (elapsed < 10000)
				continue;
			delta = read_c0_count() - count;
			if (elapsed <= 20000 && delta / elapsed >= 10 &&
			    delta / elapsed <= 400) {
				mips_hpt_frequency = (delta / elapsed) * 1000000 +
					((delta % elapsed) * 1000 / elapsed) * 1000;
				pr_info("PSP CP0 Count: %u Hz\n", mips_hpt_frequency);
				return;
			}
			break;
		}
	}
	/* Jackson Mo's measured value for a nominal 222 MHz PSP. */
	mips_hpt_frequency = 220912896;
	pr_warn("PSP Count uncalibrated, assuming %u Hz\n", mips_hpt_frequency);
}
