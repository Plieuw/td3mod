/* plieuwski sequencer add-on for the TD-3 / TD-3-MO 1.3.7 application.
 * Lives in free flash behind the stock image; stock code is reached by address.
 * SPDX-License-Identifier: MIT */
#include <stddef.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef volatile uint32_t v32;
#define M8(a)  (*(volatile u8 *)(a))
#define M16(a) (*(volatile u16 *)(a))
#define M32(a) (*(v32 *)(a))
/* Stock functions, see stock.S for addresses. */
extern void st_dispatch(void);
extern void st_led_status(void);
extern void st_ee_raw(u32, u32, const u8 *, u32);
extern void st_delay(u32);
extern void st_ee_read(u32, u8 *, u32);
extern void st_set_note(u32);
extern void st_gate_on(u32);
extern void st_all_off(void);
extern void st_note_on(u32, u32);
extern void st_note_off(u32);
extern void st_rand(void);
extern void st_copy(void);
extern void st_usb_tx(const u32 *, u32);
extern void st_din_tx(const u8 *, u32);
extern void st_save(void);
extern int st_step_kind(u32);
extern void st_trig_tail(void);
extern void st_fast(void);
extern void st_main(void);
extern void st_irq_on(u32, u32, u32);
extern void st_gpio_init(void);

/* stock state */
#define KEY(id)   M8(0x20000b24u + (id) * 8u)
#define UI        M8(0x20000364u)
#define FN_COMBO  M32(0x20000368u)
#define FN_HELD   M32(0x20000378u)
#define LEDS      M32(0x20000398u)
#define KEYS_LED  0x7ffc00u /* 13 keyboard LEDs, not the status lamps */
#define MODE      M8(0x200003d4u)
#define DIRTY     M32(0x20000408u)
#define PLAYING   M32(0x20000428u)
#define SEQ_STEP  M32(0x20000420u)
#define SEQ_SLIDE M32(0x20000440u)
#define NOTE_MIDI M8(0x200004c3u)
#define NOTE_VEL  M8(0x2000050cu)
#define NOTE_ON   M32(0x200004dcu)
#define LEG_FLAG  M32(0x20000500u)
#define LEG_MIDI  M8(0x2000050du)
#define USB_FREE  M32(0x200000b8u)
#define EXT_CLOCK M8(0x20001464u)
#define GATE_MUTE M32(0x20001450u)
#define SEQ_NOTE  M32(0x2000042cu)
#define TAP       M32(0x2000055cu)
#define OUT_CH    M8(0x200004bcu)
#define IS_MO     M8(0x2000056cu)
#define PAT_A     0x20000d54u
#define CLIP_A    0x20000ec2u
#define PAT       ((volatile u8 *)PAT_A)
#define PWM       M32(0x40012c34u)
#define PCV       M32(0x40000034u)
#define GPIOB_BOP M32(0x48000418u)
#define GPIOB_OUT M32(0x48000414u)
#define GPIOB_BC  M32(0x48000428u)

#define CUT_MAX 80u
#define EXT_EE  0x2800u /* unused by stock: 64 x 32 bytes, struct ext + check */
#define EXT_LEN 32u /* the whole record */
#define LF_EE   0x3200u /* also unused by stock: 64 x 8 bytes, LFO per note + check */
#define ALL_LEN 36u /* both records in RAM */
#define VIB_DEPTH 2      /* triangle of +-256 / 2: half a semitone (255 counts) up and down */
#define RING 6u           /* subdivision index from which the gate runs at a multiple of the note (G) */
#define SUB_CC_MAX 4u     /* last subdivision index with a CC per repeat (8 repeats) */
#define VEL_ACC 125u  /* also set in build.py: accent >= 120 for the MB33 II */
#define VEL_NORM 63u  /* also set in build.py: < 64 for Avalon and Devil Fish */
enum { K_CLEAR = 0, K_START = 1, K_PITCH = 2, K_FN = 3, K_DOWN = 17, K_UP = 18, K_ACC = 19, K_TIME = 20, K_SLIDE = 21, K_BACK = 22, K_WRITE = 23 };
enum { TIME_IDLE, TIME_PRESSED, TIME_LONG };

struct st {
    /* The order is measured, not logical: bytes at 0-31, halfwords up to 62 and words up to 124
     * take short instructions. Moving a field can cost dozens of bytes. */
    volatile u8 pt, nsub, aud; u8 llfo, pin, slide; volatile u8 mon, lstep, in, nidx; u8 len; volatile u8 open, val;
    u8 nvib, nlfo; volatile u8 fresh; u8 pon;
    volatile u8 ci, ssub, pos, hit, lshow, rg, oct_key, rn, tm_state, moff, vb, acc, mk, redge, nmode;
    u16 ppc, mlast, ppw; volatile u16 since; u16 pwm_base, pv, fsc, psc; volatile u16 meas; u16 pcv, tm_n, pset; volatile u16 rdur;
    volatile u32 racc, fp; u32 own, ledsv;
    u8 key; volatile u8 grace; u8 npu; volatile u8 rvel; signed char oct; volatile u8 live, psub, applied;
    u8 mfrom, mto, cn, mlen, cv, cw, held, pkd, pku; volatile u8 rnote; u8 con, rel; volatile u8 mpos, cc_on;
    u8 pp, amark; volatile u8 cur; u8 lr; volatile u8 nfx, cc_last, queued, semi;
    /* ssub: subdivision index, rn: active repeat count, cur: sounding note, rg: ring modulation on,
     * live = effect + 1, psub = subdivision + 1 while held; cn: note index, con: not a rest,
     * rel: preview key released, lr: LFO of the sounding note, llfo: while held, pt: punch phase,
     * queued, hit: black key, waiting and in this step (never stored);
     * fp: 100 us, runs on, phase of the LFO while not playing */
    /* fixed place, used by the tests: 0x20001a90 */
    u8 cut[8] __attribute__((aligned(16))), clip[8]; /* 16 nibbles each: 0/14/15 none, 1..13 value */
    /* ALL_LEN bytes in this order, also in the EEPROM */
    u8 sub[8];                /* repeats per note, packed like cut, index into sub_n */
    u8 fx[8];                 /* effect per note, index into fx_ratio */
    u8 md[4];                 /* movement per note, 2 bits: none, slide, open, close */
    u8 lfo;                   /* bits 2-3 depth; bits 0-1 rate of the whole pattern in older versions */
    u8 chk;                   /* EEPROM only: check of the 21 bytes above */
    u8 vib[2];                /* vibrato per note, 1 bit */
    u8 pu[8];                 /* punch per note: bits 0-1 ACCENT level, bits 2-3 SLIDE level */
    u8 lf[4];                 /* LFO per note, 2 bits: off, 1, 2 or 4 bars; own record */
    u8 clipext[ALL_LEN];
};
_Static_assert(offsetof(struct st, cut) == 0x70, "tests expect cut at 0x20001a90");
_Static_assert(offsetof(struct st, clipext) - offsetof(struct st, sub) == ALL_LEN, "EEPROM record size");
extern struct st S; /* pq.ld: 0x20001a20, from the stock stack top up (the stack only grows down). Not volatile as a
 * whole: what the 100 us interrupt shares is, the rest is read again after mask_seq */

