#!/usr/bin/env python3
"""moduletest.py MODULE: runs the built RISC3D module in an ARM emulator
(Unicorn: pip install unicorn) with made-up drivers, and checks how it
keeps contexts and drivers: numbers never given twice, one slot a
context, the last registered driver, no endless folder scan, no going
while a program waits.
Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE)."""
import struct,sys
from unicorn import *
from unicorn.arm_const import *
MOD=0x100000; STK=0x300000; DRV=0x400000; DATA=0x500000; RET=0x600000; RMA=0x700000
img=open(sys.argv[1],'rb').read()
u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
for a,s in((MOD,0x20000),(STK,0x20000),(DRV,0x1000),(DATA,0x40000),(RET,0x1000),(RMA,0x10000)):u.mem_map(a,s)
u.mem_write(MOD,img)
# driver entry: swi 0x99 ; mov pc,lr   (handled in python)
u.mem_write(DRV,struct.pack('<IIIIII',0xEF000099,0xE1A0F00E,0,0,0,0)); 
u.mem_write(DRV+0x100,struct.pack('<II',0xEF000099,0xE1A0F00E))
R=[getattr(sys.modules[__name__],f'UC_ARM_REG_R{i}') for i in range(13)]
W=lambda a:struct.unpack('<I',u.mem_read(a,4))[0]
def cstr(a):
    b=b''
    while u.mem_read(a,1)!=b'\0' and u.mem_read(a,1)[0]>=32:b+=bytes(u.mem_read(a,1));a+=1
    return b.decode('latin1')
state=dict(task=0x1111,log=[],nexth=100,onopen=None,vars={},gbpb=None,out='',ngb=0)
def drv(r):
    n=r[0]; 
    if n==0:
        if state['onopen']: f=state['onopen'];state['onopen']=None;f()
        h=state['nexth'];state['nexth']+=1; state['log'].append(('open',h)); r[0]=h;r[1]=r[2]=0
    elif n==1: state['log'].append(('close',r[1]))
    elif n==13: r[0]=0;r[2]=r[3]
    elif n==12:
        state['log'].append((n,r[1])); r[0]=0
        if state.get('onwait'): f=state['onwait'];state['onwait']=None;f()
    else:
        state['log'].append((n,r[1])); r[0]=0
insn=[0]
class Stop(Exception):pass
def onint(uc,intno,_):
    pc=u.reg_read(UC_ARM_REG_PC); num=W(pc-4)&0xffffff
    r=[u.reg_read(x) for x in R]
    err=0
    if num==0x99: 
        # nested calls: save everything
        ctxs=u.context_save(); drv(r); u.context_restore(ctxs)
    elif num==0x20071:
        s=r[12]&~0x20000
        if s==0x400F2: r[0]=state['task']
        elif s==0x23:
            v=state['vars'].get(cstr(r[0]))
            if v is None: err=1
            else: u.mem_write(r[1],v.encode()); r[2]=len(v)
        elif s==0x0C:
            state['ngb']+=1
            if state['ngb']>1000: state['hang']=1; u.emu_stop(); return
            r[3],r[4]=state['gbpb'](r[4])
        elif s==0x42: state['clock']=state.get('clock',5000)+100; r[0]=state['clock']
        elif s==0x02: state['out']+=cstr(r[0])
        elif s==0x03: state['out']+='\n'
        elif s in(0xD4,0xD8): 
            t=('%08X'%r[0]) if s==0xD4 else str(r[0]); u.mem_write(r[1],t.encode()+b'\0'); r[0]=r[1]
        if err: 
            u.mem_write(RMA,struct.pack('<I',0x124)+b'nf\0'); r[0]=RMA
    else: raise Exception(hex(num))
    for x,v in zip(R[:12],r):u.reg_write(x,v&0xffffffff)
    c=u.reg_read(UC_ARM_REG_CPSR); u.reg_write(UC_ARM_REG_CPSR,(c&~0x10000000)|(0x10000000 if err else 0))
u.hook_add(UC_HOOK_INTR,onint)
def cnt(uc,a,s,_): insn[0]+=1
u.hook_add(UC_HOOK_CODE,cnt)
depth=[0]
def call(off,**k):
    sp=STK+0x1f000-depth[0]*0x4000; depth[0]+=1
    for i in range(13):u.reg_write(R[i],k.get(f'r{i}',0))
    u.reg_write(UC_ARM_REG_SP,sp);u.reg_write(UC_ARM_REG_LR,RET); insn[0]=0
    u.emu_start(MOD+off,RET); depth[0]-=1
    v=u.reg_read(UC_ARM_REG_CPSR)>>28&1; r=[u.reg_read(x) for x in R]
    return ('ERR',cstr(r[0]+4)) if v else r[:4]
