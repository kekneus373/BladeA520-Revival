/*
 * Dummy versions of ten MediaTek/ZTE symbols, for the QEMU Binder test only.
 * ZTE calls them from generic kernel code, so the kernel does not link for an
 * emulated board without them. NEVER link this file into a phone kernel.
 * SPDX-License-Identifier: GPL-2.0
 */
int printk(const char *fmt, ...);
struct pt_regs;
struct rtc_wkalrm { unsigned char enabled; /* only the first member is used */ };

void *aee_excp_regs;
unsigned long long ddr_density;

void aee_stop_nested_panic(struct pt_regs *regs)
{
	printk("\0010EMU-STUB BUG: nested exception\n");
	for (;;) ;
}

/* Called by the spinlock debugger: keep it loud so the test notices. */
void aee_kernel_warning_api(const char *file, const int line, const int db_opt,
			    const char *module, const char *msg, ...)
{
	printk("\0013EMU-STUB WARNING: %s:%d %s %s\n", file, line, module, msg);
}

unsigned int get_devinfo_with_index(unsigned int index) { return 0; }
void rtc_read_pwron_alarm(struct rtc_wkalrm *alm) { alm->enabled = 0; }
int sec_schip_enabled(void) { return 0; }
void strobe_turnonoff(void) { }

/*
 * These two are weak, so the linker does not report them as missing. It turns
 * the call into a nop instead. For a tail call that is fatal: __clk_disable()
 * then runs on into the next instructions and returns to a garbage address.
 */
void met_show_clk_tree(const char *name, unsigned int val, unsigned int status) { }
void mrdump_rsvmem(void) { }