/* values per note, w = 1, 2 or 4 bits each, note 0 in the low bits */
static u32 bits(const volatile u8 *c, u32 i, u32 w) { i = (i & 15u) * w; return c[i >> 3] >> (i & 7u) & ((1u << w) - 1u); }
static void put(volatile u8 *c, u32 i, u32 w, u32 v)
{
    i = (i & 15u) * w;
    c += i >> 3; i &= 7u;
    *c = (u8)((*c & ~(((1u << w) - 1u) << i)) | v << i);
}
static u32 nibm(const volatile u8 *c, u32 i, u32 max) { u32 b = bits(c, i, 4); return b > max ? 0 : b; }
#define nib(c, i) nibm(c, i, 13)
#define subix(c, i) nibm(c, i, 11)
static void zero(volatile u8 *p, u32 n) { while (n--) *p++ = 0; }
static void copy(volatile u8 *d, const volatile u8 *s, u32 n) { while (n--) *d++ = *s++; }

static const u8 sub_n[RING] = { 1, 2, 3, 4, 8, 12 }; /* from RING on: see ring_x */
/* subdivision index of a key, C..C': straight on the white keys, triplets on the black ones; C# has none */
#define BLACK_KEYS 0x54au /* physical key color, independent of DOWN/STEP FX routing */
static u32 sub_key(u32 semi) { return semi ? semi - 1u : 0; }
static void gate_on(void) { if (!GATE_MUTE) GPIOB_BOP = 0x20; }
static void gate_off(void) { GPIOB_BC = 0x20; }
static u32 lev(u32 n) { return n ? ((n - 1u) * CUT_MAX + 6u) / 12u : 0; }
/* filter PWM. off = knob only (whatever the PWM was); v = 0..80 in 1/16 opens it from there */
static void cutoff(int on, u32 v)
{
    if (!IS_MO) return;
    if (!on && !S.fsc) {
        if (S.applied) { PWM = S.pwm_base; S.applied = 0; }
        return;
    }
    if (!S.applied) { S.pwm_base = (u16)PWM; S.applied = 1; }
    u32 b = S.pwm_base > 0x1a3fu ? 0x1a3fu : S.pwm_base;
    b += (0x1a3fu - b) * v / (127u * 16u);
    PWM = S.fsc ? b * S.fsc / 0x1a40u : b;
}

/* ---- effects: the chip never sees the audio, but both control voltages are PWM.
 * Normally their carrier is 10 / 25 kHz and filtered away. Here it runs at a ratio of the
 * note, from the crystal clock, so the ripple modulates the oscillator (white keys) or the
 * filter (black keys) at audio rate. The average voltage stays the same. */
static const u32 fx_per[12] = { 5137112, 4848788, 4576646, 4319778, 4077328, 3848485, 3632487, 3428611, 3236178, 3054545, 2883107, 2721291 }; /* 168 MHz / C1..B1 */
/*                       C  C# D  D# E  F  F# G  G# A  A# B  C' */
static const u8 fx_ratio[] = { 0, 1, 1, 2, 2, 3, 4, 4, 6, 6, 10, 8, 16 }; /* twice the frequency ratio */
static u32 stored_fx(u32 n) { return nibm(S.fx, n, sizeof fx_ratio - 1u); }
#define FX_PITCH 0x1ab4u /* white keys, except C = off */
#define TF 0x40012c00u /* TIMER0: filter */
#define TP 0x40000000u /* TIMER1: pitch */
static u32 carrier(u32 tim, u32 full, u32 t)
{
    u32 p = t / full, c = t ? t / (p + 1u) : full;
    M32(tim + 0x28u) = p;
    M32(tim + 0x2cu) = c - 1u;
    return t ? c : 0; /* zero means the stock carrier is back */
}
static u32 note_per(u32 n) { return (fx_per[n % 12u] << 1) >> (n / 12u); }
/* ---- ring modulation: TIMER15 (unused by stock) switches the gate, so the VCA, at a whole
 * multiple of the note. Every sideband is then a harmonic of the note. */
#define RT 0x40014400u
static const u8 ring_x[6] = { 2, 3, 4, 6, 8, 12 }; /* G G# A A# B C': only octaves and fifths */
static void ring(u32 ix)
{
    S.rg = 0; /* from here on the interrupt leaves the gate alone */
    M32(RT) = 0;
    if (ix < RING) return;
    M32(0x40021018u) |= 1u << 17;
    st_irq_on(21, 0, 0);
    carrier(RT, 0x10000u, note_per(S.cur) / (2u * ring_x[ix - RING]));
    M32(RT + 0x14u) = 1;
    M32(RT + 0x10u) = 0;
    M32(RT + 0x0cu) = 1;
    S.rg = 1;
    M32(RT) = 1;
}
static void ring_end(void) { if (S.rg) { ring(0); gate_off(); } }
void hk_ring(void) /* TIMER15 */
{
    M32(RT + 0x10u) = 0;
    if (!S.rg) return;
    if (GPIOB_OUT & 0x20u) gate_off(); else gate_on();
}
/* pitch CV = the last value from stock (note, bend) + v, at the current carrier */
static void pitch(int v)
{
    if (PCV != S.pset) S.pcv = (u16)PCV;
    u32 x = (u32)(S.pcv + v);
    PCV = S.pset = (u16)(S.psc ? x * S.psc / 0x41a0u : x);
}
static void fx_set(u32 n, u32 ix) /* after st_set_note, before cutoff() */
{
    if (!IS_MO || (!ix && !S.fsc && !S.psc)) return;
    if (S.vb && !S.psc) pitch(0);
    u32 t = ix ? 2u * note_per(n) / fx_ratio[ix] : 0;
    u32 pit = (FX_PITCH >> ix) & 1u;
    if (pit || S.psc) {
        S.psc = (u16)carrier(TP, 0x41a0u, pit ? t : 0);
        pitch(0);
        M32(TP + 0x14u) = 1;
    }
    if (pit) t = 0;
    if (t || S.fsc) {
        S.fsc = (u16)carrier(TF, 0x1a40u, t);
        cutoff(t != 0, 0);
        M32(TF + 0x14u) = 1;
    }
}

/* ---- punch: the first 4 to 12 ms of a note.
 * ACCENT level, bit 0: filter fully open for 4 ms; bit 1: accent on and the gate pulsing
 * for 12 ms, which pumps the accent capacitor. SLIDE level: start 1 or 2 octaves higher
 * (1, 2) or an octave lower (3), then fall to the note through the slide capacitor.
 * pt: 100 us steps since the start, 0 = idle */
