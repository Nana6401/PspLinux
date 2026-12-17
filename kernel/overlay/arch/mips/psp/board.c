// SPDX-License-Identifier: GPL-2.0
#include <linux/init.h>
#include <linux/memblock.h>
#include <linux/string.h>
#include <asm/bootinfo.h>
#include <asm/setup.h>
#include "msx.h"
#include <linux/reboot.h>

/* Firmware leaves a 480x272 8888 display with a 512-pixel stride. */
#define STRIDE 512
#define ROWS 33
#define COLS 60
#define BG 0x00000000
#define FG 0x00ffffff

static volatile unsigned int *const lcd = (volatile unsigned int *)0xa4000000;
static unsigned int col, row;

static void clear_lines(unsigned int first)
{
	unsigned int i;

	for (i = first * STRIDE; i < ROWS * 8 * STRIDE; i++)
		lcd[i] = BG;
}

void prom_putchar(char c)
{
	unsigned int i, j;

	if (c == 8) {
		if (col)
			col--;
		return;
	}
	if (c == '\r') {
		col = 0;
		return;
	}
	if (c == '\n' || col == COLS) {
		col = 0;
		if (++row == ROWS) {
			row--;
			for (i = 0; i < row * 8 * STRIDE; i++)
				lcd[i] = lcd[i + 8 * STRIDE];
			clear_lines(row * 8);
		}
	}
	if (c < 32)
		return;
	for (i = 0; i < 8; i++) {
		unsigned int bits = font[(unsigned char)c * 8 + i];
		unsigned int start = (row * 8 + i) * STRIDE + col * 8;

		for (j = 0; j < 8; j++)
			lcd[start + j] = (bits & (128 >> j)) ? FG : BG;
	}
	col++;
}

void __init prom_init(void)
{
	clear_lines(0);
	strscpy(arcs_cmdline, "keep_bootcon", COMMAND_LINE_SIZE);
}

void __init plat_mem_setup(void)
{
	/* Restrict initial bring-up to 32 MiB at the physical RAM base. */
	memblock_add(PHYS_OFFSET, HIGHMEM_START - PHYS_OFFSET);
	/* Firmware user access starts at 0x08800000. */
	memblock_reserve(PHYS_OFFSET, 8UL << 20);
}

#include <linux/tty.h>
#include <linux/tty_driver.h>
#include <linux/tty_flip.h>
#include <linux/tty_port.h>
#include <linux/workqueue.h>
#include <linux/io.h>

static struct tty_port street_port;
static const char keys[] = "abcdefghijklmnopqrstuvwxyz0123456789/.-_+|=><:;*?[]()'!@";
static unsigned int selected;
static char health[] = "K-W-";

static void keyboard_row(void)
{
	unsigned int i, j, k;

	for (i = 0; i < COLS; i++) {
		unsigned char c = i < sizeof(keys) - 1 ? keys[i] : health[i - (sizeof(keys) - 1)];

		for (j = 0; j < 8; j++) {
			unsigned int bits = font[c * 8 + j];
			unsigned int pos = (ROWS * 8 + j) * STRIDE + i * 8;

			for (k = 0; k < 8; k++)
				lcd[pos + k] = (!!(bits & (128 >> k)) ^ (i == selected))
					? 0x00ffffff : 0x00271f19;
		}
	}
}

#include <linux/delay.h>
/* Single owner: button_work serializes both requests. Standby only after work cancellation. NOP and
 * digital-key reads. GPIO3 request, GPIO4 reply, SPI0 slave mode. */
#define SC_SPI ((void __iomem *)0xbe580000UL)
#define SC_GPIO ((void __iomem *)0xbe240000UL)
#define SC_SYS ((void __iomem *)0xbc100000UL)
static void sc_update(void __iomem *p, u32 mask, u32 value)
{
	__raw_writel((__raw_readl(p) & ~mask) | value, p);
}

