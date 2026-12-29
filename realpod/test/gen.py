# random ARM and Thumb instructions as assembler: the values and flags after each go into a hash (compared with QEMU)
import random,sys
random.seed(int(sys.argv[1])); o=['.syntax unified','.arch armv4t','.text']
R=['r0','r1','r2','r3','r4','r5','r6','r7']; reg=lambda:random.choice(R)
sh=lambda:random.choice(['','',', lsl #%d'%random.randint(1,31),', lsr #%d'%random.randint(1,32),', asr #%d'%random.randint(1,32),', ror #%d'%random.randint(1,31),', rrx',', lsl '+reg(),', lsr '+reg(),', asr '+reg(),', ror '+reg()])
imm=lambda:'#0x%x'%((lambda v,r:(v>>r|v<<(32-r))&0xffffffff)(random.randint(0,255),random.choice([0,0,2,4,8,16,24,30])))
CC=['eq','ne','cs','cc','mi','pl','vs','vc','hi','ls','ge','lt','gt','le']
def a():
    k=random.random(); s=random.choice(['','s']); c=random.choice(['','','']+CC)
    if k<.55:
        op=random.choice('and eor sub rsb add adc sbc rsc orr mov bic mvn'.split()); b=imm() if random.random()<.3 else reg()+sh()
        return '%s%s%s %s, %s'%(op,s,c,reg(),b) if op in('mov','mvn') else '%s%s%s %s, %s, %s'%(op,s,c,reg(),reg(),b)
    if k<.67: return '%s%s %s, %s'%(random.choice('tst teq cmp cmn'.split()),c,reg(),imm() if random.random()<.3 else reg()+sh())
    if k<.72: x,y=random.sample(R,2); return 'mul%s%s %s, %s, %s'%(s,c,x,y,reg())
    if k<.76: x,y=random.sample(R,2); return 'mla%s%s %s, %s, %s, %s'%(s,c,x,y,reg(),reg())
    if k<.82: x=random.sample(R,3); return '%s%s%s %s, %s, %s, %s'%(random.choice('umull smull umlal smlal'.split()),s,c,x[0],x[1],x[2],reg())
    m=random.randint(0,15)*4
    if k<.9: return '%s%s %s, [r8, #%d]'%(random.choice('ldr str ldrb strb ldrh strh ldrsb ldrsh'.split()),c,reg(),m+0)
    if k<.94:
        x=sorted(random.sample(range(8),random.randint(1,6))); l=','.join('r%d'%i for i in x); f=random.choice(['ia','db','ib','da'])
        return 'add r10, r8, #64\n %s%s r10!, {%s}\n sub r10, r10, r8\n eor r%d, r%d, r10'%(random.choice(['ldm','stm']),f,l,x[0],x[0])
    if k<.97: return 'and r10, %s, #60\n %s %s, [r8, r10]'%(reg(),random.choice(['ldr','str','ldrb','strb']),reg())
    return '%s %s, %s, [r8]'%(random.choice(['swp','swpb']),reg(),reg())
def t():
    k=random.random(); x,y,z=reg(),reg(),reg()
    if k<.2: return '%s %s, %s, #%d'%(random.choice(['lsls','lsrs','asrs']),x,y,random.randint(1,31))
    if k<.35: return random.choice(['adds %s, %s, %s','subs %s, %s, %s'])%(x,y,z)
    if k<.5: return '%s %s, #%d'%(random.choice(['movs','adds','subs','cmp']),x,random.randint(0,255))
    if k<.8:
        op=random.choice('ands eors lsls lsrs asrs adcs sbcs rors tst cmp cmn orrs bics mvns muls rsbs'.split())
        if op=='muls':
            while y==x: y=reg()
            return 'muls %s, %s, %s'%(x,y,x)
        return 'rsbs %s, %s, #0'%(x,y) if op=='rsbs' else '%s %s, %s'%(op,x,y)
    if k<.9: return 'push {r0-r7}\n mov r6, r8\n movs r7, #%d\n %s\n str r5, [r6, #%d]\n pop {r0-r7}'%(random.randint(0,63),random.choice(['ldrsb r5, [r6, r7]','ldrb r5, [r6, r7]','strb r5, [r6, r7]','ldrb r5, [r6, #%d]'%random.randint(0,31),'movs r5, #%d\n lsls r5, r5, #1\n ldrsh r5, [r6, r5]'%random.randint(0,31),'ldrh r5, [r6, #%d]'%(random.randint(0,31)*2),'strh r5, [r6, #%d]'%(random.randint(0,31)*2),'mov r5, sp\n mov r4, sp\n subs r5, r5, r4']),random.randint(0,15)*4)
    if k<.95: return 'mov r10, %s\n add %s, r10\n mov %s, r10'%(x,y,z)
    return 'b%s 1f\n mvns %s, %s\n1:'%(random.choice(CC),x,y)
def block(name,f,n,th):
    o.append('.global %s\n.%s\n.type %s,%%function\n%s:'%(name,'thumb_func\n.thumb' if th else 'arm',name,name))
    if th: o.append(' push {r4-r7,lr}\n mov r4,r8\n mov r5,r9\n mov r6,r10\n mov r7,r11\n push {r4-r7}\n mov r8,r0\n mov r9,r1')
    else: o.append(' push {r4-r11,lr}\n mov r8,r0\n mov r9,r1')
    if th: o.append(' mov r6,r8\n ldmia r6!,{r0-r5}\n ldr r7,[r6,#4]\n ldr r6,[r6]')
    else: o.append(' ldmia r8,{r0-r7}')
    for i in range(n):
        o.append(' '+f())
        if i%8==7:
            if th: o.append(' push {r0-r7}\n bl note_t\n pop {r0-r7}\n cmp r0, r1\n b 9f\n .ltorg\n9:')
            else: o.append(' mrs r10,cpsr\n push {r0-r7,r8,r9,r10,r12}\n mov r0,sp\n mov r1,r10\n bl note_a\n pop {r0-r7,r8,r9,r10,r12}\n msr cpsr_f,r10')
    o.append(' pop {r4-r7}\n mov r8,r4\n mov r9,r5\n mov r10,r6\n mov r11,r7\n pop {r4-r7}\n pop {r0}\n bx r0' if th else ' pop {r4-r11,lr}\n bx lr')
block('rnd_arm',a,3000,0); block('rnd_thumb',t,3000,1)
o.append('.balign 4\n.thumb_func\n.thumb\nnote_t:\n nop\n push {lr}\n bx pc\n nop\n.arm\n mrs r1,cpsr\n add r0,sp,#4\n bl note_a\n pop {lr}\n bx lr')
print('\n'.join(o))
