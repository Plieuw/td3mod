#!/usr/bin/env python3
"""Bouwt de add-on en de webinstaller.

  python3 firmware/build.py pad/naar/officiele-1.3.7.syx

Uitvoer in build/: patched.bin en patch.json (alleen voor tests) en de webinstaller (HTML).
"""
import hashlib, json, pathlib, struct, subprocess, sys, zlib

H = pathlib.Path(__file__).resolve().parent
O = H.parent/'build'
BASE = 0x08002800        # begin van de applicatie in flash
LIMIT = 0x0800fc00       # hierachter staat iets van Behringer: nooit verleggen
STOCK_SIZE, STOCK_SHA = 45764, 'c9c90f71'
# De -fno-vlaggen maken deze code kleiner; gemeten.
FLAGS = '''-mcpu=cortex-m4 -mthumb -Os -Wall -Wextra -Werror -ffreestanding -fno-builtin -nostdlib -mno-unaligned-access
 -fno-move-loop-invariants -fno-forward-propagate -fno-jump-tables -fno-schedule-insns2 -fno-tree-dominator-opts -fno-section-anchors -fno-reorder-blocks --param=gcse-cost-distance-ratio=60 -fno-tree-sink'''.split()


def decode(syx):
    """De applicatie uit het officiele updatebestand: 4 bits per byte."""
    out = bytearray()
    for frame in syx.split(b'\xf0')[1:]:
        if frame[6] != 0x0b: continue
        d = frame[12:frame.index(0xf7)]
        out += bytes((d[i] >> 2 & 15) << 4 | d[i+1] >> 2 & 15 for i in range(0, len(d), 2))
    return bytes(out)


def compile_addon():
    """Geeft de code en het adres van elke functie."""
    elf, raw = O/'addon.elf', O/'addon.bin'
    subprocess.check_call(['arm-none-eabi-gcc', *FLAGS, '-Wl,-e,hk_dispatch', '-T', str(H/'addon.ld'),
                           str(H/'addon.c'), str(H/'stock.S'), '-o', str(elf)])
    subprocess.check_call(['arm-none-eabi-objcopy', '-O', 'binary', '-j', '.text', str(elf), str(raw)])
    code = raw.read_bytes()
    symbols = {}
    for line in subprocess.check_output(['arm-none-eabi-nm', str(elf)], text=True).splitlines():
        address, _, name = line.split()
        symbols[name] = int(address, 16)
    return code + bytes(-len(code) % 4), symbols


def branch(at, to, link):
    """Thumb-2 BL (link) of B.W."""
    o = to - (at + 4)
    assert -(1 << 24) <= o < 1 << 24
    s = int(o < 0)
    j1, j2 = ((~(o >> bit) & 1) ^ s for bit in (23, 22))
    return struct.pack('<HH', 0xf000 | s << 10 | o >> 12 & 0x3ff,
                       (0xd000 if link else 0x9000) | j1 << 13 | j2 << 11 | o >> 1 & 0x7ff)


# aanroepen in de originele code die naar de add-on gaan: adres, oorspronkelijk doel, nieuw doel
CALLS = [
    (0x0800377a, 0x0800818c, 'hk_led'),
    (0x08008802, 0x08004fd8, 'hk_dispatch'),
    (0x0800b4f4, 0x080040e4, 'hk_boot'),
    (0x08008044, 0x0800767c, 'hk_step_note'),
    (0x08007f5e, 0x0800767c, 'hk_first_note'),
    (0x0800395c, 0x08003ae8, 'hk_load'),
    (0x08005152, 0x080076fc, 'hk_rand'),
    (0x080051a4, 0x080076fc, 'hk_rand'),
    (0x08005aa8, 0x08003060, 'hk_copy'),
    (0x0800807e, 0x08007e04, 'hk_note_on'),
    (0x08007f8a, 0x08007e04, 'hk_first_on'),
    (0x08008074, 0x08007e58, 'hk_note_leg'),
    (0x0800809a, 0x08006170, 'hk_step_end'),
    (0x08008cb8, 0x080083dc, 'hk_fast'),
    (0x0800b54a, 0x080067c0, 'hk_main'),
]


def make_patches(stock, symbols):
    """Geeft [plaats, oude bytes, nieuwe bytes], in hex."""
    patches = []

    def put(at, old, new):
        found = stock[at-BASE:at-BASE+len(old)]
        assert found == old and len(old) == len(new), (hex(at), found.hex(), old.hex())
        patches.append([at-BASE, old.hex(), new.hex()])

    for at, old, new in CALLS:
        put(at, branch(at, old, True), branch(at, symbols[new], True))
    # hele functies vervangen: springen vanaf de eerste instructie
    put(0x08007ca4, stock[0x08007ca4-BASE:][:4], branch(0x08007ca4, symbols['hk_half'], False))
    put(0x08003b06, bytes.fromhex('10b50c46'), branch(0x08003b06, symbols['hk_ee_write'], False))
    # interruptvector van TIMER15: ringmodulatie
    put(BASE+0x94, struct.pack('<I', 0x08002aab), struct.pack('<I', symbols['hk_ring'] | 1))
    # velocity: accent 112 -> 125, gewone noten 80 -> 63
    for at, old, new in [(0x08008058, '7021', '7d21'), (0x08007f66, '7027', '7d27'),
                         (0x0800805e, '5021', '3f21'), (0x08007f72, '5027', '3f27')]:
        put(at, bytes.fromhex(old), bytes.fromhex(new))
    return patches


def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    stock = decode(pathlib.Path(sys.argv[1]).read_bytes())
    assert len(stock) == STOCK_SIZE and hashlib.sha256(stock).hexdigest().startswith(STOCK_SHA), 'geen officiele 1.3.7'
    O.mkdir(exist_ok=True)
    addon, symbols = compile_addon()
    patches = make_patches(stock, symbols)
    image = bytearray(stock)
    for at, _, new in patches:
        new = bytes.fromhex(new)
        image[at:at+len(new)] = new
    image += addon
    free = LIMIT - BASE - len(image)
    if free <= 0: sys.exit(f'te groot: {1 - free} bytes te veel')
    (O/'patched.bin').write_bytes(image)
    data = json.dumps({'patches': patches, 'add': addon.hex(), 'cc': symbols['cc_cfg'] - BASE,
                       'crcIn': zlib.crc32(stock), 'crcOut': zlib.crc32(image)}, separators=(',', ':'))
    (O/'patch.json').write_text(data)
    page = (H/'installer.template.html').read_text(encoding='utf-8').replace('/*PATCH*/', data)
    (O/'TD-3-MO-plieuwski-installer.html').write_text(page, encoding='utf-8')
    print(f'add-on {len(addon)} bytes, nog {free} vrij')


if __name__ == '__main__': main()
