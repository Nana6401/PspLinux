from pathlib import Path
import struct,hashlib
b=Path('busybox.orig').read_bytes()
assert hashlib.sha256(b).hexdigest()=='519cf0caf09eb7a2024daec65386b15f8c08ba74441f76f2b48d3f57d9d32275'
v,e,a,z,end,stack,r,n,flags,t=struct.unpack_from('>10I',b,4)
assert v==4 and flags==2 and z==r
# Prepend 32 bytes to text, preserving alignment and making the old
# 0x400000 base a nonzero offset for generic FLAT relocations.
bias=0x400000
pad=32
out=bytearray(b[:64]+bytes(pad)+b[64:z])
locs=[x-bias for x in struct.unpack_from('>%dI'%n,b,r)]
for p in range(a+8,z,4):
 x=struct.unpack_from('<I',b,p)[0]
 if x==0xffffffff:break
 if x:locs.append(p-64)
assert len(locs)==len(set(locs))
for off in sorted(locs):
 x=struct.unpack_from('<I',b,64+off)[0]
 assert bias<=x<bias+end-64
 struct.pack_into('>I',out,64+pad+off,x-bias+pad)
 out.extend(struct.pack('>I',off+pad))
struct.pack_into('>10I',out,4,v,e-bias+pad,a+pad,z+pad,end+pad,65536,r+pad,len(locs),1,t)
# The Street kernel does not expose a user FP context. Preserve the integer
# context and layout of the legacy uClibc jump buffer. No FP arithmetic.
assert hashlib.sha256(out).hexdigest()=='a105cbf3a1195bf7606c02798644d676bd2d574ec9f9a5d7d9215010a1242f1f'
def replace(pos,old,new):
 if struct.unpack_from('<I',out,pos)[0]!=old: raise ValueError(hex(pos))
 struct.pack_into('<I',out,pos,new)
for i in range(12):
 off=56+4*i
 replace(0x85b00+4*i,0xe4940000+(i<<16)+off,0xac800000+off) # sw zero
 replace(0x85a60+4*i,0xc4940000+(i<<16)+off,0)
replace(0x85b64,0x4443f800,0x00001821) # zero saved FCSR
replace(0x85a98,0x44c2f800,0)
Path('busybox').write_bytes(out)
print('BusyBox bFLT:',len(out),'bytes, relocations:',len(locs))
archive=bytearray()
ino=0
def entry(name,mode,contents=b'',dev=(0,0)):
 global ino
 ino+=1
 if isinstance(contents,str):contents=contents.encode()
 hdr=[ino,mode,0,0,1,0,len(contents),0,0,*dev,len(name)+1,0]
 archive.extend(('070701'+''.join('%08x'%i for i in hdr)+name+'\0').encode())
 archive.extend(bytes(-len(archive)%4));archive.extend(contents);archive.extend(bytes(-len(archive)%4))
for d in 'bin dev etc proc sbin sys tmp root'.split():entry(d,0o40755)
entry('dev/console',0o20600,dev=(204,64))
entry('dev/tty',0o20666,dev=(5,0))
entry('dev/null',0o20666,dev=(1,3))
entry('dev/zero',0o20666,dev=(1,5))
entry('bin/busybox',0o100755,out)
for name in 'cat chmod clear cp date dd df dmesg du echo egrep false fgrep find free grep kill less ln ls mkdir mknod more mount msh mv printenv printf ps pwd rm rmdir sed sh sort stty sync tar test top touch true umount uname vi wc'.split():
 if b'\0'+name.encode()+b'\0' in b:
  entry('bin/'+name,0o120777,'busybox')
entry('dev/savevol',0o60600,dev=(240,1))
for name in ['init','saveon','saveoff','poweroff']:
 code=Path(name+'.raw').read_bytes()
 a=64+len(code)
 entry(name if name=='init' else 'bin/'+name,0o100755,struct.pack('>4s10I20x',b'bFLT',4,64,a,a+32,a+32,32768,a+32,0,1,0)+code+bytes(32))
entry('TRAILER!!!',0)
archive.extend(bytes(-len(archive)%512))
Path('street.cpio').write_bytes(archive)
