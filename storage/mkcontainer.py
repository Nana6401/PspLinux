from pathlib import Path
image=Path('inner.img').read_bytes()
assert len(image)==8388608 and image[43:54]==b'STREETSAVE '
def mark(name):
 return ('NUGGET-STREET-SAVE-01-'+name).encode().ljust(512,b'\0')
Path('STREET.SAV').write_bytes(mark('BEGIN')+image+mark('END'))
