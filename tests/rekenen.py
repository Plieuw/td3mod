#!/usr/bin/env python3
"""Snelle controle op de pc: compileert de hele add-on voor deze computer, met het geheugen en de
registers van de TD-3 nagebootst als gewoon geheugen. Rekent in een paar seconden duizenden
gevallen na; hoe het samen met de originele firmware werkt controleren de emulatortests."""
import pathlib, re, subprocess, tempfile
R = pathlib.Path(__file__).resolve().parents[1]
CODE = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
/* elk gebied van 64 kB dat de add-on gebruikt */
static uint8_t blocks[5][65536] __attribute__((aligned(8)));
static void *at(uint32_t a)
{
    static const uint16_t top[5] = { 0x2000, 0x4000, 0x4001, 0x4002, 0x4800 };
    for (int i = 0; i < 5; i++) if (a >> 16 == top[i]) return blocks[i] + (a & 0xffff);
    assert(!"onbekend adres"); return 0;
}
#include "addon.c"
struct state S;
static uint8_t ee[65536];
void st_dispatch(void) {} void st_main(void) {} void st_fast(void) {} void st_trig_tail(void) {} void st_led_status(void) {}
int st_step_kind(u32 s) { (void)s; return 2; }
void st_set_note(u32 n) { (void)n; } void st_gate_on(u32 n) { (void)n; } void st_all_off(void) {}
void st_note_on(u32 n, u32 v) { (void)n; (void)v; } void st_note_off(u32 n) { (void)n; }
void st_usb_tx(const u32 *p, u32 n) { (void)p; assert(n <= 4 * TX_MAX); }
void st_din_tx(const u8 *p, u32 n) { (void)p; (void)n; }
void st_rand(void) {} void st_copy(void) {} void st_save(void) {} void st_delay(u32 n) { (void)n; }
void st_ee_read(u32 a, u8 *d, u32 n) { memcpy(d, ee + a, n); }
void st_ee_raw(u32 dev, u32 a, const u8 *s, u32 n) { (void)dev; memcpy(ee + a, (uintptr_t)s >> 32 ? s : at((u32)(uintptr_t)s), n); } /* patroon: adres op de TD-3 */
void st_irq_on(u32 a, u32 b, u32 c) { (void)a; (void)b; (void)c; } void st_gpio_init(void) {}

static void reset(void) { memset(&S, 0, sizeof S); memset(blocks, 0, sizeof blocks); IS_MO = 1; }

/* elke herhaling begint op tijd en duurt een kwart */
static void check_gate(u32 len, u32 n, u32 hit)
{
    static const u8 burst[] = { 0, 4, 7, 9, 10, 11 };
    u32 on[13] = { 0 }, off[13] = { 0 }, ons = 1, offs = 0, open = 1;
    reset();
    PLAYING = 1; S.rep_count = (u8)n; S.rep_len = (u16)len; S.rep_sub = hit ? 5 : 1; S.hit = (u8)hit;
    for (u32 t = 1; t <= len + 5; t++) {
        M32(0x48000418u) = M32(0x48000428u) = 0;
        repeats_tick();
        if (M32(0x48000418u) & 0x20 && !open) { open = 1; assert(ons < 13); on[ons++] = t; }
        if (M32(0x48000428u) & 0x20 && open) { open = 0; assert(offs < 13); off[offs++] = t; }
    }
    u32 count = hit ? 6 : n;
    assert(ons == count && offs == count && !open && !S.rep_count);
    for (u32 i = 0; i < count; i++) {
        u32 slot = hit ? burst[i] : i;
        assert(on[i] == (slot * len + n - 1) / n);
        assert(off[i] == ((4 * slot + 1) * len + 4 * n - 1) / (4 * n));
    }
}

