#!/usr/bin/env python3
"""Bouwt de add-on en de webinstaller.

  python3 firmware/build.py pad/naar/officiele-1.3.7.syx

Uitvoer in build/: patched.bin (alleen voor tests) en de webinstaller (HTML).
"""
import hashlib,json,pathlib,struct,subprocess,sys,zlib,re
if len(sys.argv)!=2: sys.exit(__doc__)
H=pathlib.Path(__file__).resolve().parent; O=H.parent/'build'; O.mkdir(exist_ok=True)
B=0x8002800
def decode(u):
    out=bytearray()
    for f in u.split(b'\xf0')[1:]:
        f=b'\xf0'+f
        if f[7]==0x0b:
            d=f[13:f.index(0xf7)]
            out+=bytes(((d[i]>>2&15)<<4)|(d[i+1]>>2&15) for i in range(0,len(d),2))
    return bytes(out)
orig=decode(open(sys.argv[1],'rb').read())
# Keep the measured production flags first. If the add-on does not fit,
# try only compiler size variants; never change the linker or protected flash.
FLAGS='-mcpu=cortex-m4 -mthumb -Os -Wall -Wextra -ffreestanding -fno-builtin -nostdlib -mno-unaligned-access -Wl,-e,hk_dispatch -fno-jump-tables -fno-reorder-blocks -fno-schedule-insns2 -fno-move-loop-invariants -fno-forward-propagate -fno-guess-branch-probability -fno-ssa-phiopt -fno-tree-dominator-opts -fno-caller-saves -fno-tree-tail-merge --param=gcse-cost-distance-ratio=30 -fno-section-anchors -fno-tree-loop-im'.split()
LIMIT=0x0800fc00
MAX_PADDED=(LIMIT-B-len(orig)-1)&~3
hooks='hk_led hk_dispatch hk_boot hk_step_note hk_first_note hk_load hk_rand hk_copy hk_note_on hk_first_on hk_note_leg hk_step_end hk_fast hk_main hk_ring hk_half hk_ee_write cc_cfg'.split()
lto=['-flto=1',*['-Wl,-u,'+h for h in hooks]]
variants=[[], ['-Oz'],lto,lto+['-Oz'],lto+['-fno-inline-functions-called-once'],lto+['-Oz','-fno-inline-functions-called-once']]
switches=[
    '-fno-inline-functions-called-once', '-fno-inline-small-functions',
    '-fno-ipa-cp', '-fno-ipa-sra', '-fsection-anchors',
    '-ftree-dominator-opts', '-fcaller-saves', '-ftree-tail-merge',
    '-ftree-loop-im', '-fguess-branch-probability', '-fssa-phiopt',
    '-fmove-loop-invariants', '-fforward-propagate', '-freorder-blocks',
    '-fschedule-insns2', '--param=gcse-cost-distance-ratio=10',
    '-fno-tree-ter', '-fno-inline'
]
for switch in switches:
    variants.extend([[switch], ['-Oz',switch]])
