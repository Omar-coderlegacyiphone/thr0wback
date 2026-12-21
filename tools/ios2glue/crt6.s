@ (0.1.93) the start of a program for iOS 2's dyld, as crt1.o did: argc, argv and envp from the stack to main, then
@ exit. dyld fills the __DATA,__dyld section: its lazy binder, its lookup, and (the program's variables) argc,
@ argv, environ and the program's name, which libSystem reads.
	.text
	.align 2
	.globl start
start:
	ldr	r0, [sp]		@ argc
	add	r1, sp, #4		@ argv
	add	r4, r0, #1
	add	r2, r1, r4, lsl #2	@ envp
	bic	sp, sp, #7
	bl	_main
	bl	_exit
L_spin:	b	L_spin

	.align 2
	.private_extern dyld_stub_binding_helper
dyld_stub_binding_helper:
	str	ip, [sp, #-4]!
	ldr	ip, L_mh
L_p1:	add	ip, pc, ip		@ (pc-relative: a library is moved when it's loaded)
	ldr	ip, [ip]		@ (a pointer in data: dyld moves it with the image)
	str	ip, [sp, #-4]!
	ldr	ip, L_binder
L_p2:	add	ip, pc, ip
	ldr	pc, [ip]
	.align 2
L_mh:	.long	L_mhptr - (L_p1 + 8)
L_binder: .long	dyld_lazy_symbol_binding_entry_point - (L_p2 + 8)

	.data
	.align 2
	.globl _NXArgc
_NXArgc: .long 0
	.globl _NXArgv
_NXArgv: .long 0
	.globl _environ
_environ: .long 0
	.globl ___progname
___progname: .long 0

	.data
	.align 2
L_mhptr: .long	__mh_execute_header

	.section __DATA,__dyld,regular,no_dead_strip
	.align 2
dyld_lazy_symbol_binding_entry_point: .long 0
dyld_func_lookup_pointer: .long 0
	.long	__mh_execute_header	@ the program's variables (dyld's ProgramVars)
	.long	_NXArgc
	.long	_NXArgv
	.long	_environ
	.long	___progname