#define P_CV 40u
#define P_END 120u
static int punch_cv(void) { return S.pt && S.pt <= P_CV; } /* filter and pitch are not the note's own */
static void punch_wait(void) { while (punch_cv()) ; }
static void punch(u32 n, u32 p)
{
    u32 b = p >> 2 & 3u;
    p &= 15u;
    if (!IS_MO || !p) return;
    S.pp = (u8)p; S.ppw = (u16)PWM; S.ppc = (u16)PCV;
    if (b) {
        n += b == 3 ? -12u : 12u * b;
        n = n < 12u ? 12u : n > 48u ? 48u : n;
        M32(0x48000028u) = 8; /* slide capacitor off: jump */
        n = ((volatile u16 *)0x20000c7cu)[n - 12u];
        PCV = S.psc ? n * S.psc / 0x41a0u : n;
    }
    S.pt = 1;
}
static void punch_tick(void) /* 100 us */
{
    u32 t = S.pt, a = S.pp & 3u, g = t % 20u;
    if (!t) return;
    if ((a & 1u) && t <= P_CV) PWM = t == P_CV ? S.ppw : S.fsc ? S.fsc : 0x1a3fu;
    if (t == P_CV && S.pp > 3u) { M32(0x48000018u) = 8; PCV = S.ppc; }
    if (a > 1u) {
        GPIOB_BC = 8;
        if (!S.rn && (PLAYING || S.aud)) { if (g == 10u) gate_off(); if (!g) gate_on(); }
    }
    if (t == P_END) { if (a > 1u && S.rvel != VEL_ACC) GPIOB_BOP = 8; t = (u32)-1; }
    S.pt = (u8)(t + 1u);
}

/* Cutoff over MIDI. [0] = value of a step without cutoff, then up to 8 controllers,
 * bit 7 = inverted (0 is open), 0xff = unused. The web installer rewrites these bytes. */
#define CC_MAX 8u
__attribute__((used)) const volatile u8 cc_cfg[1 + CC_MAX] = { 40, 74, 0x80 | 107, 40, 50, 69, 0xff, 0xff, 0xff };

struct tx { u32 pk[CC_MAX + 4u]; u8 din[(CC_MAX + 4u) * 3u]; u32 k; };
static void add(struct tx *t, u32 st, u32 a, u32 b)
{
    st |= OUT_CH & 15u;
    t->pk[t->k] = st >> 4 | st << 8 | a << 16 | b << 24;
    t->din[3u * t->k] = (u8)st; t->din[3u * t->k + 1u] = (u8)a; t->din[3u * t->k + 2u] = (u8)b;
    t->k++;
}
static void note_off(struct tx *t) { add(t, 0x80, NOTE_MIDI, 0x40); }
/* one USB transfer: a second one from the same interrupt would flush the first */
static void flush(struct tx *t) { if (t->k) { st_usb_tx(t->pk, t->k * 4u); st_din_tx(t->din, t->k * 3u); } }

static u32 cc_val(u32 v) { u32 b = cc_cfg[0] & 0x7fu; return b + (127u - b) * v / (127u * 16u); }
static void add_one(struct tx *t, u32 i, u32 v)
{
    u8 c = cc_cfg[i];
    if (c != 0xffu) add(t, 0xb0, c & 0x7fu, (c & 0x80u) ? 127u - v : v);
}
static void add_cc(struct tx *t, int on, u32 v)
{
    if (S.ci) { S.ci = 0; S.cc_last = 0xff; } /* a gradual update was half way */
    if (!on && !S.cc_on) return; /* nothing sent for patterns without cutoff */
    v = cc_val(v);
    if (S.cc_on && S.cc_last == v) { if (!on) S.cc_on = 0; return; }
    S.cc_on = on != 0;
    S.cc_last = (u8)v;
    for (u32 i = 1; i <= CC_MAX; i++) add_one(t, i, v);
}
static void both(int on, u32 v) { struct tx t; t.k = 0; cutoff(on, v); add_cc(&t, on, v); flush(&t); }

/* ---- hooks called in place of stock calls ---- */
/* ---- subdivisions: the gate is repeated from the 100 us interrupt ---- */
static u32 step_ticks(void)
{
    if (EXT_CLOCK) return S.meas ? S.meas : 1250u;
    u32 per = (M32(0x40002028u) + 1u) * (M32(0x4000202cu) + 1u);
    return per * (PAT[0x31] ? 8u : 6u) / 16800u;
}
static u32 rat_start(u8 ix, u32 dur)
{
    u32 n = ix < RING ? sub_n[ix] : 4u; /* ring: only the step position, in eighths */
    S.rn = 0; /* off while changing: the 100 us interrupt preempts this one */
    u32 old = S.ssub;
    S.ssub = ix;
    S.moff = S.mon = 0;
    S.racc = 0; S.redge = 0; S.grace = 100;
    S.rdur = (u16)(dur < 4u * n ? 4u * n : dur > 60000u ? 60000u : dur);
    if (ix < RING || !S.rg || old != ix) ring(ix); /* a tied step runs on without a new phase */
    S.rn = n > 1 ? (u8)n : 0;
    return n;
}
static void rat_stop(void) { S.rn = 0; ring(0); S.ssub = 0; S.moff = S.mon = 0; }
static int kind(u32 s) { return (M16(PAT_A + 0x36u) >> s & 1) ? 0 : (M16(PAT_A + 0x34u) >> s & 1) ? 2 : 1; }

