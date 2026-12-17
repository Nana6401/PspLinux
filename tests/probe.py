from unicorn import *
from unicorn.mips_const import *
import struct
from pathlib import Path
b=Path('busybox').read_bytes()
v,e,a,z,end,stack,r,n,flags,t=struct.unpack_from('>10I',b,4)
def run(argv,base):
 code=bytearray(b[:z])
 for off in struct.unpack_from('>%dI'%n,b,r):
  x=struct.unpack_from('>I',code,64+off)[0]
  assert x and x<end-64
  struct.pack_into('<I',code,64+off,base+64+x)
 m=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
 m.mem_map(base,0x200000)
 m.mem_write(base,bytes(code))
 sp=base+0xab000; addr=sp+256
 words=[len(argv)]
 for s in argv:
  m.mem_write(addr,s.encode()+b'\0');words.append(addr);addr+=len(s)+1
 words.append(0)
 for env in [b'PATH=/bin:/sbin',b'HOME=/root',b'PS1=psp # ',b'TERM=dumb']:
  m.mem_write(addr,env+bytes(1));words.append(addr);addr+=len(env)+1
 words += [0,0,0]
 cmd=bytearray(b'/bin/echo hello\n')
 m.mem_write(sp,struct.pack('<%dI'%len(words),*words))
 m.reg_write(UC_MIPS_REG_SP,sp)
 log=[];out=bytearray(); heap=[base+0xc0000]
 def trap(u,no,_):
  v0=u.reg_read(UC_MIPS_REG_V0)
  x,y,k=[u.reg_read(q) for q in (UC_MIPS_REG_A0,UC_MIPS_REG_A1,UC_MIPS_REG_A2)]
  log.append(v0)
  if no!=17:raise ValueError((no,hex(u.reg_read(UC_MIPS_REG_PC))))
  ret=-38
  if v0==4054: ret=0
  if v0 in (4001,4246):
   u.emu_stop();assert x==0,(x,out,log[-20:]);return
  if v0==4003:
   assert x==0
   if not cmd: u.emu_stop();return
   ret=min(k,len(cmd));u.mem_write(y,bytes(cmd[:ret]));del cmd[:ret]
  if v0==4004:out.extend(u.mem_read(y,k));ret=k
  if v0==4045:ret=x or base+end
  if v0 in (4020,4024,4047,4049,4050,4067,4195,4194):ret=0
  if v0==4203:u.mem_write(x,b'/\0');ret=2
  if v0==4090:
   ret=heap[0];heap[0]+=(y+4095)&~4095
  if v0==4002:ret=0 # simulate the vfork child only
  if v0==4011:
   path=bytes(u.mem_read(x,80)).split(b'\0')[0]
   print("exec",path)
   if path==b'/bin/echo':
    arg=struct.unpack('<I',u.mem_read(y+4,4))[0]
    out.extend(bytes(u.mem_read(arg,64)).split(b'\0')[0]);u.emu_stop();return
   ret=-2
  if v0==4122:
   u.mem_write(x,b''.join(f.ljust(65,b'\0') for f in (b'Linux',b'psp',b'7.3.5-test',b'sim',b'mips',b'')));ret=0
  u.reg_write(UC_MIPS_REG_A3,int(ret<0));u.reg_write(UC_MIPS_REG_V0,abs(ret))
 m.hook_add(UC_HOOK_INTR,trap)
 def check(u,pc,size,_):
  op=struct.unpack('<I',u.mem_read(pc,4))[0]
  if op>>26 in (17,49,53,57,61):raise AssertionError(('FP',hex(pc-base),hex(op)))
 m.hook_add(UC_HOOK_CODE,check)
 try:m.emu_start(base+e,0,count=2000000)
 finally:print(argv,hex(m.reg_read(UC_MIPS_REG_PC)),log[:28],bytes(out[:160]))
 assert log[-1] in (4001,4246,4011,4003)
 return bytes(out)
assert b'hello' in run(['/bin/msh','-i'],0x08c00000)
assert run(['echo','hello'],0x09000000)==b'hello\n'
