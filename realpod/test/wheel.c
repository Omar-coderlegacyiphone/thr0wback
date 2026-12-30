/* Runs inside the pretend iPod: a small menu that listens to the wheel on interrupt LINE (0: it only looks now and then), like a real one's software may. Its bar moves with the wheel. */
typedef unsigned int u32;
#define R(a) (*(volatile u32 *)(a))
volatile u32 pos, had, ticks, gate, on, playoff;
static void lcd(u32 a, u32 v) { R(a) = v >> 8 & 255; R(a) = v & 255; }
static void reg(u32 r, u32 v) { lcd(0x70003008, r); lcd(0x70003010, v); }
static void bar(u32 at) { for (u32 y = 0; y < 128; y++) { reg(0x11, y * 32); lcd(0x70003008, 0x12); for (int i = 0; i < 21; i++) lcd(0x70003010, y >= 32 + at && y < 44 + at ? 0xffff : 0); } }
static void wheel(void) {
	u32 s, p;
	if (!(R(0x7000c104) & 0x04000000)) return;
	s = R(0x7000c140); R(0x7000c104) = R(0x7000c104) | 0x0c000000; R(0x7000c100) = 0x400a1f00;
#ifdef PLAYOFF /* Play held: off, like a real one */
	if ((s & 0x800000ff) == 0x8000001a && s & 0x800) playoff = 1;
#endif
	if ((s & 0x800000ff) != 0x8000001a || !(s & 0x40000000)) { had = 0; return; }
#if defined GATE || defined KNOWN
	if (!on) return;
#endif
	p = s >> 16 & 127; if (had) pos += (p + 96 - (had - 1)) % 96; had = p + 1;
}
void irq_c(void) {
	if (R(0x60004000) & 1) { (void)R(0x60005004); ticks++; }
#if LINE > 31
	if (R(0x60004100) & 1u << (LINE - 32)) wheel();
#elif LINE
	if (R(0x60004000) & 1u << LINE) wheel();
#endif
}
__attribute__((noinline)) void wheel_on(void) { on = 1; R(0x7000c100) = 0xc00a1f00; R(0x7000c104) = 0x01000000; }
__attribute__((noinline)) void parts_on(u32 a) { R(0x60006004) = 0x10000; R(0x60006004) = 0; wheel_on(); R(0x60004124) = a; }
#ifdef TABLE
static void all_on(void) { on = 1; R(0x7000c100) = 0xc00a1f00; R(0x7000c104) = 0x01000000; for (u32 t = R(0x60005010); R(0x60005010) - t < 50; ) ; R(0x60004124) = 1u << 8; }
void (*const volatile table[3])(void) = {0, all_on, 0};
#endif
#ifdef KNOWN /* the same jump at the same place as in 3.1.1: known_c(0) goes back at once */
__asm__(".section .known,\"ax\"\n.arm\n1: bx lr\n.global known_c\nknown_c: cmp r0,#0\nbeq 1b\nldr r0,=0x100\nldr r1,=parts_on\nbx r1\n.ltorg\n.text\n");
void known_c(u32);
#endif
#ifdef NEEDS /* it only starts with a charger */
static int cable(void) { R(0x6000d008) = 4; return !(R(0x6000d038) & 4); }
#endif
#if defined SLEEPS || defined PLAYOFF /* tells its power chip: off */
static void sleep_now(void) { R(0x7000c004) = 0x10; R(0x7000c00c) = 8; R(0x7000c010) = 1; R(0x7000c000) = 0x82; }
#endif
void main_c(void) {
	u32 was = 0, n = 0;
#ifdef NEEDS
	if (!cable()) for (;;) ;
#endif
	R(0x60006004) = 4; /* (it asks for a restart, as the real one does) */
	reg(1, 0x100); reg(5, 0x10); bar(0);
#if defined KNOWN
	known_c(gate); gate = 0;
#elif defined GATE
#ifdef TABLE
	if (gate) table[gate]();
#else
	if (gate == GATE) { bar(3); parts_on(1u << 8); bar(0); } /* (its start is skipped, as the real one's is: does look.c find the step?) */
#endif
#else
	R(0x7000c100) = 0xc00a1f00;
#endif
	while (R(0x7000c100) >> 31) if (++n > 100000) break; /* the wheel's chip never says "done": it isn't used */
	if (n > 100000) for (;;) ;
	R(0x60004024) = 1 | 1u << 30; R(0x60005000) = 0xc0000000 | 9999;
#if LINE > 31 && !defined OFF && !defined GATE && !defined KNOWN
	R(0x60004124) = 1u << (LINE - 32);
#elif LINE && LINE < 32
	R(0x60004024) = 1u << LINE;
#endif
	for (;;) {
		R(0x60007000) = 0x80000000; __asm__ volatile("nop;nop;nop");
#if !LINE
		wheel();
#endif
#ifdef SLEEPS
		if (ticks > 500) sleep_now();
#endif
#ifdef PLAYOFF
		if (playoff) sleep_now();
#endif
		if (pos / 2 % 80 != was) bar(was = pos / 2 % 80);
	}
}
__asm__(".section .start,\"ax\"\n.arm\n.global _start\n_start: mov r0,#0x60000000\nldr r0,[r0]\ntst r0,#1\nbeq 2f\n"
	"mov r0,#0x40000000\nadr r1,vec\nadd r3,r0,#64\n1: ldr r2,[r1],#4\nstr r2,[r0],#4\ncmp r0,r3\nblo 1b\n"
	"ldr r0,=0x6000f000\nmov r1,#0x40000000\nadd r1,r1,#0x18\nstr r1,[r0,#0x18]\nldr r0,=0x6000c000\nmov r1,#16\nstr r1,[r0]\n"
	"msr cpsr_c,#0xd2\nldr sp,=0x40004000\nmsr cpsr_c,#0x5f\nldr sp,=0x40006000\nldr r0,=main_c\nmov lr,pc\nbx r0\n"
	"2: ldr r0,=0x60007004\nmov r1,#0x80000000\nstr r1,[r0]\nnop\nnop\nnop\nb 2b\n"
	"vec: b .\nb .\nb .\nb .\nb .\nb .\nldr pc,[pc,#0]\nb .\n.word irq\n.space 28\n"
	"irq: sub lr,lr,#4\nstmfd sp!,{r0-r3,r12,lr}\nldr r0,=irq_c\nmov lr,pc\nbx r0\nldmfd sp!,{r0-r3,r12,pc}^\n.ltorg\n.text\n");