/* ---- cutoff movement: slide to the next note, open or close, and an LFO ---- */
static u32 lfo_of(void) { return S.llfo ? S.llfo : S.lr; }
static void mv(u32 mode, u32 val, u32 next)
{
    u32 f = lev(val);
    S.mk = (u8)mode; S.mpos = 0; S.mlen = 1; S.mlast = 0;
    if (mode == 3 && !f) f = CUT_MAX;
    S.mfrom = (u8)f;
    S.mto = (u8)(mode == 1 ? lev(next) : mode == 2 ? CUT_MAX : 0);
    S.pon = val || mode || lfo_of();
}
static void mv_step(u32 n) /* note n starts at SEQ_STEP */
{
    u32 mode = bits(S.md, n, 2), len = PAT[0x32], s = SEQ_STEP & 15u, next = 0;
    if (len > 16u) len = 16;
    if (mode == 1) { /* slide wraps from the last note to the first */
        u32 cnt = 0;
        for (u32 i = 0; i < len; i++) if (kind(i) == 2) cnt++;
        next = nib(S.cut, n + 1u < cnt ? n + 1u : 0);
    }
    mv(mode, nib(S.cut, n), next);
    if (mode) while (++s < len && kind(s) == 1) S.mlen++;
}
static u32 mv_val(u32 ls, u32 pos, u32 dur) /* 0..80 in 1/16 */
{
    u32 v = S.mfrom * 16u, ix = S.ssub, r = lfo_of();
    if (pos > dur) pos = dur;
    if (S.mk) {
        u32 i, total;
        if (S.mk > 1 && ix && ix < RING) { /* one level per repeat */
            u32 n = sub_n[ix];
            i = !pos && !S.mpos ? 0 : S.mpos * n + (S.rn ? S.redge >> 1 : n - 1u);
            total = n * S.mlen - 1u;
        } else {
            i = S.mpos * dur + pos;
            total = S.mlen * dur;
        }
        u32 a = i >= total ? 256u : i * 256u / total;
        v = (u32)((int)v + ((int)S.mto - (int)S.mfrom) * (int)a / 16);
    }
    if (r) { /* triangle, starts closed at START and runs on under every note; a bar is 16 steps or 12 triplets */
        static const u8 dep[4] = { 40, 80, 20, 40 };
        u32 per = ((PAT[0x31] ? 12u : 16u) << (r - 1u)) * dur, p = (PLAYING ? ls * dur + pos : S.fp) % per * 512u / per;
        v += dep[S.lfo >> 2 & 3u] * 16u * (p > 256u ? 512u - p : p) / 256u;
    }
    return v > CUT_MAX * 16u ? CUT_MAX * 16u : v;
}
static int usb_ok(void) { return USB_FREE || M8(M32(0x20000574u) + 0xdu) != 3; }
static void mv_tick(void) /* main loop, about every ms; runs masked */
{
    if (punch_cv()) return;
    u32 p = S.since, ls = S.lstep, d = step_ticks();
    if (S.vb) { /* one cycle per step, starts at the note itself */
        u32 a = (p % d * 1024u / d + 256u) & 1023u;
        pitch(((int)(a < 512u ? a : 1024u - a) - 256) / VIB_DEPTH);
    } else if (S.psc && PCV != S.pset) pitch(0); /* pitch bend moved the oscillator */
    if (!S.mk && !lfo_of()) return;
    if (S.aud) { p %= d; if (S.mk > 1 && S.ssub) p = S.redge ? p | 1u : 0; }
    u32 v = mv_val(ls, p, d);
    cutoff(1, v);
    /* MIDI: one controller at a time, so a note never waits for more than one message */
    if (++S.cw < 6 || !usb_ok()) return;
    if (!S.ci) {
        S.cv = (u8)cc_val(v);
        if (S.cc_on && S.cv == S.cc_last) return;
        S.ci = 1; S.cc_on = 1;
    }
    struct tx t; t.k = 0;
    while (S.ci <= CC_MAX && !(t.k && cc_cfg[S.ci] != 0xffu)) add_one(&t, S.ci++, S.cv); /* one, and skip the unused */
    flush(&t);
    S.cw = 0;
    if (S.ci > CC_MAX) { S.ci = 0; S.cc_last = S.cv; }
}

/* In the 12-slot burst, fire at 0, 4, 7, 9, 10, 11: intervals 4/3/2/1/1.
 * Ordinary ratchets retain every slot. The first attack is made by stock. */
static int pulse(u32 e) { return S.hit != 10u || ((0xe91u >> (e >> 1)) & 1u); }
static void rat_tick(void)
{
    u32 n = S.rn;
    if (!n) return;
    if (S.grace) S.grace--;
    if (!PLAYING && !S.aud && !S.grace) { S.rn = 0; ring_end(); return; }
    /* In phase units of 1/4 of a repeat: 1 high, 3 low. Ring keeps its
     * original eight equal timing slots and the hardware oscillator's 50% duty. */
    u32 d = S.rdur * (S.ssub >= RING ? 2u : S.redge & 1u ? 3u : 1u);
    if ((S.racc += 4u * n) < d) return;
    S.racc -= d;
    u32 e = S.redge + 1u;
    if (e >= 2u * n) {
        if (!S.aud && !S.rg) { S.rn = 0; return; }
        e = 0;
    }
    S.redge = (u8)e;
    if (S.ssub >= RING) { /* silent for the last eighth unless sliding or tied */
        if (e == 7 && !S.aud && !SEQ_SLIDE && st_step_kind(SEQ_STEP) != 1) { S.rn = 0; ring_end(); }
    } else if (pulse(e)) {
        if (e & 1u) {
            if (e == 2u * n - 1u && SEQ_SLIDE && !S.aud) return;
            gate_off(); S.moff = 1;
        } else { gate_on(); S.mon = 1; }
    }
}
void hk_fast(void) /* TIMER14, 100 us, highest priority: no MIDI from here */
{
    S.fp++;
    if (S.since < 60000u) S.since++;
    punch_tick();
    rat_tick();
    st_fast();
}
static u32 mask_seq(void) { u32 o; __asm volatile("mrs %0, basepri\n msr basepri, %1\n isb" : "=&r"(o) : "r"(0x40u) : "memory"); return o; }
static void unmask(u32 o) { __asm volatile("msr basepri, %0" :: "r"(o) : "memory"); }
void hk_main(void) /* main loop: MIDI for the repeats */
{
    if ((S.moff || S.mon) && usb_ok()) {
        struct tx t; t.k = 0;
        u32 o = mask_seq(); /* the step interrupt must not cut into a message */
        if (LEG_FLAG) { note_off(&t); NOTE_MIDI = LEG_MIDI; NOTE_ON = 1; LEG_FLAG = 0; }
        if (S.moff && NOTE_ON) { note_off(&t); NOTE_ON = 0; }
        S.moff = 0;
        if (S.mon && (PLAYING || S.aud)) {
            if (NOTE_ON) note_off(&t);
            if (S.mk > 1 && S.ssub <= SUB_CC_MAX) {
                u32 v = mv_val(S.lstep, 1, step_ticks());
                cutoff(1, v); add_cc(&t, 1, v);
            }
            add(&t, 0x90, S.rnote, S.rvel);
            NOTE_MIDI = S.rnote; NOTE_VEL = S.rvel; NOTE_ON = 1;
        }
        S.mon = 0;
        flush(&t);
        unmask(o);
    }
    if ((PLAYING || S.aud) && (u16)(S.since - S.mlast) >= 10u) {
        u32 o = mask_seq();
        S.mlast = S.since;
        mv_tick();
        unmask(o);
    }
    st_main();
}
void hk_half(void) /* replaces 0x08007ca4: half-step gate and note off */
{
    if (!S.ssub && st_step_kind(SEQ_STEP) != 1 && !SEQ_SLIDE) {
        gate_off();
        if (NOTE_ON) st_note_off(NOTE_MIDI);
    }
    st_trig_tail();
}
static u8 sub_of(u32 n)
{
    /* C# leaves the held white/own subdivision alone; the other hits override
     * it for one step. The white key remains independently held underneath. */
    if (S.hit >= 7u) return S.hit - 5u; /* as sub_key */
    return S.psub ? S.psub - 1u : subix(S.sub, n);
}
static u32 fx_of(u32 n) { return S.live ? S.live - 1u : stored_fx(n); }
void hk_step_end(void) /* end of every step, before the step counter moves on */
{
    int k = kind(SEQ_STEP & 15u);
    S.meas = S.since; S.since = 0; S.mlast = 0;
    S.lstep = S.lstep >= 191u ? 0 : S.lstep + 1u; /* whole number of LFO periods */
    if (k == 0) { /* rest: a pending note off still goes out */
        S.rn = 0; ring_end(); S.con = 0; S.ssub = S.hit = 0;
        if (S.mk) { S.mk = 0; S.mfrom = S.mto; }
    } else if (k == 2) {
        S.con = 1;
        rat_start(sub_of(S.cn), step_ticks());
    } else if (S.mpos < 15u) { /* tied step: keep repeating */
        S.mpos++;
        u32 ix = S.ssub;
        if (S.hit) { S.hit = 0; ix = sub_of(S.cn); }
        if (S.ssub || ix) {
            rat_start((u8)ix, step_ticks());
            if (!S.rg) gate_on();
            S.mon = ix < RING && (ix || !NOTE_ON);
        }
    }
    st_trig_tail();
}

