#!/usr/bin/env python3
"""l3darea.py MODULE: runs the built Linux3D module in an ARM emulator
(Unicorn) against a model of RISC OS on Linux's dynamic areas, as its ROM's
source has them (Kernel c/LinuxC and s/ChangeDyn, 5.31-50), and a made-up
rol-3d. Checks that a context's memory is a dynamic area backed by rol-3d's
file, that MWC's worker process could find it (an open file numbered 1024 or
more, and a change in the ring), and that closing never truncates rol-3d's
file, miscounts free memory or leaves anything open.
Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE)."""
import struct,sys
from unicorn import *
from unicorn.arm_const import *
MOD=0x100000; STK=0x300000; DATA=0x500000; RET=0x600000; RMA=0x700000
img=open(sys.argv[1],'rb').read()
R=[getattr(sys.modules[__name__],f'UC_ARM_REG_R{i}') for i in range(13)]
BYTES=4096+(4<<20)+(32<<20)
class File:
    n=0
    def __init__(s,name,size): s.name=name; s.size=size; File.n+=1; s.id=File.n; s.truncs=[]
class M:
    """the machine: open files, areas, mappings, the free pool"""
    def __init__(s,rom='new',alter=True,clamp=None):
        s.fds={0:None,1:None,2:None}; s.areas={}; s.maps={}; s.pool=100000; s.ring=[]; s.rom=rom; s.alter=alter
        s.clamp=clamp; s.next=300; s.at=0x47000000; s.renderers=[]; s.reg=0; s.out=''; s.mmapfail=0; s.servercount=0
    def newfd(s,f,low=3):
        n=low
        while n in s.fds: n+=1
        s.fds[n]=f; return n
    def linux(s,u,nr,a,b,c,d,e):
        if nr==33: return 0
        if nr==281: return s.newfd('sock')
        if nr==283: s.fds[a]=['conn',bytes(u.mem_read(b,c))]; return 0
        if nr==297:             # recvmsg: rol-3d's "OK bytes pid" and its memory
            f=File('risc3d',BYTES); s.renderers.append((a,f)); s.servercount+=1
            mh=struct.unpack('<7I',u.mem_read(b,28)); base,ln=struct.unpack('<2I',u.mem_read(mh[2],8))
            t=b'OK %d %d'%(BYTES,4000+s.servercount)+b'\0'; u.mem_write(base,t)
            u.mem_write(mh[4],struct.pack('<IiiI',16,1,1,s.newfd(f))); return len(t)
        if nr==221: assert b==1030,b; return s.newfd(s.fds[a],c)
        if nr==6: 
            if a not in s.fds: return -9
            f=s.fds.pop(a)
            if isinstance(f,list): s.renderers=[r for r in s.renderers if r[0]!=a] if 0 else s.renderers
            return 0
        if nr==192:
            if s.mmapfail: return -12
            f=s.fds[e]; at=0xF5000000+len(s.maps)*0x2800000; s.maps[at]=(b,f,'linux'); return at
        if nr==91: del s.maps[a]; return 0
        raise Exception('linux %d'%nr)
    def da(s,r):
        """returns an error or None"""
        if r[0]==0:
            assert r[1]==0xffffffff and r[2]==0 and r[3]==0xffffffff
            mx=min(r[5],s.clamp or 1<<30); n=s.next; s.next+=1
            f=File('own',0); fd=s.newfd(f,1024) if s.rom=='new' else -1
            s.areas[n]=dict(base=s.at,max=mx,size=0,file=fd,flags=r[4],name=r['name'])
            if fd>=0: s.maps[s.at]=(mx,f,'area')
            r[1]=n; r[3]=s.at; r[5]=mx; s.at+=mx+0x100000; return
        if r[1] not in s.areas: return 'no area'
        a=s.areas[r[1]]
        if r[0]==29:
            if not s.alter: return 'Bad reason'
            old=a['file']; fd=r[2] if r[2]<1<<31 else -1
            if fd>=0:
                f=s.fds[fd]; a['size']=f.size
                if s.mmapfail!=2: s.maps[a['base']]=(a['max'],f,'area'); a['file']=fd; s.ring.append((a['base'],a['base']+a['max'],8))
            r[3]=old&0xffffffff; return
        if r[0]==1:
            if a['size']:           # OS_ChangeDynamicArea to nothing
                if a['file']>=0: f=s.fds[a['file']]; f.size=0; f.truncs.append(1)
                s.pool+=a['size']>>12
            s.maps.pop(a['base'],None)
            if a['file']>=0: s.fds.pop(a['file'])
            del s.areas[r[1]]; return
        raise Exception(r[0])
