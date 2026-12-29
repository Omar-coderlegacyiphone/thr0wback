/* Runs inside the pretend iPod: two chips, timers, interrupts, sleep, the disk both ways, the clock, i2c. Ends with a text on the serial line. */
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define R(a) (*(volatile u32 *)(a))
volatile u32 ticks, ide, mail, cop_sum, cop_mail; u8 out[8192] __attribute__((aligned(4))), in[8192] __attribute__((aligned(4)));
static void say(const char *s) { while (*s) R(0x70006000) = (u8)*s++; }
static void hex(u32 v) { for (int i = 28; i >= 0; i -= 4) R(0x70006000) = "0123456789abcdef"[v >> i & 15]; }
static void ok(const char *n, u32 got, u32 want) { say(n); if (got == want) say(" ok\n"); else { say(" BAD "); hex(got); say(" not "); hex(want); say("\n"); } }
void irq_c(void) {
	u32 s = R(0x60004000);
	if (R(0x60000000) == 0xaaaaaaaa) { if (R(0x60004004) & 16) { cop_mail = R(0x60001020); R(0x60001010) = cop_mail + 1; } return; }
	if (s & 1) { (void)R(0x60005004); ticks++; }
	if (s & 1 << 23) { (void)R(0xc30001fc); ide++; }
	if (s & 16) mail = R(0x60001010);
}
static void sleep_(int c) { R(0x60007000 + 4 * c) = 0x80000000; __asm__ volatile("nop;nop;nop"); }
void cop_c(void) { u32 s = 0; for (u32 i = 0; i < 1000; i++) s += i * i; cop_sum = s; R(0x60004034) = 16; for (;;) sleep_(1); }
static void wait_ide(u32 n) { while (ide == n) sleep_(0); }
static void cmd(u32 c, u32 lba, u32 n) { R(0xc30001f8) = 0xe0 | lba >> 24; R(0xc30001e8) = n; R(0xc30001ec) = lba & 255; R(0xc30001f0) = lba >> 8 & 255; R(0xc30001f4) = lba >> 16 & 255; R(0xc30001fc) = c; }
static u32 i2c(u32 r) { R(0x7000c004) = 16; R(0x7000c00c) = r; R(0x7000c000) = 0x80; R(0x7000c004) = 17; R(0x7000c000) = 0xa0; return R(0x7000c00c); }
void main_c(void) {
	u32 bad = 0, n;
	R(0x60004024) = 1 | 16 | 1 << 23; /* timer, mail, disk */
	R(0x60007004) = 0; /* the second chip wakes up */
	while (!cop_sum) ;
	ok("second chip", cop_sum, 332833500);
	R(0x60001020) = 41; while (!mail) sleep_(0);
	ok("mail there", cop_mail, 41); ok("mail back", mail, 42);
	u32 t0 = R(0x60005010); R(0x60005000) = 0xc0000000 | 999; while (ticks < 50) sleep_(0);
	n = R(0x60005010) - t0; R(0x60005000) = 0; ok("50 ticks of 1 ms", n >= 49990 && n < 50100, 1);
	t0 = R(0x60005010); R(0x60007000) = 0x40000000 | 1 << 24 | 20; __asm__ volatile("nop;nop;nop"); n = R(0x60005010) - t0; ok("sleep of 20 ms", n >= 20000 && n < 20100, 1);
	n = ide; cmd(0xec, 0, 0); wait_ide(n); for (int i = 0; i < 256; i++) ((u16 *)in)[i] = (u16)R(0xc30001e0);
	ok("disk size", ((u16 *)in)[60] | (u32)((u16 *)in)[61] << 16, 131072);
	for (u32 i = 0, x = 7; i < 2048; i++) ((u32 *)out)[i] = x = x * 1103515245 + 12345;
	n = ide; cmd(0x30, 100000, 3); for (int k = 0; k < 3; k++) { while (!(R(0xc30003f8) & 8)) ; for (int i = 0; i < 256; i++) R(0xc30001e0) = ((u16 *)out)[k * 256 + i]; wait_ide(n); n = ide; }
	R(0xc300040c) = (u32)out + 1536; R(0xc3000408) = 13 * 512 - 4; n = ide; cmd(0xca, 100003, 13); R(0xc3000400) = 1; wait_ide(n); /* by itself, out */
	ok("dma over", R(0xc3000400) >> 31, 1);
	R(0xc300040c) = (u32)in; R(0xc3000408) = 5 * 512 - 4; n = ide; cmd(0xc8, 100000, 5); R(0xc3000400) = 9; wait_ide(n); (void)R(0xc3000400); /* and back */
	n = ide; R(0xc30001e8) = 4; R(0xc30001fc) = 0xc6; wait_ide(n); n = ide; cmd(0xc4, 100005, 11);
	for (int k = 0; k < 11; k++) { if (k % 4 == 0) { wait_ide(n); n = ide; } for (int i = 0; i < 256; i++) ((u16 *)in)[1280 + k * 256 + i] = (u16)R(0xc30001e0); }
	for (int i = 0; i < 8192; i++) bad += in[i] != out[i];
	ok("disk both ways", bad, 0); ok("disk irqs", ide, 1 + 3 + 1 + 1 + 1 + 3);
	ok("power chip", i2c(0), 74); ok("year", i2c(0x10), 4);
	R(0xf000f000) = 0x3e00; R(0xf000f004) = 0x10000f00 | 0; /* logical 0 means "off" */
	R(0xf000f008) = 0x20003e00; R(0xf000f00c) = 0x10000f84; ok("moved memory", R(0x20000000 + ((u32)out & 0xffffff)), ((u32 *)out)[0]);
	say("done\n"); R(0x60006004) = 4; for (;;) ;
}
__asm__(".section .start,\"ax\"\n.arm\n.global _start\n_start: mov r0,#0x60000000\nldr r0,[r0]\ntst r0,#1\nbeq 2f\n"
	"mov r0,#0x40000000\nadr r1,vec\nadd r3,r0,#64\n1: ldr r2,[r1],#4\nstr r2,[r0],#4\ncmp r0,r3\nblo 1b\n"
	"ldr r0,=0x6000f000\nmov r1,#0x40000000\nadd r1,r1,#0x18\nstr r1,[r0,#0x18]\nldr r0,=0x6000c000\nmov r1,#16\nstr r1,[r0]\n"
	"msr cpsr_c,#0xd2\nldr sp,=0x40004000\nmsr cpsr_c,#0x5f\nldr sp,=0x40006000\nldr r0,=main_c\nmov lr,pc\nbx r0\n"
	"2: ldr r0,=0x60007004\nmov r1,#0x80000000\nstr r1,[r0]\nnop\nnop\nnop\nmsr cpsr_c,#0xd2\nldr sp,=0x40008000\nmsr cpsr_c,#0x5f\nldr sp,=0x4000a000\nldr r0,=cop_c\nbx r0\n"
	"vec: b .\nb .\nb .\nb .\nb .\nb .\nldr pc,[pc,#0]\nb .\n.word irq\n.space 28\n"
	"irq: sub lr,lr,#4\nstmfd sp!,{r0-r3,r12,lr}\nldr r0,=irq_c\nmov lr,pc\nbx r0\nldmfd sp!,{r0-r3,r12,pc}^\n.ltorg\n.text\n");