/* the internal voice has already been triggered here, so its timing is unchanged */
static void note_out(u32 n, u32 vel, int leg)
{
    struct tx t; t.k = 0;
    S.moff = S.mon = 0;
    if (!leg && NOTE_ON) note_off(&t); /* last repeat still open */
    add_cc(&t, S.pon, S.pv);
    n = (n + 12u) & 0x7fu;
    add(&t, 0x90, n, vel);
    S.rnote = (u8)n; S.rvel = (u8)vel;
    if (leg) { LEG_MIDI = (u8)n; LEG_FLAG = 1; } else { NOTE_MIDI = (u8)n; NOTE_ON = 1; }
    NOTE_VEL = (u8)vel;
    flush(&t);
}
void hk_note_on(u32 n, u32 vel) { note_out(n, vel, 0); }
void hk_note_leg(u32 n, u32 vel) { note_out(n, vel, NOTE_ON != 0); }
void hk_first_on(u32 n, u32 vel)
{
    note_out(n, vel, 0);
    S.since = 0; S.meas = 0; S.mlast = 0;
    S.con = 1;
    u32 d = step_ticks(); /* the first step starts with a clock tick already spent */
    if (!EXT_CLOCK) { S.since = (u16)(d / (PAT[0x31] ? 8u : 6u)); d -= S.since; }
    rat_start(sub_of(0), d);
}
void hk_boot(void)            /* main(): before any EEPROM access */
{
    zero((volatile u8 *)&S, sizeof(struct st));
    st_gpio_init();
}
/* ---- punch-in: change under the sounding note, now and again on release ---- */
static void fx_now(void)
{
    if (!PLAYING || !S.cur) return;
    punch_wait();
    fx_set(S.cur, 0);
    fx_set(S.cur, fx_of(S.cn));
    cutoff(S.pon, mv_val(S.lstep, S.since, step_ticks()));
}
static void sub_now(void) /* falls in with the running step, as if it had started with it */
{
    if (!PLAYING || !S.con) return;
    u32 d = step_ticks(), p = S.since, ix = sub_of(S.cn);
    int hold = SEQ_SLIDE || st_step_kind(SEQ_STEP) == 1, on;
    rat_stop();
    u32 n = rat_start((u8)ix, d);
    d = S.rdur;
    if (p >= d) p = d - 1u;
    u32 phase = p * 4u * n, q = phase / d, e;
    if (!ix || ix >= RING) { e = q >> 1; q = e * 2u; }
    else { e = (q >> 2) * 2u + ((q & 3u) != 0); q = (e >> 1) * 4u + (e & 1u); }
    S.racc = phase - q * d;
    S.redge = (u8)e;
    if (ix >= RING) on = e < 7u || hold;
    else on = !(e & 1u) || (e == 2u * n - 1u && hold);
    if (on) {
        gate_on();
        S.mon = !NOTE_ON;
    } else {
        if (ix >= RING) { ring(0); S.rn = 0; }
        gate_off();
        S.moff = NOTE_ON != 0;
    }
}
static void lfo_in(u8 on) /* DOWN + UP + C#: LFO of 1 bar on every note */
{
    u32 o = mask_seq();
    S.llfo = on;
    S.pon |= on;
    fx_now();
    unmask(o);
}
static void fx_in(u32 id, int up) /* id 0 = released */
{
    u32 o = mask_seq(), v = id - 4u;
    if (up) {
        S.pku = (u8)id; S.psub = id ? sub_key(v) + 1u : 0; /* black keys: see live_down */
        if (S.hit < 7u) sub_now();
    } else { S.pkd = (u8)id; S.live = id ? (u8)(v + 1u) : 0; fx_now(); }
    unmask(o);
}
static void play(u32 note, u32 n, u32 ls)
{
    punch_wait();
    S.rn = 0; /* the previous step must not fire into the new hit */
    if (S.rg) ring(0); /* slide out of a ring: stock sets the gate right after this */
    S.cur = (u8)note; S.cn = (u8)n;
    S.vb = (u8)bits(S.vib, n, 1);
    S.lr = (u8)bits(S.lf, n, 2);
    mv_step(n);
    S.pv = (u16)mv_val(ls, 0, step_ticks());
    st_set_note(note);
    fx_set(note, fx_of(n));
    cutoff(S.pon, S.pv);
    S.hit = S.queued; S.queued = 0;
    u32 p = S.pin ? S.pin : bits(S.pu, n, 4);
    if (S.hit == 5u || S.hit == 12u) p |= 1u; /* filter snap / harmonic punch */
    if (S.hit == 14u) p = (p & 3u) | 5u;    /* octave dive with filter snap */
    punch(note, p);
}
void hk_step_note(u32 note) { play(note, SEQ_NOTE, S.lstep + 1u); } /* step player; the step counts from hk_step_end */
void hk_first_note(u32 note) { S.lstep = 0; S.fp = 0; play(note, 0, 0); }     /* START */
static u8 check(const u8 *e, u32 n) { u8 x = 0x5a; while (n--) x ^= *e++; return x; }
/* vib and punch fill the record, so their check is in the 4 free bits of lfo (0 = older version) */
static u8 mark(const u8 *e) { u32 x = check(e + 22, 10); return (u8)((x ^ x << 4) | 0x80u) & 0xf0u; }
void hk_load(u32 addr, u8 *dst, u32 len) /* working pattern reload */
{
    st_ee_read(addr, dst, len);
    st_ee_read(addr + 0x38u, (u8 *)S.cut, 8);
    u8 e[EXT_LEN];
    st_ee_read(EXT_EE + (addr >> 1), e, EXT_LEN);
    if (check(e, 21) != e[21]) zero(e, 21);
    if (mark(e) != (e[20] & 0xf0u)) {
        if ((e[20] & 0xf0u) || check(e + 22, 2) != e[24]) zero(e + 22, 2);
        zero(e + 24, 8);
    }
    copy(S.sub, e, EXT_LEN);
    st_ee_read(LF_EE + (addr >> 3), e, 5);
    if (check(e, 4) != e[4]) for (u32 i = 0; i < 4; i++) e[i] = (S.lfo & 3u) * 0x55u; /* older version: every note */
    copy(S.lf, e, 4);
}
static void ee_put(u32 addr, const u8 *b, u32 len) { st_ee_raw(0xa0, addr, b, len); st_delay(5); }
static void wipe(void) { zero(S.cut, 8); zero(S.sub, ALL_LEN); }
void hk_ee_write(u32 addr, const u8 *src, u32 len) /* replaces 0x08003b06 */
{
    addr &= 0xffffu;
    ee_put(addr, src, len);
    if (len != 0x38u || addr >= 0x1000u || (addr & 0x3fu)) return;
    u8 b[16 + ALL_LEN + 1u], *e = b + 16; /* cut, clip, sub.. as in struct st */
    zero(b, sizeof b);
    if ((u32)src == CLIP_A) { copy(S.cut, S.clip, 8); copy(S.sub, S.clipext, ALL_LEN); }
    else if ((u32)src != PAT_A) goto out;
    else if (M32(PAT_A + 0x34u) == 0xffff0000u) wipe(); /* cleared */
    copy(b, S.cut, 16 + ALL_LEN);
out:
    e[20] = (e[20] & 15u) | mark(e);
    e[21] = check(e, 21);
    ee_put(addr + 0x38u, b, 8);
    ee_put(EXT_EE + (addr >> 1), e, EXT_LEN);
    e[36] = check(e + 32, 4);
    ee_put(LF_EE + (addr >> 3), e + 32, 5);
}
void hk_rand(void)
{
    if (!UI && MODE == 3 && !TAP && !PLAYING) wipe();
    st_rand();
}
void hk_copy(void)
{
    st_copy();
    if (FN_HELD) { copy(S.clip, S.cut, 8); copy(S.clipext, S.sub, ALL_LEN); }
}

