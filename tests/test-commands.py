from unicorn import *
from unicorn.mips_const import *
from pathlib import Path
import struct
arc=Path('street.cpio').read_bytes()
def run(cmd,fault=0,errno=5):
 code=Path(cmd+'.raw').read_bytes()
 assert code in arc and (b'bin/'+cmd.encode()+bytes(1)) in arc
 m=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
 b=0x09400000
 m.mem_map(b,65536)
 m.mem_write(b+64,code)
 m.reg_write(UC_MIPS_REG_SP,b+61440)
 calls=[]
 def string(x):return bytes(m.mem_read(x,32)).split(bytes(1))[0]
 def trap(u,no,_):
  assert no==17
  n,a,c,d,e=[u.reg_read(q) for q in (UC_MIPS_REG_V0,UC_MIPS_REG_A0,UC_MIPS_REG_A1,UC_MIPS_REG_A2,UC_MIPS_REG_A3)]
  if n!=4004:calls.append(n)
  if n in [4039,4040,4005,4052]:assert string(a)==b'/save'
  if n==4021:
   assert (string(a),string(c),string(d),e)==(b'/dev/savevol',b'/save',b'vfat',1054)
   assert u.mem_read(u.reg_read(UC_MIPS_REG_SP)+16,4)==bytes(4)
  if n in [4342,4006]:assert a==3
  if n==4052:assert c==0
  if n==4088:
   assert (a,c,d,e)==(0xfee1dead,672274793,0x4321fedc,0)
   if not fault or (fault==4005 and errno==2):u.emu_stop()
  if n==4001:
   assert a==int(bool(fault))
   u.emu_stop()
  u.reg_write(UC_MIPS_REG_V0,errno if fault==n else (3 if n==4005 else 0))
  u.reg_write(UC_MIPS_REG_A3,int(n==fault))
 m.hook_add(UC_HOOK_INTR,trap)
 m.emu_start(b+64,b+65536,count=500)
 return calls
assert run('saveon')==[4039,4021,4001]
assert run('saveon',4021)==[4039,4021,4040,4001]
assert run('saveon',4039)==[4039,4001]
off=[4005,4342,4006,4052,4040]
assert run('saveoff')==off+[4001]
assert run('poweroff')==off+[4036,4088]
assert run('poweroff',4005,2)==[4005,4036,4088]
for n in off+[4036]:
 c=run('poweroff',n,16 if n==4052 else 5)
 assert c[-1]==4001 and 4088 not in c
print('PASS: native save commands, mount cleanup, syncfs, busy unmount, shutdown order, no save, error stops')
