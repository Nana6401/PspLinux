"""Run from the kernel build root after generating street.bin. Requires Unicorn 2."""
import pathlib, subprocess, struct
from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN
from unicorn.mips_const import UC_MIPS_REG_PC, UC_MIPS_REG_SP, UC_MIPS_REG_GP
symbols = {}
for line in subprocess.check_output(['psp-nm', 'vmlinux'], text=True).splitlines():
    parts = line.split()
    if len(parts) == 3:
        symbols[parts[2]] = int(parts[0], 16)
for name in ('cpu_probe','arch_init_irq','plat_time_init','plat_irq_dispatch',
             'r4k_clockevent_init','init_r4k_clocksource','prom_putchar','start_kernel'):
    assert name in symbols, name
assert not subprocess.check_output(['psp-nm','-u','vmlinux']).strip()
base = 0x88000000
assert symbols['__kernel_entry'] == base
assert symbols['_end'] < base + (32 << 20)
raw = bytearray(pathlib.Path('street.bin').read_bytes())
entry = symbols['kernel_entry']
assert 0 <= entry-base < len(raw)
assert struct.unpack_from('<I',raw)[0] == 0x08000000 | ((entry >> 2) & 0x03ffffff)
# Skip only the CP0 Status access pair, in this private in-memory test copy.
# PSP exception state and interrupt masking cannot be tested with generic MIPS.
skipped = []
for off in range(entry-base,entry-base+100,4):
    ins = struct.unpack_from('<I',raw,off)[0]
    if ins >> 26 == 16:
        assert (ins >> 11) & 31 == 12
        skipped.append(off)
        raw[off:off+4] = bytes(4)
assert len(skipped)==2
cpu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
cpu.mem_map(0x08000000,32<<20)
cpu.mem_map(0x04000000,0x88000)
cpu.mem_write(0x08000000,bytes(raw))
lo, hi = symbols['__bss_start'],symbols['__bss_stop']
cpu.mem_write(lo&0x1fffffff,bytes([0xa5])*(hi-lo))
cpu.emu_start(base,symbols['start_kernel'],count=10000000)
assert cpu.reg_read(UC_MIPS_REG_PC) == symbols['start_kernel']
for row in range(8): assert cpu.mem_read(0x4084000+2048*row,108)==bytes([255])*108
gp = cpu.reg_read(UC_MIPS_REG_GP)
sp = cpu.reg_read(UC_MIPS_REG_SP)
assert gp==symbols['init_thread_union'] and gp < sp < gp+8192
assert struct.unpack('<I',cpu.mem_read(symbols['kernelsp']&0x1fffffff,4))[0]==sp+16
assert cpu.mem_read((hi-4)&0x1fffffff,4)==bytes(4)
print(f"PASS: raw entry {base:#x} -> kernel_entry {entry:#x} -> start_kernel {symbols['start_kernel']:#x}")
print(f"Stack {sp:#x}, initial thread {gp:#x}, BSS span {hi-lo} bytes")
print('Stopped before executing start_kernel. Two CP0 Status instructions omitted in simulation.')

# Isolate the board-specific CPU probe. Replace the PRId read with a sentinel.
from unicorn.mips_const import UC_MIPS_REG_RA, UC_MIPS_REG_A0
def read(addr, n):
    return bytes(cpu.mem_read(addr & 0x1fffffff, n))
def word(addr):
    return struct.unpack('<I',read(addr,4))[0]
def call(name):
    ret=base+0x1f00000
    cpu.reg_write(UC_MIPS_REG_RA,ret)
    cpu.emu_start(symbols[name],ret,count=2000000)
    assert cpu.reg_read(UC_MIPS_REG_PC)==ret, name
from unicorn.mips_const import UC_MIPS_REG_A2,UC_MIPS_REG_V0
for id in [0,1,2,3,4,132,6,8,10]:
 tag=0x50535000|id
 cpu.reg_write(UC_MIPS_REG_A2,tag)
 cpu.emu_start(base,symbols['start_kernel'],count=10000000)
 assert cpu.reg_read(UC_MIPS_REG_PC)==symbols['start_kernel']
 assert word(symbols['fw_arg2'])==tag
 call('get_system_type')
 name=read(cpu.reg_read(UC_MIPS_REG_V0),40).split(bytes(1))[0]
 assert ('(%02dg)'%((id&127)+1)).encode() in name
 print('PASS: kernel profile',hex(tag),name.decode())
pc=symbols['cpu_probe']
matches=[]
for a in range(pc,pc+0x80,4):
    ins=word(a)
    if ins & 0xffe0ffff == 0x40007800:
        matches.append(a)
        cpu.mem_write(a&0x1fffffff, struct.pack('<I',0x34001234|(ins&0x1f0000)))
