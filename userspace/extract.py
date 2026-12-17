"""Extract the pinned BusyBox from the original uClinux kernel, no loader used."""
import gzip,sys,hashlib,zipfile
from pathlib import Path
with zipfile.ZipFile(sys.argv[1]) as z:
    b=z.read('uClinux/vmlinux-0.22.bin')
assert hashlib.sha256(b).hexdigest()=='628dddfe424fe19458fa35855fd4dd4e1bfa4dcb8723bec116f724c32d1282d2'
cpio=gzip.decompress(gzip.decompress(b)[1417216:])
start=cpio.index(b'bFLT')
bb=cpio[start:start+592372]
assert hashlib.sha256(bb).hexdigest()=='519cf0caf09eb7a2024daec65386b15f8c08ba74441f76f2b48d3f57d9d32275'
Path('busybox.orig').write_bytes(bb)