H=struct.unpack('<13I',img[:52])
def swi(n,*a): return call(H[8],r11=n,r12=0x1234,**{f'r{i}':x&0xffffffff for i,x in enumerate(a)})
def init(): return call(H[1],r12=0x1234)
def service(task,r0=0): return call(H[3],r0=r0,r1=0x53,r2=task)
def name(s): u.mem_write(DATA+0x100,s+b'\0'); return DATA+0x100
def reg(e=DRV,r12=1,fl=0xfef,nm=b'Fake'): return swi(1,0,e,r12,name(nm),fl,0x5555,0)
def unreg(e=DRV,r12=1): return swi(1,1,e,r12)
def final(): return call(H[2],r12=0x1234)
S=state; fails=0
def check(ok,what,*got):
    global fails
    print(('ok    ' if ok else 'FAIL  ')+what,*(got if not ok else ()))
    fails+=not ok
bad=('ERR','Not a RISC3D context')
BASE=dict(task=0x1111)
def fresh(): S['vars']={}; S['log'].clear(); S['task']=0x1111; init(); return reg()
fresh(); S['task']=0xA; a=swi(2,0)[0]; unreg(); reg(); S['task']=0xB; b=swi(2,0)[0]
check(a!=b and 0<a<1<<31 and 0<b<1<<31,'a new number after the driver is reloaded',a,b)
S['log'].clear(); check(swi(10,a,DATA)==bad and swi(3,a)==bad and not S['log'],'the old number is refused, the driver not called')
check(swi(10,b,DATA)[0]==0,'the new one works'); check(swi(3,b)[0:1]==[b] and swi(3,b)==bad,'closed once, then refused')
fresh(); a=swi(2,0)[0]; init(); reg(); b=swi(2,0)[0]; check(a!=b and swi(10,a,DATA)==bad,'the same with RISC3D itself restarted',a,b)
fresh(); nums=set(); x=[]
for i in range(400):
    x.append(swi(2,0)[0]); nums.add(x[-1])
    if len(x)==32: 
        for c in x: swi(3,c)
        x=[]
check(len(nums)==400,'400 opens, 400 numbers')
fresh(); S['log'].clear(); res=[]; S['onopen']=lambda: res.append(swi(2,0)[0]); o=swi(2,0)[0]
check(res[0]!=o and swi(0)[2]==2,'an open inside an open gets its own slot'); swi(3,o); check(swi(10,res[0],DATA)[0]==0,'closing one leaves the other')
fresh(); S['onopen']=lambda: unreg(); e=swi(2,0); check(e[0]=='ERR' and swi(0)[2]==0,'the driver going during an open: an error, no context',e)
fresh(); S['task']=0; c=swi(2,0)[0]; S['task']=0xC; swi(10,c,DATA); service(0xC,1); n1=swi(0)[2]; service(0xC); check(n1==1 and swi(0)[2]==0,'opened before Wimp_Initialise: goes with its task')
fresh(); S['task']=0; n=0
while swi(2,0)[0]!='ERR': n+=1
check(n==32,'32 contexts',n)
init(); [reg() for _ in range(6)]; check(swi(0)[1]==1,'the same driver registered again is one driver')
init(); reg(DRV,1,nm=b'Old'); reg(DRV,2,nm=b'Mid'); unreg(DRV,1); reg(DRV,3,nm=b'Newest'); check(cstr(swi(0)[3])=='Newest','the last registered is given')
unreg(DRV,3); check(cstr(swi(0)[3])=='Mid','and when it goes, the one before')
init(); S['vars']={'RISC3D$Drivers':'X.GPU'}; S['gbpb']=lambda nx:(0,nx); S['ngb']=0; S['hang']=0
try: swi(0)
except UcError: pass
check(not S['hang'],'a folder scan that gets no further ends'); depth[0]=0
init(); S['gbpb']=lambda nx:(0,nx+1 if nx<3 else 0xffffffff); S['ngb']=0; swi(0); check(S['ngb']==4,'empty answers that do move on are followed',S['ngb'])
fresh(); c=swi(2,0)[0]; r=[]; S['onwait']=lambda: r.append(final()); w=swi(13,c,5,0)
check(r[0][0]=='ERR' and w[0]==0,'RISC3D stays while a program waits',r); check(final()[0]!='ERR' and ('close',S['nexth']-1) in S['log'],'and goes after, closing its contexts')
fresh(); c=swi(2,0)[0]; S['task']=0x1111; S['onwait']=lambda: service(0x1111); swi(13,c,5,0); check(final()[0]!='ERR','a program that ends while waiting does not hold it')
fresh(); c=swi(2,0)[0]; S['out']=''; call(struct.unpack('<I',img[H[6]+8:H[6]+12])[0]); check('Context 1: Fake, task &00001111' in S['out'],'*RISC3D lists it',S['out'])
fresh(); c=swi(2,0)[0]; t={}
for nm,args in(('Present',(10,c,DATA)),('Wait',(13,c,5,0)),('Sync',(4,c,0)),('CPURead',(16,c,DATA,64)),('Convert',(17,c,DATA))):
    swi(*args); t[nm]=insn[0]
print('      instructions a call:',t); check(max(t.values())<200,'no call of a frame costs 200 instructions')
print('moduletest: %d failed'%fails if fails else 'moduletest: all passed'); sys.exit(fails>0)
