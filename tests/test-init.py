from unicorn import *
from unicorn.mips_const import *
from pathlib import Path
import struct
raw=Path('init.raw').read_bytes()
assert raw in Path('street.cpio').read_bytes()
for case in ['exec','execfail','exit','signal','forkfail']:
 m=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
 b=0x09900000
 m.mem_map(b,65536)
 m.mem_write(b+64,raw)
 m.reg_write(UC_MIPS_REG_SP,b+61440)
 out=bytearray()
 def trap(u,no,_):
  assert no==17
  n,a,c,d=[u.reg_read(q) for q in (UC_MIPS_REG_V0,UC_MIPS_REG_A0,UC_MIPS_REG_A1,UC_MIPS_REG_A2)]
  val=err=0
  if n==4005: val=3
  elif n==4063: val=c
  elif n==4004: out.extend(u.mem_read(c,d));val=d
  elif n==4002:
   if case=='forkfail': val,err=12,1
   elif case in ('exit','signal'): val=2
  elif n==4114:
   assert a==2
   val=2
   u.mem_write(c,struct.pack('<I',11 if case=='signal' else 0))
  elif n==4011:
   assert u.mem_read(a,9)==b'/bin/msh\0'
   p,q,r=struct.unpack('<III',u.mem_read(c,12))
   assert p==a and not r and u.mem_read(q,3)==b'-i\0'
   if case=='exec': u.emu_stop()
   else: val,err=2,1
  elif n==4001:
   assert case=='execfail' and a==2
   u.emu_stop()
  elif n==4029: u.emu_stop()
  else: raise AssertionError(n)
  u.reg_write(UC_MIPS_REG_V0,val)
  u.reg_write(UC_MIPS_REG_A3,err)
 m.hook_add(UC_HOOK_INTR,trap)
 m.emu_start(b+64,b+65536,count=5000)
 assert b'D9 PID 1' in out
 assert {'signal':b'0000000B','forkfail':b'EEEE000C','exit':b'00000000'}.get(case,b'') in out
 print('PASS synthetic PID 1',case)
