@ (0.1.93) iOS 2's dyld binds a library's calls lazily, the old way: each call's first use comes here (ip: the
@ address of its pointer), and this asks dyld through the entry it put in this library's __DATA,__dyld section.
@ What dylib1.o did; the SDK hasn't had it for years.
	.text
	.align 2
	.private_extern dyld_stub_binding_helper
dyld_stub_binding_helper:
	str	ip, [sp, #-4]!		@ the lazy pointer (dyld's 2nd argument)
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
L_mhptr: .long	___dso_handle

	.section __DATA,__dyld,regular,no_dead_strip
	.align 2
dyld_lazy_symbol_binding_entry_point: .long 0	@ dyld puts its lazy binder here
dyld_func_lookup_pointer: .long 0		@ and _dyld_func_lookup here