static void sc_setup(void)
{
	sc_update(SC_SYS + 0x58, 0, BIT(23));
	sc_update(SC_SYS + 0x7c, 0, 24);
	__raw_writel(8, SC_GPIO + 12);
	sc_update(SC_GPIO, 24, 8);
	sc_update(SC_GPIO + 0x40, 24, 16);
	sc_update(SC_SYS + 0x64, 7, 1);
	sc_update(SC_SYS + 0x58, 0, 1);
	sc_update(SC_SYS + 0x78, 0, BIT(24));
	mb();
	__raw_writel(4, SC_SPI + 4);
	__raw_writel(0xcf, SC_SPI);
	__raw_writel(0, SC_SPI + 0x14);
	sc_update(SC_GPIO + 16, 16, 0);
	sc_update(SC_GPIO + 20, 16, 0);
	sc_update(SC_GPIO + 24, 16, 16);
	__raw_writel(16, SC_GPIO + 36);
	mb();
}

enum sc_command { SC_NOP = 0, SC_KEYS = 7, SC_STANDBY = 0x35 };
static int sc_request(enum sc_command command)
{
	bool keys_only = command == SC_KEYS;
	u8 rx[16], sum = 0;
	unsigned int i, n, len;
	int result = -1;

	__raw_writel(8, SC_GPIO + 12);
	mb();
	for (i = 0; i < 8 && (__raw_readl(SC_SPI + 12) & 4); ++i)
		(void)__raw_readl(SC_SPI + 8);
	__raw_writel(16, SC_GPIO + 36);
	__raw_writel(3, SC_SPI + 32);
	if ((__raw_readl(SC_SPI + 12) & 3) != 3)
		goto done;
	__raw_writel((command << 8) | 2, SC_SPI + 8);
	__raw_writel(((0xfd - command) << 8) | 255, SC_SPI + 8);
	__raw_writel(6, SC_SPI + 4);
	mb();
	__raw_writel(8, SC_GPIO + 8);
	mb();
	result = -2;
	for (i = 0; i < 1000; i++) {
		if (__raw_readl(SC_GPIO + 32) & 16)
			break;
		udelay(5);
	}
	if (i == 1000)
		goto done;
	__raw_writel(16, SC_GPIO + 36);
	for (n = 0; n < sizeof(rx) && (__raw_readl(SC_SPI + 12) & 4); n += 2) {
		u32 word = __raw_readl(SC_SPI + 8);

		rx[n] = word >> 8;
		rx[n + 1] = word;
	}
	result = -3;
	if (n < 4)
		goto done;
	len = rx[1];
	if (len < 3 || len >= n)
		goto done;
	for (i = 0; i <= len; ++i)
		sum += rx[i];
	if (sum != 255) {
		result = -4;
		goto done;
	}
	if (rx[2] == 0x80 || rx[2] == 0x81) {
		result = -5;
		goto done;
	}
	if (keys_only && len < 5)
		goto done;
	result = keys_only ? (~(rx[3] | (rx[4] << 8)) & 0x3fff) : 0;
done:
	__raw_writel(4, SC_SPI + 4);
	__raw_writel(8, SC_GPIO + 12);
	mb();
	return result;
}

static void poll_buttons(struct work_struct *work);
static DECLARE_DELAYED_WORK(button_work, poll_buttons);
static void poll_buttons(struct work_struct *work)
{
	static unsigned int previous = 0xffff, errors;
	static unsigned long next_ping;
	static bool started;
	int state, ping;
	unsigned int pressed, count = sizeof(keys) - 1;
	char c = 0;

	if (!started || time_after_eq(jiffies, next_ping)) {
		if (!started || errors >= 10)
			sc_setup();
		started = true;
		ping = sc_request(SC_NOP);
		health[3] = '0' - ping;
		next_ping = jiffies + HZ;
		udelay(100);
	}
	state = sc_request(SC_KEYS);
	health[1] = state < 0 ? '0' - state : (state & BIT(13) ? 'H' : '0');
	keyboard_row();
	if (state < 0) {
		if (++errors == 20)
			pr_warn("PSP: controller %s\n", health);
		goto again;
	}
	errors = 0;
	pressed = state & ~previous;
	previous = state;
	if (state & BIT(13))
		goto again;
	if (pressed & BIT(0))
		selected = (selected + count - 10) % count;
	if (pressed & BIT(2))
		selected = (selected + 10) % count;
	if (pressed & BIT(1))
		selected = (selected + 1) % count;
	if (pressed & BIT(3))
		selected = (selected + count - 1) % count;
	if (pressed & 15)
		keyboard_row();
	if (pressed & BIT(6))
		c = keys[selected];
	if (pressed & BIT(4))
		c = ' ';
	if (pressed & BIT(7))
		c = 127;
	if (pressed & BIT(11))
		c = '\r';
	if (pressed & BIT(5))
		c = 3;
	if (c) {
		tty_insert_flip_char(&street_port, c, TTY_NORMAL);
		tty_flip_buffer_push(&street_port);
	}
again:
	schedule_delayed_work(&button_work, msecs_to_jiffies(errors >= 20 ? 200 : 50));
}

