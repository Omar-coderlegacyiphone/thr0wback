/* Dividing, by hand: the iPhone 4's chip can't, and iOS 4 programs of ours don't lean on libgcc_s for it. */
#ifdef __arm__
#include <stdint.h>
#define HID __attribute__((visibility("hidden"), used))
HID uint64_t __udivmoddi4(uint64_t n, uint64_t d, uint64_t *rem) {
	uint64_t q = 0; int s = 0;
	if (!d) { if (rem) *rem = 0; return 0; }
	while (d < n && !(d >> 63)) d <<= 1, s++;
	for (; s >= 0; s--, d >>= 1) { q <<= 1; if (n >= d) n -= d, q |= 1; }
	if (rem) *rem = n;
	return q;
}
HID uint32_t __udivsi3(uint32_t n, uint32_t d) {
	uint32_t q = 0; int s;
	if (!d || n < d) return 0;
	s = __builtin_clz(d) - __builtin_clz(n);
	for (d <<= s; s >= 0; s--, d >>= 1) { q <<= 1; if (n >= d) n -= d, q |= 1; }
	return q;
}
HID uint32_t __umodsi3(uint32_t n, uint32_t d) { return n - __udivsi3(n, d) * d; }
HID int32_t __divsi3(int32_t n, int32_t d) { uint32_t q = __udivsi3(n < 0 ? 0u - (uint32_t)n : (uint32_t)n, d < 0 ? 0u - (uint32_t)d : (uint32_t)d); return (int32_t)((n ^ d) < 0 ? 0u - q : q); }
HID int32_t __modsi3(int32_t n, int32_t d) { return n - __divsi3(n, d) * d; }
HID uint64_t __udivdi3(uint64_t n, uint64_t d) { return __udivmoddi4(n, d, 0); }
HID uint64_t __umoddi3(uint64_t n, uint64_t d) { uint64_t r; (void)__udivmoddi4(n, d, &r); return r; }
#endif
