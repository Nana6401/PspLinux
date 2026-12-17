from pathlib import Path
import tempfile,subprocess,struct,os,shutil
def run(*a):return subprocess.check_output(a,stderr=subprocess.STDOUT)
src=Path.cwd()
with tempfile.TemporaryDirectory() as d:
 d=Path(d)
 run("cc","-Wall","-Werror","-I",os.environ['KERNEL']+"/arch/mips/psp","volume-test.c","-o",d/"test")
 os.chdir(d)
 initial=(src/"STREET.SAV").read_bytes()
 Path('STREET.SAV').write_bytes(initial)
 Path('desired').write_bytes(initial[512:-512])
 msg=b'Street Linux reboot persistence test\r\n'
 Path('NOTE.TXT').write_bytes(msg)
 run('mcopy','-i','desired','NOTE.TXT','::')
 for kind,mb,offset in [(16,32,0),(32,48,2048)]:
  with open('vol','wb') as f:f.truncate(mb<<20)
  run('mkfs.fat','-F',str(kind),'vol')
  def test(mode):
   print(run('./test','card',mode,'desired').decode().strip())
  def wrap():
   with open('card','wb') as f:
    if offset:
     h=bytearray(512);h[450]=12;h[510:]=b'\x55\xaa'
     struct.pack_into('<II',h,454,offset,mb*2048)
     f.write(h);f.seek(offset*512)
    with open('vol','rb') as vol:shutil.copyfileobj(vol,f)
  wrap();test('reject')
  run('mcopy','-i','vol','STREET.SAV','::')
  wrap()
  card=Path('card');old=card.read_bytes()
  at=old.index(initial); assert at%512==0
  test('write')
  now=card.read_bytes()
  assert old[:at+512]==now[:at+512] and old[at+len(initial)-512:]==now[at+len(initial)-512:]
  Path('reopen').write_bytes(now[at+512:at+len(initial)-512])
  assert run('mtype','-i','reopen','::NOTE.TXT')==msg
  run('fsck.fat','-n','reopen')
  Path('outer').write_bytes(now[offset*512:]);run('fsck.fat','-n','outer')
  print('PASS: reopened NOTE.TXT, both filesystems clean, all exterior bytes unchanged')
  for mode in ('guard','corrupt'):
   card.write_bytes(old);test(mode)
  p=offset*512
  fat=p+struct.unpack_from('<H',old,p+14)[0]*512
  size=512*struct.unpack_from('<H' if kind==16 else '<I',old,p+(22 if kind==16 else 36))[0]
  first=2 if kind==16 else 3
  pos=fat+first*(kind//8)
  for changes in [[at],[at+len(initial)-512],[pos],[pos,pos+size]]:
   card.write_bytes(old)
   with card.open('r+b') as f:
    for loc in changes:f.seek(loc);f.write(bytes([old[loc]^8]))
   test('reject')
  print('PASS: missing file, bad markers, conflicting and noncontiguous FAT chains, marker change and read-back error')
