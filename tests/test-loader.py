from unicorn import *
from unicorn.mips_const import *
from pathlib import Path
from struct import unpack_from
m=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
m.mem_map(0x8000000,0x2000000)
m.mem_map(0x4000000,0x90000)
src=0x9000000
code=bytearray(Path("enter.bin").read_bytes())
# Skip CP0/cache instructions only. Generic MIPS lacks PSP hardware.
for i in range(0,len(code),4):
 if unpack_from("<I",code,i)[0]>>26 in (16,47):code[i:i+4]=bytes(4)
data=Path("street.bin").read_bytes()
m.mem_write(src,data)
m.mem_write(0x8800000,bytes(code))
m.reg_write(UC_MIPS_REG_A0,src)
m.reg_write(UC_MIPS_REG_A1,len(data))
m.reg_write(UC_MIPS_REG_A2,0x50535084)
m.emu_start(0x8800000,0x88000000,count=5000000)
assert m.reg_read(UC_MIPS_REG_PC)==0x88000000
assert m.mem_read(0x8000000,len(data))==data
assert m.mem_read(0x4000000,1920)==b"\x00\xff\x00\x00"*480
assert [m.reg_read(x) for x in (UC_MIPS_REG_A0,UC_MIPS_REG_A1,UC_MIPS_REG_A2)]==[0,0,0x50535084]
target=0x80000000|((unpack_from("<I",data)[0]&0x3ffffff)<<2)
m.ctl_flush_tb()
m.emu_start(0x88000000,target,count=3)
print(hex(m.reg_read(UC_MIPS_REG_PC)),m.mem_read(0x8000000,8).hex())
assert m.reg_read(UC_MIPS_REG_PC)==target
print("PASS: copy, marker, arguments, entry branch")
