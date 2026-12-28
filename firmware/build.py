#!/usr/bin/env python3
"""Bouwt de add-on en de webinstaller.

  python3 firmware/build.py pad/naar/officiele-1.3.7.syx

Uitvoer in build/: patched.bin (alleen voor tests) en de webinstaller (HTML).
"""
import hashlib,json,pathlib,struct,subprocess,sys,zlib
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
# Choose the smallest successful linked candidate, without moving the stock
# flash boundary. All candidates use the same source, CPU and ABI. Keep the
# original flags as a reference and print the exact winning configuration.
base='-mcpu=cortex-m4 -mthumb -Wall -Wextra -ffreestanding -fno-builtin -nostdlib -mno-unaligned-access -Wl,-e,hk_dispatch'.split()
stock_opts='-fno-jump-tables -fno-reorder-blocks -fno-schedule-insns2 -fno-move-loop-invariants -fno-forward-propagate -fno-guess-branch-probability -fno-ssa-phiopt -fno-tree-dominator-opts'.split()
hooks = __import__('re').findall(r'^void (hk_\w+)\(', (H/'pq137.c').read_text(), __import__('re').M)
keep = ['-Wl,-u,'+name for name in hooks+['cc_cfg']]
candidates = [
    ['-Os',*stock_opts], ['-Oz',*stock_opts],
    ['-Oz'], ['-Os'],
    ['-Oz','-fno-inline-functions-called-once'],
    ['-Oz',*stock_opts,'-fno-inline-functions-called-once'],
    ['-Oz','-fno-inline-small-functions','-fno-inline-functions-called-once'],
    ['-Oz','-flto',*keep],
    ['-Oz','-flto','-fno-inline-functions-called-once',*keep],
]
best=None
for opts in candidates:
    elf=O/'pq.try.elf'; raw=O/'pq.try.bin'
    result=subprocess.run(['arm-none-eabi-gcc',*base,*opts,'-T',str(H/'pq.ld'),str(H/'pq137.c'),str(H/'stock.S'),'-o',str(elf)],capture_output=True,text=True)
    label=' '.join(opts)
    if result.returncode:
        print('candidate rejected:',label,result.stderr.strip()[-600:]); continue
    subprocess.check_call(['arm-none-eabi-objcopy','-O','binary','-j','.text',str(elf),str(raw)])
    symbols={line.split()[-1] for line in subprocess.check_output(['arm-none-eabi-nm',str(elf)],text=True).splitlines() if line.split()}
    if not set(hooks+['cc_cfg']).issubset(symbols):
        print('candidate rejected: missing patch symbols',label); continue
    size=(raw.stat().st_size+3)&~3
    # Match the strict linker boundary also after image alignment.
    if 0x0800DAC4+size >= 0x0800FC00:
        print('candidate rejected: alignment exceeds flash',size,label); continue
    print('candidate bytes:',size,label)
    if best is None or size<best[0]:
        best=(size,label); (O/'pq.elf').write_bytes(elf.read_bytes()); (O/'pq.bin').write_bytes(raw.read_bytes())
if best is None: sys.exit('No candidate fits the existing flash limit (0x0800FC00)')
print('selected:',best[0],'bytes;',best[1])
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
img+=add; open(O/'patched.bin','wb').write(img)
data=json.dumps({'patches':patches,'add':add.hex(),'cc':sym['cc_cfg']-B,'crcIn':zlib.crc32(orig),'crcOut':zlib.crc32(img)},separators=(',',':'))
(O/'patch.json').write_text(data)
maker=(H/'installer.template.html').read_text(encoding='utf-8').replace('/*PATCH*/',data)
(O/'TD-3-MO-plieuwski-installer.html').write_text(maker,encoding='utf-8')
print('add-on',len(add),'image',len(img),'end %x'%(B+len(img)))