/* rechtstreeks van het ene effect naar het andere geeft hetzelfde als eerst uitzetten */
static void look(u32 *r)
{
    u32 v[] = { FILTER_CV, PITCH_CV, M32(TIM_FILTER + T_PRESCALE), M32(TIM_FILTER + T_PERIOD), M32(TIM_PITCH + T_PRESCALE),
        M32(TIM_PITCH + T_PERIOD), S.filter_per, S.pitch_per, S.pitch_base, S.pitch_set, S.filter_knob, S.filter_ours };
    memcpy(r, v, sizeof v);
}
static void check_switch(u32 from, u32 to, u32 vib, u32 note, u32 open)
{
    u32 want[12], got[12];
    for (int direct = 0; direct < 2; direct++) {
        reset();
        S.now.vib = (u8)vib; PITCH_CV = note * 255; FILTER_CV = 4000;
        M32(TIM_FILTER + T_PERIOD) = FILTER_FULL - 1; M32(TIM_PITCH + T_PERIOD) = PITCH_FULL - 1;
        modulate(note, from); cutoff(1, open);
        if (vib) pitch(73);
        if (!direct) modulate(note, 0);
        modulate(note, to); cutoff(1, open);
        look(direct ? got : want);
    }
    assert(!memcmp(want, got, sizeof got));
}

/* wat bewaard wordt komt hetzelfde terug; een kapotte byte zet alleen iets uit */
static void check_storage(u32 seed)
{
    u8 pat[PAT_SIZE];
    u32 addr = (seed & 63) * 64;
    reset();
    PAT_MASKS = 1;
    for (u32 i = 0; i < sizeof S.x; i++) { seed = seed * 1664525u + 1013904223u; ((u8 *)&S.x)[i] = (u8)(seed >> 24); }
    S.x.marks = 0;
    struct extras x = S.x;
    hk_ee_write(addr, (const u8 *)PAT_ADDR, PAT_SIZE);
    clear_extras();
    hk_load(addr, pat, PAT_SIZE);
    assert(!memcmp(&S.x, &x, offsetof(struct extras, marks)));
    assert(!memcmp(S.x.vib, x.vib, 2 + 8 + 16));
    /* kopieren, ander patroon, plakken: meteen in het werkgeheugen en ook bewaard */
    x = S.x;
    FN_HELD = 1; hk_copy(); clear_extras();
    addr ^= 64;
    hk_ee_write(addr, (const u8 *)CLIP_ADDR, PAT_SIZE);
    assert(!memcmp(&S.x, &x, sizeof x));
    clear_extras();
    hk_load(addr, pat, PAT_SIZE);
    assert(!memcmp(&S.x, &x, sizeof x));
    u32 bad = REC_EE(addr) + 16 + (seed >> 8 & 3); /* in move */
    ee[bad] ^= 1;
    hk_load(addr, pat, PAT_SIZE);
    for (u32 i = 0; i < sizeof x.sub; i++) assert(!S.x.sub[i] && !S.x.fx[i]);
    assert(!memcmp(S.x.cut, x.cut, 8) && !memcmp(S.x.lfo, x.lfo, 16));
}

/* een patroon van de vorige versie: 1, 2 of 4 maten per noot, diepte voor het hele patroon */
static void check_old_lfo(void)
{
    static const u8 speed[4] = { 0, 8, 10, 11 }, depth[4] = { 7, 13, 4, 7 };
    u8 pat[PAT_SIZE];
    for (u32 d = 0; d < 4; d++) for (u32 rec = 0; rec < 2; rec++) {
        reset(); memset(ee, 0xff, sizeof ee); memset(ee + 0x2800, 0, 32);
        ee[0x2814] = (u8)(d << 2 | 2); ee[0x2815] = checksum(ee + 0x2800, 21); ee[0x2818] = checksum(ee + 0x2816, 2);
        if (rec) { memset(ee + 0x3200, 0xe4, 4); ee[0x3204] = checksum(ee + 0x3200, 4); } /* 0, 1, 2, 3 */
        hk_load(0, pat, PAT_SIZE);
        for (u32 n = 0; n < 16; n++) assert(get(S.x.lfo, n, 4) == speed[rec ? n & 3 : 2] && get(S.x.lfo_depth, n, 4) == depth[d]);
    }
}

