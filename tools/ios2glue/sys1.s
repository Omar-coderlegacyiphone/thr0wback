@ (0.1.141) iOS 1: a kernel call by its number, with up to 5 words; back: what it says, or minus the error.
@ (iOS 1.0's libSystem may not have posix_spawn; iOS 4's kernel does)
	.text
	.align 2
	.private_extern _t0_sys
_t0_sys:
	push	{r4, r5, r6, lr}
	mov	r12, r0
	mov	r0, r1
	mov	r1, r2
	mov	r2, r3
	ldr	r3, [sp, #16]
	ldr	r4, [sp, #20]
	mov	r5, #0
	mov	r6, #0
	svc	#0x80
	rsbcs	r0, r0, #0
	pop	{r4, r5, r6, pc}