class Emu:
    def __init__(s,m):
        s.m=m; u=s.u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
        for a,z in((MOD,0x20000),(STK,0x20000),(DATA,0x10000),(RET,0x1000),(RMA,0x10000)):u.mem_map(a,z)
        u.mem_write(MOD,img); u.hook_add(UC_HOOK_INTR,s.swi); s.entry=0
    def cstr(s,a):
        b=b''
        while (c:=s.u.mem_read(a,1)[0])>=32: b+=bytes([c]); a+=1
        return b.decode('latin1')
    def swi(s,u,i,_):
        r=[u.reg_read(x) for x in R]; pc=u.reg_read(UC_ARM_REG_PC); num=struct.unpack('<I',u.mem_read(pc-4,4))[0]&0xffffff
        assert num==0x20071,hex(num); n=r[12]&~0x20000; err=None
        if n==0x39: r[0]=0x59EC0
        elif n==0x59EC0: r[0]=s.m.linux(u,r[7],r[0],r[1],r[2],r[3],r[4])&0xffffffff
        elif n==0x66:
            d=dict(enumerate(r)); d['name']=s.cstr(r[8]) if r[0]==0 else ''; err=s.m.da(d); r[:10]=[d[k] for k in range(10)]
        elif n==0x5AF81:
            if r[0]==0: s.entry=r[1]
        elif n==0x400F2: r[0]=0x1234
        elif n==0x02: s.m.out+=s.cstr(r[0])
        elif n==0x03: s.m.out+='\n'
        elif n in(0xD4,0xD8,0xD5,0xDC): t=('%08X'%r[0] if n==0xD4 else str(r[0])).encode(); u.mem_write(r[1],t+b'\0'); r[0]=r[1]
        elif n==0: s.m.out+=chr(r[0])
        else: raise Exception(hex(n))
        if err: u.mem_write(RMA,struct.pack('<I',1)+err.encode()+b'\0'); r[0]=RMA
        for x,v in zip(R[:12],r): u.reg_write(x,v&0xffffffff)
        c=u.reg_read(UC_ARM_REG_CPSR)&~(1<<28); u.reg_write(UC_ARM_REG_CPSR,c|(1<<28 if err else 0))
    def call(s,at,*a,r12=0x1234):
        for i in range(13): s.u.reg_write(R[i],0xdead0000+i)
        for i,v in enumerate(a): s.u.reg_write(R[i],v)
        s.u.reg_write(R[12],r12); s.u.reg_write(UC_ARM_REG_SP,STK+0x1f000); s.u.reg_write(UC_ARM_REG_LR,RET); s.u.emu_start(at,RET)
        r=[s.u.reg_read(x) for x in R[:4]]
        return ('ERR',s.cstr(r[0]+4)) if s.u.reg_read(UC_ARM_REG_CPSR)>>28&1 else r
H=struct.unpack('<13I',img[:52]); fails=0
def check(ok,what,*got):
    global fails; print(('ok    ' if ok else 'FAIL  ')+what,*(got if not ok else ())); fails+=not ok
def start(**k):
    m=M(**k); e=Emu(m); r=e.call(MOD+H[1]); assert r[0]!='ERR',r; return m,e
def quiet(m,why): check(not m.areas and not m.maps and sorted(m.fds)==[0,1,2],why+': nothing left open or mapped',m.areas,m.maps,m.fds)

m,e=start(); p0=m.pool; o=e.call(e.entry,0,0,0); f=m.renderers[0][1]
check(o[0]==1 and o[2]==BYTES,'a context opens',o)
a=list(m.areas.values())
check(len(a)==1 and a[0]['base']==o[1] and a[0]['name']=='Linux3D context 1' and a[0]['flags']&0x7f==0,'its memory is a dynamic area any mode can use',a)
check(m.maps[o[1]][1] is f,"backed by rol-3d's file")
held=[n for n,x in m.fds.items() if x is f]; check(len(held)==1 and held[0]>=1024,'which stays open, once, above 1024',held)
check(m.ring and m.ring[-1]==(o[1],o[1]+BYTES,8),"and RISC OS's map change ring says so",m.ring)
m.out=''; e.call(MOD+struct.unpack('<I',img[H[6]+8:H[6]+12])[0]); check('Context 1: memory at &%08X'%o[1] in m.out and 'worker' not in m.out,'*Linux3D',m.out)
o2=e.call(e.entry,0,1,1); f2=m.renderers[1][1]; check(o2[0]==2 and o2[1]!=o[1] and m.fds and any(isinstance(x,list) and x[1].endswith(b'rol-3d-4001') for x in m.fds.values()),'a second shares its objects',o2)
e.call(e.entry,1,1); check(f.size==BYTES and not f.truncs,"closing doesn't cut rol-3d's file",f.size)
check(m.maps[o2[1]][1] is f2 and len(m.areas)==1,'the other context is untouched')
check(m.ring[-1][0]==o[1],'the change is in the ring')
e.call(e.entry,1,2); quiet(m,'both closed'); check(m.pool==p0,"RISC OS's free memory is as it was",m.pool,p0)
for i in range(3000):
    r=e.call(e.entry,0,0,0); assert r[0]==1,r; e.call(e.entry,1,1)
quiet(m,'3000 more'); check(m.pool==p0 and all(not x[1].truncs for x in m.renderers),'free memory and files right after them')
for i in range(32): assert e.call(e.entry,0,0,0)[0]==i+1
check(sorted(x['name'] for x in m.areas.values())[-1]=='Linux3D context 9' and any(x['name']=='Linux3D context 32' for x in m.areas.values()) and e.call(e.entry,0,0,0)[0]=='ERR','32 contexts, named, and no more')
e.call(MOD+H[2]); quiet(m,'the module removed'); check(m.pool==p0,'free memory right',m.pool)
for k,why in((dict(rom='old'),"a ROM whose areas have no files"),(dict(alter=False),'a ROM without reason 29'),(dict(clamp=1<<20),'areas limited to 1 MB')):
    m,e=start(**k); p0=m.pool; o=e.call(e.entry,0,0,0); f=m.renderers[0][1]
    check(o[0]==1 and m.maps[o[1]][1] is f and not m.areas and [n for n,x in m.fds.items() if x is f][0]>=1024,why+': mapped as before, the file kept open',o,m.areas)
    e.call(e.entry,1,1); quiet(m,why); check(m.pool==p0 and not f.truncs,why+': counts right')
m,e=start(alter=False); m.mmapfail=1; o=e.call(e.entry,0,0,0); check(o[0]=='ERR','no memory at all: an error',o); quiet(m,'and then')
print('l3darea: %d failed'%fails if fails else 'l3darea: all passed'); sys.exit(fails>0)