/* er is een LFO: hij springt nooit, ook niet als elke noot een andere snelheid heeft, en loopt niet weg */
static void check_lfo(void)
{
    const u32 len = 1250;
    reset(); PLAYING = 1; S.now.lfo_depth = 13;
    u32 last = 0, m = 99;
    for (u32 step = 0; step < 20000; step++) {
        m = m * 1664525u + 1013904223u;
        if (step) lfo_advance();
        S.now.lfo = (u8)(1 + (m >> 16) % LFO_MAX);
        assert(!filter_level(0, len) == !lfo_level(0, len));
        u32 now = lfo_level(0, len), end = lfo_level(len - 1, len);
        assert((now > last ? now - last : last - now) <= 12);
        S.now.lfo = 0; S.now.move = 0; assert(filter_level(m % len, len) == 0); /* niet ingesteld: niets te horen */
        S.now.lfo = S.lfo_last;
        last = end;
    }
    /* elke snelheid: precies zoveel steps per golf, ook onder noten zonder LFO */
    for (u32 speed = 1; speed <= LFO_MAX; speed++) {
        reset(); PLAYING = 1; S.now.lfo_depth = 13; S.now.lfo = (u8)speed;
        u32 steps = lfo_steps[speed];
        lfo_level(0, len); assert(S.lfo_last == speed);
        for (u32 i = 1; i <= steps * 100; i++) {
            S.now.lfo = (i & 1) ? 0 : (u8)speed;
            lfo_advance();
            assert(!S.lfo_phase == !(i % steps));
        }
        S.lfo_phase = 0; S.now.lfo = (u8)speed;
        if (steps == 1) assert(lfo_level(len / 2, len) > 1250);
    }
}

/* FM: even ver omhoog als omlaag, binnen de schaal, en na afloop staat de toonhoogte weer precies goed,
 * ook met vibrato, een oscillatoreffect, een punch en een andere noot erdoorheen */
static u32 check_fm(void)
{
    u32 n = 0;
    for (u32 note = 12; note <= 60; note++) for (u32 depth = 0; depth <= 13; depth++) for (u32 fx = 0; fx <= FX_MAX; fx++) {
        reset(); PLAYING = 1; S.note = (u8)note; S.now.lfo_depth = (u8)depth;
        PITCH_CV = note * 255; FILTER_CV = 4000;
        M32(TIM_FILTER + T_PERIOD) = FILTER_FULL - 1; M32(TIM_PITCH + T_PERIOD) = PITCH_FULL - 1;
        modulate(note, fx);
        u32 cv = PITCH_CV, full = S.pitch_per ? S.pitch_per : PITCH_FULL;
        ring_start(FM + n % 3);
        for (u32 i = 0; i < 40; i++) {
            u32 a = PITCH_CV; hk_ring(); u32 b = PITCH_CV;
            assert(a != b && a < full && b < full && (int)(a + b - 2 * cv) == 0);
            if (i % 5 == 4) pitch(0);
        }
        u32 last = PITCH_CV; pitch(127); hk_ring(); assert(PITCH_CV < full && PITCH_CV != last); pitch(-128); hk_ring(); assert(PITCH_CV < full); pitch(0);
        assert((int)PITCH_CV - S.fm_off == (int)cv);
        PITCH_CV = 7 * 255; hk_ring(); assert((int)PITCH_CV - S.fm_off == 7 * 255); /* van buiten gezet: overnemen */
        PITCH_CV = cv; hk_ring(); ring_stop(); assert(PITCH_CV == cv && !S.fm_off && !S.ring_on);
        hk_ring(); assert(PITCH_CV == cv);
        n++;
    }
    return n;
}