/* ---- step entry ----
 * semi, oct, acc, slide, val, nsub, nfx, nmode, nvib and len describe the note being held or,
 * once released, the last one entered, so both are edited and heard by the same code. */
static int held(u32 id) { return KEY(id) >= 3; }
static u32 note(void)
{
    int n = 24 + S.semi + 12 * S.oct;
    return n < 12 ? 12 : n > 48 ? 48 : (u32)n;
}
static void prev_cut(void) /* preview: a slide has no next note yet and holds */
{
    mv(S.nmode, S.val, S.val);
    both(S.pon, mv_val(0, 0, step_ticks()));
}
static void sound(void)
{
    u32 n = note(), vel = S.acc ? VEL_ACC : VEL_NORM;
    punch_wait();
    S.vb = S.nvib;
    S.lr = S.nlfo;
    rat_stop();
    if (S.aud) { st_note_off(S.rnote); if (S.nsub) gate_off(); }
    st_set_note(n);
    fx_set(n, S.nfx);
    st_gate_on(0x19);
    if (S.acc) GPIOB_BC = 8; else GPIOB_BOP = 8;
    S.since = 0; S.cur = (u8)n;
    prev_cut();
    st_note_on(n, vel);
    S.rnote = (u8)(n + 12u); S.rvel = (u8)vel;
    S.aud = 1; S.rel = 0;
    punch(n, S.npu);
    if (S.nsub) rat_start(S.nsub, step_ticks()); /* preview keeps repeating */
}
static void quiet(void) { S.queued = S.hit = 0; punch_wait(); if (S.vb) pitch(0); S.vb = 0; fx_set(0, 0); S.mk = 0; S.mfrom = 0; S.lstep = 0; both(0, 0); }
static void aud_off(void)
{
    if (!S.aud) return;
    rat_stop();
    S.aud = 0;
    st_all_off();
    st_note_off(S.rnote);
    quiet();
}
/* every input is heard: after the key is released the note lasts as long as it will in the
 * pattern, at the current tempo */
static void aud_tick(void)
{
    if (!S.aud || !S.rel) return;
    u32 d = step_ticks(), t = S.len * d;
    if (!S.ssub) t -= d / 2u;
    if (S.since >= (t > 59999u ? 59999u : t)) aud_off();
}
/* Store / recall / initialise the same seven packed note attributes.
 * Descriptors use byte offsets, with width and valid maximum in one byte.
 * This keeps NEXT, undo, and editing on one implementation. */