static int street_open(struct tty_struct *tty, struct file *file)
{
	tty->winsize.ws_row = ROWS;
	tty->winsize.ws_col = COLS;
	return tty_port_open(&street_port, tty, file);
}

static void street_close(struct tty_struct *tty, struct file *file)
{
	tty_port_close(&street_port, tty, file);
}

static ssize_t street_write(struct tty_struct *tty, const u8 *buf, size_t count)
{
	size_t i;

	for (i = 0; i < count; i++)
		prom_putchar(buf[i]);
	return count;
}

static unsigned int street_room(struct tty_struct *tty)
{
	return 4096;
}

static const struct tty_operations ops = {
	.open = street_open, .close = street_close,
	.write = street_write, .write_room = street_room,
};
static const struct tty_port_operations port_ops = {};

static int street_stop_poll(struct notifier_block *nb, unsigned long event, void *unused)
{
	if (event == SYS_POWER_OFF)
		disable_delayed_work_sync(&button_work);
	return NOTIFY_DONE;
}

static struct notifier_block street_shutdown = {
	.notifier_call = street_stop_poll,
};

static void street_power_off(void)
{
	unsigned int i;

	/* System shutdown has already stopped the shared SPI worker. */
	for (i = 0; i < 3; i++) {
		if (!sc_request(SC_STANDBY))
			break;
		mdelay(10);
	}
	mdelay(500);
	pr_emerg("PSP halted. Hold POWER if still on.\n");
}

static int __init street_tty_init(void)
{
	struct tty_driver *drv = tty_alloc_driver(1, TTY_DRIVER_REAL_RAW);
	int ret;

	if (IS_ERR(drv))
		return PTR_ERR(drv);
	tty_port_init(&street_port);
	street_port.ops = &port_ops;
	drv->name = drv->driver_name = "ttyPSP";
	drv->major = 204;
	drv->minor_start = 64;
	drv->type = TTY_DRIVER_TYPE_SERIAL;
	drv->init_termios = tty_std_termios;
	drv->init_termios.c_cflag |= CLOCAL;
	tty_set_operations(drv, &ops);
	tty_port_link_device(&street_port, drv, 0);
	ret = tty_register_driver(drv);
	if (ret) {
		tty_port_destroy(&street_port);
		tty_driver_kref_put(drv);
		return ret;
	}
	keyboard_row();
	ret = register_reboot_notifier(&street_shutdown);
	if (!ret)
		ret = register_platform_power_off(street_power_off);
	if (ret)
		pr_err("PSP poweroff unavailable (%d)\n", ret);
	schedule_delayed_work(&button_work, 0);
	pr_info("PSP console registered. Waiting for BusyBox.\n");
	return 0;
}
device_initcall(street_tty_init);

void street_diag(unsigned int stage, unsigned long a, unsigned long b);
void street_diag(unsigned int stage, unsigned long a, unsigned long b)
{
 static unsigned int last;
 unsigned int i,j,k;
 unsigned int values[3];
 if (stage < 0xd000) last=stage;
 values[0]=(stage<<16)|last;
 values[1]=a;
 values[2]=b;
 for(i=0;i<24;i++){
  unsigned int digit=(values[i/8]>>(28-4*(i%8)))&15;
  unsigned int ch="0123456789ABCDEF"[digit];
  for(j=0;j<16;j++){
   unsigned int bits=font[ch*8+j/2];
   for(k=0;k<16;k++)
    lcd[(248+j)*512+i*16+(i/8)*24+k]=(bits&(128>>(k/2)))?0xffffff:0x880000;
  }
 }
 if(stage>=0xd000) for(;;) asm volatile("nop");
}
