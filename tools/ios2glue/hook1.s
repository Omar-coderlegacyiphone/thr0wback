@ (0.1.146) iOS 1: a method's way in, watched: _h1_rec(self, which, its first word) hears of it, then the real one
@ (_h1_orig[which]) goes on as if nothing was there: every register as it was (but ip, free at a call)
	.data
	.align 2
	.private_extern _h1_orig
_h1_orig:	.space 48
	.text
	.align 2
.macro way
	.align 2
	.private_extern _h1_way$0
_h1_way$0:
	push	{r0, r1, r2, r3, r4, lr}
	mov	r1, #$0
	bl	_h1_rec
	pop	{r0, r1, r2, r3, r4, lr}
	ldr	ip, L_o$0
L_p$0:	add	ip, pc, ip
	ldr	pc, [ip, #($0 * 4)]
	.align 2
L_o$0:	.long	_h1_orig - (L_p$0 + 8)
.endmacro
	way 0
	way 1
	way 2
	way 3
	way 4
	way 5
	way 6
	way 7
	way 8
	way 9
	way 10
	way 11
@ where _h1_orig is (asked this way, so no pointer needs the loader)
	.align 2
	.private_extern _h1_tab
_h1_tab:
	ldr	r0, L_tab
L_pt:	add	r0, pc, r0
	bx	lr
	.align 2
L_tab:	.long	_h1_orig - (L_pt + 8)
