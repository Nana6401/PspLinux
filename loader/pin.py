from pathlib import Path
import hashlib,struct
b=Path('street.bin').read_bytes()
assert 0<len(b)<8<<20 and len(b)%4==0
ins,delay=struct.unpack_from('<II',b)
assert ins>>26==2 and delay==0
entry=((ins&0x3ffffff)<<2)|0x80000000
assert 0x88000008<=entry<0x88000000+len(b)
digest=hashlib.sha1(b).digest()
Path('image.h').write_text('#define IMAGE_SIZE %d\nstatic const unsigned char expected[20]={%s};\n'%(len(b),','.join(hex(x) for x in digest)))
print('Pinned kernel',len(b),'bytes',digest.hex(),'entry',hex(entry))
