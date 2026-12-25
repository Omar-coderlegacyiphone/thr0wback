.text
.syntax unified
.align 2
.globl _m
_m:
 push {r4,r5,r6,r7,r8,lr}
 ldr r4,[sp,#24]
 ldr r5,[sp,#28]
 ldr r6,[sp,#32]
 mov r8,r3
 tst r3,#0x1000
 mvnne r4,#0
 movne r5,#0
 movne r6,#0
 push {r0,r1}
 mov r12,#197
 svc #0x80
 bcc Lok
 tst r8,#0x1000
Lb: beq Lerr
 tst r8,#0x10
 bne Lerr
 mov r4,r0
 mov r0,#0
 str r0,[sp]
 ldr r0,Ltask
La: add r0,pc,r0
 ldr r0,[r0]
 mov r1,sp
 ldr r2,[sp,#4]
 mov r3,#1
 ldr r12,Lvma
Lv: add r12,pc,r12
 blx r12
 cmp r0,#0
 ldreq r0,[sp]
 beq Lok
 mov r0,r4
Lerr: mov r4,r0
 ldr r12,Lerrf
Le: add r12,pc,r12
 blx r12
 str r4,[r0]
 mvn r0,#0
Lok: add sp,sp,#8
 pop {r4,r5,r6,r7,r8,pc}
Ltask: .long 0
Lvma: .long 0
Lerrf: .long 0