assert len(matches)==1
call('cpu_probe')
# Execute the actual trap_init path in the test CPU, stopping before
# the allocator first. Then stub allocation and hardware-only setup.
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_V0
steps=[]
def record(cpu,pc,size,user):
 steps.append(cpu.reg_read(UC_MIPS_REG_A0))
cpu.hook_add(UC_HOOK_CODE,record,begin=symbols['street_diag'],end=symbols['street_diag'])
assert word(symbols['cpu_data']+48)==72
ret=base+0x1f00000
cpu.reg_write(UC_MIPS_REG_RA,ret)
alloc=symbols['memblock_phys_alloc_range']
cpu.emu_start(symbols['trap_init'],alloc,count=600000)
assert cpu.reg_read(UC_MIPS_REG_PC)==alloc and steps==[1,2],steps
assert word(symbols['cpu_wait'])==0
print('PASS: Allegrex trap_init through check_wait to allocation',steps)
cpu.reg_write(UC_MIPS_REG_V0,0x09800000)
for fn in ['configure_status','configure_hwrena','configure_exception_vector']:
 cpu.mem_write(symbols[fn]&0x1fffffff,struct.pack('<II',0x03e00008,0))
for addr in range(symbols['trap_init'],symbols['trap_init']+0x500,4):
 if word(addr)&0xffe0ffff==0x4080c800:
  cpu.mem_write(addr&0x1fffffff,bytes(4))
  break
else: raise AssertionError
cpu.ctl_flush_tb()
cpu.emu_start(cpu.reg_read(UC_MIPS_REG_RA),symbols['register_cu2_notifier'],count=2000000)
assert steps==list(range(1,10)),steps
assert all(word(symbols['exception_handlers']+4*n) for n in range(32))
print('PASS: nine trap markers with synthetic allocation and CP0 setup omitted')
assert read(word(symbols['__cpu_name']),14)==b'Sony Allegrex\0'
assert struct.pack('<I',0x1234) in read(symbols['cpu_data'],128)
desc=struct.pack('<IHBBB',8192,128,2,64,13)
assert read(symbols['cpu_data'],160).count(desc)==2
print('PASS: isolated CPU probe with synthetic PRId, Allegrex name and two 16 KiB cache descriptors')
cpu.reg_write(UC_MIPS_REG_A0,ord('A'))
call('prom_putchar')
assert bytes.fromhex('ffffff00') in read(0xa4000000,8*512*4)
print('PASS: isolated framebuffer glyph in simulated VRAM')
from unicorn.mips_const import UC_MIPS_REG_A1
a,b=0x89000000,0x89002000
pattern=bytes(range(256))*16
cpu.mem_write(a&0x1fffffff,b'!'+pattern[1:])
cpu.mem_write(b&0x1fffffff,pattern)
cpu.reg_write(UC_MIPS_REG_A0,a)
cpu.reg_write(UC_MIPS_REG_A1,b)
call('clear_page')
assert read(a,4096)==bytes(4096)
cpu.reg_write(UC_MIPS_REG_A0,a)
cpu.reg_write(UC_MIPS_REG_A1,b)
call('copy_page')
assert read(a,4096)==pattern and read(b,4096)==pattern
print('PASS: clear_page and copy_page on a patterned 4 KiB page')
archive=pathlib.Path('street.cpio').read_bytes()
off=symbols['__initramfs_start']-base
assert raw[off:off+len(archive)]==archive
for s in ('street_tty_init','load_flat_binary','sys_fork','poll_buttons'):
    assert s in symbols,s
print('PASS: linked initramfs contents, tty, input and bFLT symbols')
from unicorn.mips_const import UC_MIPS_REG_A2
cpu.reg_write(UC_MIPS_REG_A0,7)
cpu.reg_write(UC_MIPS_REG_A1,0x89990000)
cpu.reg_write(UC_MIPS_REG_A2,symbols['street_vector'])
call('street_diag')
line=read(0x04000000+248*2048,16*2048)
assert b'\xff\xff\xff\x00' in line and b'\x00\x00\x88\x00' in line
v=symbols['street_vector']
assert v%256==0 and v<symbols['__init_begin']
assert word(v)==0x401b6800
print('PASS: diagnostic display and permanent aligned vector')
for code in range(32):
 target=base+0x1f00000+code*4
 cpu.mem_write((symbols['exception_handlers']&0x1fffffff)+code*4,struct.pack('<I',target))
 cpu.mem_write(v&0x1fffffff,struct.pack('<I',0x341b8000|(code<<2)))
 cpu.ctl_flush_tb()
 cpu.emu_start(v,target,count=12)
 assert cpu.reg_read(UC_MIPS_REG_PC)==target
print('PASS: 32 synthetic Cause values routed through the linked vector')