/* een tie na een rust blijft stil, een tie na een noot herhaalt door */
static void check_tie(void)
{
    for (u32 rest = 0; rest < 2; rest++) for (u32 hold = 0; hold < 2; hold++) {
        reset(); PLAYING = 1; EXT_CLOCK = 1;
        PAT_LEN = 3; PAT_MASKS = 1u | rest << 17; /* noot, rust of tie, tie */
        S.now.sub = 3; S.live_sub_key = hold ? K_LOW_C + 5 : 0;
        for (u32 s = 0; s < 3; s++) { SEQ_STEP = s; S.since = 1250; M32(0x48000418u) = 0; hk_step_end(); }
        assert((S.rep_count ? 0u : 1u) == rest && ((M32(0x48000418u) & 0x20u) ? 0u : 1u) == rest);
    }
}

int main(void)
{
    check_tie();
    printf("FM: %u combinaties goed\n", check_fm());
    check_old_lfo(); check_lfo();
    u32 gates = 0, switches = 0, m = 1234567;
    for (u32 len = 48; len <= 60000; len += 137) {
        for (u32 n = 2; n <= 12; n++, gates++) check_gate(len, n, 0);
        check_gate(len, 12, HIT_BURST); gates++;
    }
    /* ringmodulatie zwijgt in het laatste achtste */
    reset(); PLAYING = 1; S.rep_count = 4; S.rep_len = 1250; S.rep_sub = 7; S.ring_on = 1;
    for (u32 t = 1; t <= 1250; t++) { repeats_tick(); assert(S.ring_on == (t < 1094)); }
    for (u32 from = 0; from < 13; from++) for (u32 to = 0; to < 13; to++) for (u32 vib = 0; vib < 2; vib++)
        for (u32 note = 12; note <= 48; note += 6) for (u32 open = 0; open <= 1280; open += 320, switches++) check_switch(from, to, vib, note, open);
    for (u32 i = 0; i < 65536; i++) {
        m = m * 1664525u + 1013904223u; PAT_MASKS = m;
        for (u32 s = 0; s < 16; s++) assert(step_kind(s) == (u32)(m >> (s + 16) & 1 ? REST : m >> s & 1 ? NOTE : TIE));
    }
    for (u32 i = 0; i < 5000; i++) check_storage(i * 7919);
    /* inpakken laat de buren met rust */
    for (u32 w = 1; w <= 4; w *= 2) for (u32 n = 0; n < 16; n++) for (u32 v = 0; v < 1u << w; v++) {
        u8 a[8], b[8]; memset(a, 0xa5, 8); memcpy(b, a, 8);
        put(a, n, w, v);
        for (u32 k = 0; k < 16; k++) assert(get(a, k, w) == (k == n ? v : get(b, k, w)));
    }
    printf("goed: %u gates, %u wisselingen van effect, 5000 patronen bewaard en geladen\n", gates, switches);
}
'''
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d)
    (d/'src').mkdir()
    for f in (R/'firmware/src').iterdir(): (d/'src'/f.name).write_text(f.read_text())
    stock = (d/'src/stock.h').read_text()
    # geheugen via at() in plaats van echte adressen, en geen ARM-instructies
    stock, n = re.subn(r'#define (M8|M16|M32)\(a\) +\(\*\(volatile (\w+) \*\)\(a\)\)', r'#define \1(a) (*(volatile \2 *)at(a))', stock)
    stock, k = re.subn(r'__asm volatile\([^;]*;', '', stock)
    assert n == 3 and k == 4
    (d/'src/stock.h').write_text(stock.replace('u32 old;', 'u32 old = 0;').replace('unmask(u32 old) {', 'unmask(u32 old) { (void)old;'))
    (d/'addon.c').write_text((R/'firmware/addon.c').read_text())
    (d/'rekenen.c').write_text(CODE)
    subprocess.check_call(['cc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Wno-pointer-to-int-cast', '-Wno-int-to-pointer-cast', '-Wno-unused-function',
                           str(d/'rekenen.c'), '-o', str(d/'rekenen')])
    subprocess.check_call([str(d/'rekenen')])