#define A(p,v,w,m) { offsetof(struct st,p), offsetof(struct st,v), ((w)<<4)|(m) }
static const u8 attrs[][3] = {
    A(cut,val,4,13), A(sub,nsub,4,11), A(fx,nfx,4,sizeof fx_ratio-1u),
    A(vib,nvib,1,1), A(pu,npu,4,15), A(lf,nlfo,2,3), A(md,nmode,2,3)
};
#undef A
static __attribute__((noinline,noclone)) void note_attrs(u32 n, int mode)
{
    volatile u8 *base = (volatile u8 *)&S;
    for (u32 i = 0; i < sizeof attrs / sizeof attrs[0]; i++) {
        const u8 *a = attrs[i];
        volatile u8 *v = base + a[1];
        u32 w = a[2] >> 4;
        if (mode == 2) *v = 0;
        else if (mode) put(base + a[0], n, w, *v);
        else {
            u32 x = bits(base + a[0], n, w);
            *v = (u8)(x <= (a[2] & 15u) ? x : 0);
        }
    }
}
static void blank(void) { S.oct = 0; S.acc = S.slide = 0; note_attrs(0, 2); S.len = 1; }
static void store(u32 n)
{
    PAT[1 + n] = (u8)(note() | (S.semi == 12 ? 0x80u : 0)); /* stock marks the high C key */
    PAT[0x11 + n] = S.acc;
    PAT[0x21 + n] = S.slide;
    note_attrs(n, 1);
    DIRTY = 1;
}
static void recall(u32 n) /* after BACK: the note before it is the last one now */
{
    u32 k = PAT[1 + n], p = S.pos;
    S.semi = (k & 0x80u) ? 12 : (k & 0x7fu) % 12u;
    S.oct = (signed char)((int)((k & 0x7fu) - S.semi) / 12 - 2);
    S.acc = PAT[0x11 + n];
    S.slide = PAT[0x21 + n];
    note_attrs(n, 0);
    S.len = 1;
    while (p) {
        int step = kind(--p);
        if (step == 2) break;
        if (step == 1) S.len++;
    }
}
static void edited(void) /* hear it; a released note is already in the pattern */
{
    if (!S.open) { if (!S.nidx) return; store(S.nidx - 1u); }
    sound();
}
static void set_cut(int v) /* a held note only moves the filter */
{
    S.val = (u8)(v < 1 ? 1 : v > 13 ? 13 : v);
    if (S.open) prev_cut(); else edited();
}
/* FUNCTION + ACCENT: LFO of this note. FUNCTION + TIME: depth, for the whole pattern */
static void set_lfo(u32 rate)
{
    if (rate) { if (!S.open && !S.nidx) return; S.nlfo = (S.nlfo + 1u) & 3u; }
    else S.lfo = (S.lfo & 8u) ? S.lfo & 3u : S.lfo + 4u;
    DIRTY = 1;
    if (!S.lshow) S.lshow = 1;
    edited();
}
static void begin(void)
{
    if (!S.fresh) return;
    for (u32 i = 0; i < 16; i++) { PAT[1 + i] = 0x18; PAT[0x11 + i] = 0; PAT[0x21 + i] = 0; }
    PAT[0] = 0;
    M32(PAT_A + 0x34u) = 0xffff0000u; /* no notes, only rests */
    wipe();
    S.fresh = S.pos = S.nidx = 0;
}
static void set_step(u32 pos, int k)
{
    /* One word holds both masks: notes in the low half, rests in the high half. */
    u32 b = 1u << pos, masks = M32(PAT_A + 0x34u) & ~(b | (b << 16));
    if (k == 2) masks |= b;
    if (k == 0) masks |= b << 16;
    M32(PAT_A + 0x34u) = masks;
    PAT[0x32] = S.pos ? S.pos : 1;
    DIRTY = 1;
}
static void step(int k) { set_step(S.pos++, k); }
static u32 room(void) { return S.fresh ? 16u : 16u - S.pos; }
static void commit(void)
{
    if (!S.open) return;
    S.open = 0;
    S.rel = 1;
    begin();
    store(S.nidx & 15u);
    S.nidx++;
    step(2);
    for (u32 i = 1; i < S.len && room(); i++) step(1);
}
static void undo(void)
{
    if (!S.pos) return;
    int k = kind(--S.pos);
    set_step(S.pos, 0);
    if (k == 1 && S.len > 1) S.len--;
    if (k == 2 && S.nidx && --S.nidx) recall(S.nidx - 1u);
}
static void fake(u32 id) /* run a stock key press and release */
{
    KEY(id) = 3; st_dispatch();
    KEY(id) = 1; st_dispatch();
    KEY(id) = 0;
}
static void leave(void)
{
    commit();
    aud_off();
    S.in = 0;
    u8 k = KEY(K_FN);
    FN_COMBO = 0;
    fake(K_FN);               /* stock "normal mode" */
    KEY(K_FN) = k;
    st_save();                /* now, instead of up to a second later */
}

static void tie(void) { if (S.len < room()) S.len++; sound(); }
static void rest(void) { aud_off(); if (room()) { begin(); step(0); } }
/* punch p with the level of the held button changed: C off, D, E, F and up */
static u8 level(u32 p, u32 semi)
{
    semi = (semi + 1u) >> 1;
    if (semi > 3u) semi = 3;
    S.amark = 0;
    return (u8)(held(K_ACC) ? (p & 0x8cu) | semi : (p & 0x83u) | semi << 2);
}
static int down(u32 id)
{
    if (id != K_TIME) S.tm_state = TIME_IDLE; /* another key cancels the TIME gesture */
    int fn = held(K_FN);
    if (fn && id == K_ACC) { set_lfo(1); return 1; }
    if (fn && id == K_TIME) { set_lfo(0); return 1; }
    S.lshow = 0;
    if (fn && id == K_SLIDE) { /* cutoff movement: none, slide, open, close */
        S.nmode = (S.nmode + 1u) & 3u;
        edited();
        return 1;
    }
    if (id >= 4 && id <= 16) {
        u8 semi = (u8)(id - 4u);
        if (fn) { set_cut(semi + 1); return 1; }
        if (held(K_UP)) { /* UP (0 / triplet) + key: subdivision */
            S.oct_key = 0;
            if (semi != 1u) { S.nsub = (u8)sub_key(semi); edited(); }
            return 1;
        }
        if (held(K_DOWN)) { /* DOWN + key: effect */
            S.oct_key = 0;
            if (S.fresh && !S.open) { blank(); S.semi = 0; S.nfx = semi; sound(); } /* nothing entered yet: only listen */
            else { S.nfx = semi; edited(); }
            return 1;
        }
        if (held(K_ACC) || held(K_SLIDE)) { S.npu = level(S.npu, semi); edited(); return 1; } /* punch */
        commit();
        if (!room()) return 1;
        begin();
        S.open = 1; S.key = (u8)id; S.semi = semi;
        blank();
        sound();
        return 1;
    }
    switch (id) {
    case K_DOWN: case K_UP: {
        int d = id == K_UP ? 1 : -1;
        S.oct_key = 0;
        if (!fn && KEY(K_DOWN + K_UP - id) > 3) { /* DOWN and UP together: vibrato */
            S.nvib ^= 1;
            edited();
            return 1;
        }
        if (fn) { set_cut(S.val ? S.val + d : S.semi + 1); return 1; }
        S.oct_key = (u8)id; /* octave on release, unless used with a key */
        return 1;
    }
    case K_ACC: case K_SLIDE: S.amark = (u8)id; return S.open || !S.fresh; /* on / off at release, unless used with a key */
    case K_TIME: case K_WRITE: /* held note: tie; TIME: rest/slide; NEXT: clone last note */
        if (S.open) { tie(); return 1; }
        if (id == K_TIME) { S.tm_state = TIME_PRESSED; S.tm_n = 0; return 1; }
        if (S.fresh) return 0;
        if (!S.nidx) rest();
        else if (room()) {
            /* The edit fields already describe the last note. Commit them
             * as a new independent step, not a tie; leave them ready to edit. */
            S.len = S.open = 1;
            commit();
            sound();
        }
        return 1;
    case K_BACK:  if (S.open) return 1; if (S.fresh) return 0; undo(); if (S.pos && S.nidx && kind(S.pos - 1u)) sound(); else aud_off(); return 1;
    case K_PITCH: leave(); return 1;
    case K_START: leave(); return 0;
    default:      return 1; /* neither FUNCTION nor CLEAR leaves step entry */
    }
}
static void up(u32 id)
{
    if (S.open) { if (id == S.key) commit(); }
    else if (id >= 4) S.rel = 1; /* end of preview, see aud_tick */
    if (S.open && id == S.amark) { if (id == K_ACC) S.acc ^= 1; else S.slide ^= 1; sound(); }
    if (S.oct_key && id == S.oct_key) {
        int oct = S.oct + (id == K_UP ? 1 : -1);
        S.oct_key = 0;
        if (S.open && oct >= -1 && oct <= 1) { S.oct = (signed char)oct; sound(); }
    }
    if (id == K_TIME) {
        if (S.tm_state == TIME_PRESSED) rest();
        S.tm_state = TIME_IDLE;
    }
}
static void leds(void)
{
    u32 w = LEDS & ~(KEYS_LED | 0x368u);
    int fn = held(K_FN);
    if (S.open || S.nidx) { /* FUNCTION / UP held: show the chosen cutoff / subdivision key */
        if (fn) { if (S.val && !S.lshow) w |= 0x400000u >> (S.val - 1u); w |= (0x20100200u >> (8u * S.nmode) & 0xffu) << 4; }
        else if (held(K_DOWN)) w |= 0x400000u >> S.nfx;
        else if (held(K_UP)) w |= 0x400000u >> (S.nsub ? S.nsub + 1u : 0);
        else if (S.open) w |= 0x400000u >> S.semi;
    }
    if (S.lshow && fn) { /* LFO: rate on C D E F, depth on G A B */
        static const u8 rk[4] = { 0, 2, 4, 5 }, dk[4] = { 9, 11, 7, 9 };
        w |= 0x400000u >> rk[S.nlfo] | 0x400000u >> dk[S.lfo >> 2 & 3u] | (S.nlfo ? 0x40u : 0);
    } else if (S.open && !fn) {
        if (S.acc) w |= 0x40;
        if (S.slide) w |= 0x20;
        if (S.val) w |= 8;
        if (S.oct > 0) w |= 0x100;
        if (S.oct < 0) w |= 0x200;
        if (S.nvib) w |= 0x300;
    } else if (S.tm_state == TIME_LONG && S.nidx && S.slide) w |= 0x20; /* show the slide */
    LEDS = w;
}