# Map files are emitted even when the flash assertion rejects the link;
# use the measured size to combine the best options, without relaxing it.
measured=[]
def try_size(extra):
    cc=['arm-none-eabi-gcc',*FLAGS,*extra,'-T',str(H/'pq.ld'),
        str(H/'pq137.c'),str(H/'stock.S'),'-Wl,-Map,'+str(O/'pq.map'),'-o',str(O/'pq.elf')]
    (O/'pq.map').unlink(missing_ok=True)
    result=subprocess.run(cc,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    label=' '.join(extra) or 'production flags'
    if result.returncode:
        # Other compile/link errors are not size failures: report immediately.
        if 'no data allowed' in result.stdout and '-flto=1' in extra:
            print('size retry: LTO data section rejected',label,flush=True)
            return False
        if 'too big' not in result.stdout or 'no data allowed' in result.stdout:
            sys.exit(result.stdout)
        if (O/'pq.map').exists():
            match=re.search(r'^\.text\s+0x[0-9a-f]+\s+(0x[0-9a-f]+)',(O/'pq.map').read_text(),re.M)
            if match:
                size=(int(match[1],16)+3)&~3
                measured.append((size,extra))
                print('size retry:',label,size,'/',MAX_PADDED,flush=True)
                return False
        print('size retry:',label,flush=True)
        return False
    subprocess.check_call(['arm-none-eabi-objcopy','-O','binary','-j','.text',str(O/'pq.elf'),str(O/'pq.bin')])
    padded=(O/'pq.bin').stat().st_size
    padded=(padded+3)&~3
    if padded>MAX_PADDED:
        print('padded size retry:',label,padded,flush=True)
        measured.append((padded,extra))
        return False
    if result.stdout: print(result.stdout,end='')
    print('compiler:',label,'padded payload:',padded,'/',MAX_PADDED,flush=True)
    return True
if not any(try_size(extra) for extra in variants):
    best=sorted(measured,key=lambda p:p[0])[:8]
    pairs=[]
    for i,(_,a) in enumerate(best):
        for _,c in best[i+1:]:
            flags=list(dict.fromkeys(a+c))
            if flags not in variants and flags not in pairs: pairs.append(flags)
    if not any(try_size(extra) for extra in pairs):
        sys.exit('No compiler size variant fits the protected flash boundary')
sym={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['arm-none-eabi-nm',str(O/'pq.elf')],text=True).splitlines()}
img=bytearray(orig); assert len(img)==45764 and hashlib.sha256(img).hexdigest().startswith('c9c90f71')
patches=[]
def br(at,to,link):
    o=to-(at+4); assert -(1<<24)<=o<1<<24
    s=o<0; i1=o>>23&1; i2=o>>22&1
    return struct.pack('<HH',0xf000|(s<<10)|(o>>12&0x3ff),(0xd000 if link else 0x9000)|((~(i1^s)&1)<<13)|((~(i2^s)&1)<<11)|(o>>1&0x7ff))
def put(at,old,new):
    assert img[at-B:at-B+len(old)]==old,(hex(at),img[at-B:at-B+len(old)].hex(),old.hex()); img[at-B:at-B+len(new)]=new; patches.append([at-B,old.hex(),new.hex()])
def call(at,frm,to): put(at,br(at,frm,True),br(at,sym[to],True))
call(0x800377a,0x800818c,'hk_led') # after stock LED refresh, before comparison/latch
call(0x8008802,0x8004fd8,'hk_dispatch'); call(0x800b4f4,0x80040e4,'hk_boot')
call(0x8008044,0x800767c,'hk_step_note'); call(0x8007f5e,0x800767c,'hk_first_note'); call(0x800395c,0x8003ae8,'hk_load')
call(0x8005152,0x80076fc,'hk_rand'); call(0x80051a4,0x80076fc,'hk_rand'); call(0x8005aa8,0x8003060,'hk_copy')
call(0x800807e,0x8007e04,'hk_note_on'); call(0x8007f8a,0x8007e04,'hk_first_on'); call(0x8008074,0x8007e58,'hk_note_leg')
call(0x800809a,0x8006170,'hk_step_end'); call(0x8008cb8,0x80083dc,'hk_fast'); call(0x800b54a,0x80067c0,'hk_main')
put(B+0x94,struct.pack('<I',0x8002aab),struct.pack('<I',sym['hk_ring']|1)) # TIMER15-vector: ringmodulatie
put(0x8007ca4,img[0x8007ca4-B:0x8007ca4-B+4],br(0x8007ca4,sym['hk_half'],False))
put(0x8003b06,bytes.fromhex('10b50c46'),br(0x8003b06,sym['hk_ee_write'],False))
put(0x8008058,bytes.fromhex('7021'),bytes.fromhex('7d21')); put(0x8007f66,bytes.fromhex('7027'),bytes.fromhex('7d27'))
put(0x800805e,bytes.fromhex('5021'),bytes.fromhex('3f21')); put(0x8007f72,bytes.fromhex('5027'),bytes.fromhex('3f27')) # gewone noten: 63
add=open(O/'pq.bin','rb').read(); add+=b'\0'*(-len(add)%4)
if B+len(img)+len(add)>=LIMIT: sys.exit('Padded add-on exceeds safe flash boundary')
img+=add; open(O/'patched.bin','wb').write(img)
data=json.dumps({'patches':patches,'add':add.hex(),'cc':sym['cc_cfg']-B,'crcIn':zlib.crc32(orig),'crcOut':zlib.crc32(img)},separators=(',',':'))
(O/'patch.json').write_text(data)
maker=(H/'installer.template.html').read_text(encoding='utf-8').replace('/*PATCH*/',data)
(O/'TD-3-MO-plieuwski-installer.html').write_text(maker,encoding='utf-8')
print('add-on',len(add),'image',len(img),'end %x'%(B+len(img)),'headroom',LIMIT-B-len(img),'bytes')