/* outside step entry: DOWN / UP + key, and while playing ACCENT / SLIDE = punch on every note */
static int live_down(u32 id, int lv)
{
    if (id - 4u < 13u) {
        if (lv == 1 && id == 5 && held(K_UP)) lfo_in(1);
        else if (lv == 2 && (BLACK_KEYS >> (id - 4u) & 1u)) { if (PLAYING) S.queued = (u8)id; }
        else if (lv) fx_in(id, lv == 2);
        else if (S.pin) S.pin = level(S.pin, id - 4u);
        else return 0;
    } else {
        if (!PLAYING || (id != K_ACC && id != K_SLIDE)) return 0;
        S.pin |= id == K_ACC ? 0x83u : 0x84u;
        S.amark = (u8)id; S.tm_n = 0;
    }
    return 1;
}
static void live_up(u32 id)
{
    if (id != K_ACC && id != K_SLIDE) return;
    S.pin = held(K_ACC + K_SLIDE - id) ? S.pin & (id == K_ACC ? 0x8cu : 0x83u) : 0;
    if (S.amark == id && S.tm_n < 30) fake(id); /* short tap: section A / B as usual */
}

void hk_dispatch(void) /* every key scan, between stock scan and stock dispatch */
{
    int on = UI == 1 && MODE == 3 && !PLAYING && !TAP;
    if (!on) {
        if (S.in) { S.in = 0; S.open = 0; aud_off(); }
        if (!PLAYING) { S.con = 0; quiet(); }
    } else if (!S.in) {
        S.in = S.fresh = 1;
        S.live = S.psub = S.pkd = S.pku = S.pin = S.llfo = 0;
        S.open = S.pos = S.nidx = S.tm_state = 0;
    }
    /* DOWN or UP + key outside step entry: punch-in, on while the key is held */
    int ok = !(S.in || UI || TAP || held(K_FN)), lv = !ok ? 0 : held(K_DOWN) ? 1 : held(K_UP) ? 2 : 0;
    u8 show = (u8)(lv ? lv : ok && PLAYING ? 4 : 0);
    /* Restore the underlying keyboard selection immediately on leaving
     * an overlay, even if stock has not reached its next display refresh. */
    if (show && !S.held) S.ledsv = LEDS & KEYS_LED;
    if (!show && S.held) LEDS = (LEDS & ~KEYS_LED) | S.ledsv;
    S.held = show;
    if (S.tm_n < 1000) S.tm_n++;
    int ev = 0;
    for (u32 id = 0; id < 24; id++) {
        u8 s = KEY(id);
        u32 bit = 1u << id;
        if (s == 3) {
            S.own &= ~bit;
            ev = 1;
            if (S.in ? down(id) : ok && live_down(id, lv)) { S.own |= bit; if (KEY(id) == 3) KEY(id) = 4; }
        } else if (S.own & bit) {
            if (s == 1) {
                KEY(id) = 0; S.own &= ~bit; ev = 1;
                if (id == S.pkd) fx_in(0, 0);
                if (id == S.pku) fx_in(0, 1);
                if (id == 5 && S.llfo) lfo_in(0);
                if (S.in) up(id);
                else live_up(id);
            }
            else if (s == 5) KEY(id) = 6;
        }
    }
    if (S.in) {
        aud_tick();
        if (S.tm_state == TIME_PRESSED && S.tm_n >= 80) { /* 400 ms */
            S.tm_state = TIME_LONG; /* slide of the last note on/off */
            if (S.nidx) { S.slide ^= 1; ev = 1; edited(); }
        }
    }
    if (S.in && S.fresh && !S.open) { /* stock lights, except while the LFO is being set */
        if (S.lshow && held(K_FN)) { if (S.lshow == 1) { S.ledsv = LEDS; S.lshow = 2; } leds(); }
        else if (S.lshow == 2) { LEDS = S.ledsv; S.lshow = 0; }
    } else if (S.in && (ev || S.open)) leds();
    st_dispatch();
}

/* Stock recomputes pattern LEDs every 20 ms, after key dispatch. Hook the
 * last status-lamp update, before its LED comparison and physical latch.
 * Use the fresh stock word, so the status lamps and STOP restore normally. */
void hk_led(void)
{
    st_led_status();
    u32 lv = S.held;
    if (lv) {
        u32 k = lv == 1 ? S.pkd : lv == 2 ? (S.queued ? S.queued : S.hit ? S.hit : S.pku) : S.con ? 4u + S.cur % 12u : 0;
        if (lv == 4 && k == 4 && S.cur >= 36) k = 16;
        LEDS = (LEDS & ~KEYS_LED) | (k ? 0x400000u >> (k - 4u) : 0);
    }
}
