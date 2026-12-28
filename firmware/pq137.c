/* plieuwski sequencer add-on for the TD-3 / TD-3-MO 1.3.7 application.
 * Lives in free flash behind the stock image; stock code is reached by address.
 * SPDX-License-Identifier: MIT */
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef volatile uint32_t v32;
#define M8(a)  (*(volatile u8 *)(a))
#define M16(a) (*(volatile u16 *)(a))
#define M32(a) (*(v32 *)(a))
/* stock functions */
extern void st_dispatch(void);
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
/* direct calls into the stock code: shorter than a call through an address table */
#define AT(name, addr) __asm(".thumb_set " #name ", " #addr "\n .type " #name ", %function\n .global " #name);
AT(st_dispatch, 0x08004fd9)
AT(st_ee_raw, 0x08004995)
AT(st_delay, 0x080034d9)
AT(st_ee_read, 0x08003ae9)
AT(st_set_note, 0x0800767d)
AT(st_gate_on, 0x0800427d)
AT(st_all_off, 0x080041a9)
AT(st_note_on, 0x08007e05)
AT(st_note_off, 0x08007d91)
AT(st_rand, 0x080076fd)
AT(st_copy, 0x08003061)
AT(st_usb_tx, 0x080099c1)
AT(st_din_tx, 0x08009dd5)
AT(st_save, 0x080039fd)
AT(st_step_kind, 0x08004361)
AT(st_trig_tail, 0x08006171)
AT(st_fast, 0x080083dd)
AT(st_main, 0x080067c1)
AT(st_irq_on, 0x0800b569)
AT(st_gpio_init, 0x080040e5)
/* stock state */
#define KEY(id)   M8(0x20000b24u + (id) * 8u)
#define UI        M8(0x20000364u)
#define FN_COMBO  M32(0x20000368u)
#define FN_HELD   M32(0x20000378u)
#define LEDS      M32(0x20000398u)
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
#define EXT1    21u       /* bytes under the first check */
#define EXT_LEN 30u       /* first check and punch included; the punch check follows */
#define RING 6u           /* subdivision index from which the gate runs at a multiple of the note (G) */
#define SUB_MIDI_MAX 12u /* more repeats than this go out as one MIDI note */
#define VEL_ACC 125u  /* also set in build.py: accent >= 120 for the MB33 II */
#define VEL_NORM 63u  /* also set in build.py: < 64 for Avalon and Devil Fish */
enum { K_CLEAR = 0, K_START = 1, K_PITCH = 2, K_FN = 3, K_DOWN = 17, K_UP = 18, K_ACC = 19, K_TIME = 20, K_SLIDE = 21, K_BACK = 22, K_WRITE = 23 };

struct st {
    /* the 32 most used bytes first: short instructions, flash is nearly full */
    volatile u8 open, nidx, fresh, ci, pos, aud, in, val, ssub, lshow, mk, lstep, rg, rn, nmode, mon,
        tm_down, tm_long, rat, moff, applied, cc_on, mpos, live, livep, cur, semi, acc, nsub, cc_last, upmark, nfx;
    /* live, livep: effect over the whole pattern (active, chosen); cur: sounding note; rg: ring modulation on */
    /* from here 0x20001a40 */
    u8 cut[8], clip[8];       /* 16 nibbles each: 0/14/15 none, 1..13 value */
    /* EXT_LEN bytes in this order, also in the EEPROM */
    u8 sub[8];                /* repeats per note, packed like cut, index into sub_n */
    u8 fx[8];                 /* effect per note, index into fx_num */
    u8 md[4];                 /* movement per note, 2 bits: none, slide, open, close */
    u8 lfo;                   /* bits 0-1 rate, bits 2-3 depth */
    u8 chk;
    u8 pu[8];                 /* punch per note: bits 0-1 ACCENT level, bits 2-3 SLIDE level */
    u8 clipext[EXT_LEN];
    u32 own;
    u16 tm_n, pwm_base;
    u8 key, slide, len;
    u8 midi;
    signed char oct;
    u8 pad;
    volatile u8 redge, rnote, rvel, grace;
    volatile u16 rdur, since, meas;
    volatile u32 racc;
    /* modulation and effects */
    u8 mfrom, mto, mlen, pon, cv, cw, dnmark, fxix;
    u16 pv, mlast, fsc, psc, pcv, pset;
    u32 ledsv;
    u8 held;
    u8 npu, pin, np, pp, amark; /* punch: open step, held while playing, next, running; key without a use yet */
    volatile u8 pt;             /* 100 us steps since the punch started, 0 = idle */
    u16 ppw, ppc;
};
extern volatile struct st S; /* pq.ld: 0x20001a20, from the stock stack top up (the stack only grows down) */

static u8 raw(const volatile u8 *c, u32 i)
{
    u8 b = c[(i & 15u) >> 1];
    return (i & 1u) ? b >> 4 : b & 15u;
}
static u8 nib(const volatile u8 *c, u32 i) { u8 b = raw(c, i); return b > 13u ? 0 : b; }
static void zero(volatile u8 *p, u32 n) { while (n--) *p++ = 0; }
static void copy(volatile u8 *d, const volatile u8 *s, u32 n) { while (n--) *d++ = *s++; }

static const u8 sub_n[11] = { 1, 2, 3, 4, 8, 12, 16, 16, 16, 16, 16 }; /* from RING on: see ring_x */
/* C..C': straight on the white keys, triplets on the black ones, 0xff = no function */
static const u8 sub_key[13] = { 0, 0xff, 1, 2, 3, 4, 5, 6, 7, 8, 0xff, 9, 10 };
static u8 subix(const volatile u8 *c, u32 i) { u8 b = raw(c, i); return b > 10u ? 0 : b; }
static void put_nib(volatile u8 *c, u32 n, u8 v)
{
    c += (n & 15u) >> 1;
    *c = (n & 1u) ? (u8)((*c & 15u) | v << 4) : (u8)((*c & 0xf0u) | v);
}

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
 * note, from the crystal clock, so the ripple modulates the filter (white keys) or the
 * oscillator (black keys) at audio rate. The average voltage stays the same. */
static const u32 fx_per[12] = { 5137112, 4848788, 4576646, 4319778, 4077328, 3848485, 3632487, 3428611, 3236178, 3054545, 2883107, 2721291 }; /* 168 MHz / C1..B1 */
/*                       C  C# D  D# E  F  F# G  G# A  A# B  C' */
static const u8 fx_num[13] = { 0, 1, 1, 1, 1, 3, 2, 2, 3, 3, 5, 4, 8 };
static const u8 fx_den[13] = { 1, 2, 2, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1 };
#define FX_PITCH 0x54au /* black keys */
static u32 carrier(u32 tim, u32 full, u32 t)
{
    u32 p = t / full, c = t ? t / (p + 1u) : full;
    M32(tim + 0x28u) = p;
    M32(tim + 0x2cu) = c - 1u;
    return c;
}
static u32 note_per(u32 n) { return (fx_per[n % 12u] << 1) >> (n / 12u); }
/* ---- ring modulation: TIMER15 (unused by stock) switches the gate, so the VCA, at a whole
 * multiple of the note. Every sideband is then a harmonic of the note. */
#define RT 0x40014400u
static const u8 ring_x[5] = { 2, 3, 4, 5, 8 }; /* G G# A B C' */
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
void hk_ring(void) /* TIMER15 */
{
    M32(RT + 0x10u) = 0;
    if (!S.rg) return;
    if (GPIOB_OUT & 0x20u) GPIOB_BC = 0x20;
    else if (!GATE_MUTE) GPIOB_BOP = 0x20;
}
static void fx_set(u32 n, u32 ix) /* after st_set_note, before cutoff() */
{
    if (!IS_MO || (!ix && !S.fxix)) return;
    u32 t = 0, pit = FX_PITCH >> ix & 1u;
    if (ix) t = note_per(n) * fx_den[ix] / fx_num[ix];
    if (S.fsc && (!ix || pit)) { carrier(0x40012c00u, 0x1a40u, 0); PWM = S.pwm_base; S.fsc = 0; M32(0x40012c14u) = 1; }
    if (S.psc && !(ix && pit)) { carrier(0x40000000u, 0x41a0u, 0); if (PCV == S.pset) PCV = S.pcv; S.psc = 0; M32(0x40000014u) = 1; }
    if (ix && pit) {
        S.pcv = (u16)PCV;
        S.psc = (u16)carrier(0x40000000u, 0x41a0u, t);
        PCV = S.pset = (u16)(S.pcv * S.psc / 0x41a0u);
        M32(0x40000014u) = 1;
    } else if (ix) {
        if (!S.applied) { S.pwm_base = (u16)PWM; S.applied = 1; }
        S.fsc = (u16)carrier(0x40012c00u, 0x1a40u, t);
        PWM = S.pwm_base * S.fsc / 0x1a40u;
        M32(0x40012c14u) = 1;
    }
    S.fxix = (u8)ix;
}

/* ---- punch: the first 4 to 12 ms of a note.
 * ACCENT level, bit 0: filter fully open for 4 ms; bit 1: accent on and the gate pulsing
 * for 12 ms, which pumps the accent capacitor. SLIDE level: start 1 or 2 octaves higher
 * (1, 2) or an octave lower (3), then fall to the note through the slide capacitor. */
#define P_CV 40u
#define P_END 120u
static void punch_wait(void) { while (S.pt && S.pt <= P_CV) ; } /* until filter and pitch are back */
static void punch(u32 n)
{
    u32 p = S.np & 15u, b = p >> 2;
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
        if (!S.rn && (PLAYING || S.aud)) {
            if (g == 10u) GPIOB_BC = 0x20;
            if (!g && !GATE_MUTE) GPIOB_BOP = 0x20;
        }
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
/* one USB transfer: a second one from the same interrupt would flush the first */
static void flush(struct tx *t) { if (t->k) { st_usb_tx(t->pk, t->k * 4u); st_din_tx(t->din, t->k * 3u); } }

static u32 cc_val(u32 v) { u32 b = cc_cfg[0] & 0x7fu; return b + (127u - b) * v / (127u * 16u); }
static void add_cc(struct tx *t, int on, u32 v)
{
    if (S.ci) { S.ci = 0; S.cc_last = 0xff; } /* a gradual update was half way */
    if (!on && !S.cc_on) return; /* nothing sent for patterns without cutoff */
    v = cc_val(v);
    if (S.cc_on && S.cc_last == v) { if (!on) S.cc_on = 0; return; }
    S.cc_on = on != 0;
    S.cc_last = (u8)v;
    for (u32 i = 1; i <= CC_MAX; i++) {
        u8 c = cc_cfg[i];
        if (c != 0xffu) add(t, 0xb0, c & 0x7fu, (c & 0x80u) ? 127u - v : v);
    }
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
static void rat_start(u8 ix, u32 dur)
{
    u32 n = ix < RING ? sub_n[ix] : 4u; /* ring: only the step position, in eighths */
    S.rn = 0; /* off while changing: the 100 us interrupt preempts this one */
    S.moff = S.mon = 0;
    S.racc = 0; S.redge = 0; S.grace = 100;
    S.rdur = (u16)(dur < 2u * n ? 2u * n : dur > 60000u ? 60000u : dur);
    S.rat = ix < RING ? n > 1 : 2;
    if (ix < RING || !S.rg) ring(ix); /* a tied step runs on without a new phase */
    S.rn = n > 1 ? (u8)n : 0;
}
static void rat_stop(void) { ring(0); S.rn = 0; S.rat = 0; S.moff = S.mon = 0; }
static int kind(u32 s) { return (M16(PAT_A + 0x36u) >> s & 1) ? 0 : (M16(PAT_A + 0x34u) >> s & 1) ? 2 : 1; }

/* ---- cutoff movement: slide to the next note, open or close, and an LFO ---- */
static u8 two(const volatile u8 *c, u32 i) { i &= 15u; return c[i >> 2] >> (2u * (i & 3u)) & 3u; }
static void put_two(volatile u8 *c, u32 i, u32 v) { i &= 15u; u32 h = 2u * (i & 3u); c[i >> 2] = (u8)((c[i >> 2] & ~(3u << h)) | v << h); }
static void mv(u32 mode, u32 val, u32 next)
{
    u32 f = lev(val);
    S.mk = (u8)mode; S.mpos = 0; S.mlen = 1; S.mlast = 0;
    if (mode == 3 && !f) f = CUT_MAX;
    S.mfrom = (u8)f;
    S.mto = (u8)(mode == 1 ? next : mode == 2 ? CUT_MAX : 0);
    S.pon = val || mode || (S.lfo & 3u);
}
static void mv_step(u32 n) /* note n starts at SEQ_STEP */
{
    u32 cnt = 0, len = PAT[0x32], s = SEQ_STEP & 15u;
    if (len > 16u) len = 16;
    for (u32 i = 0; i < len; i++) if (kind(i) == 2) cnt++;
    mv(two(S.md, n), nib(S.cut, n), lev(nib(S.cut, n + 1u < cnt ? n + 1u : 0)));
    while (++s < len && kind(s) == 1) S.mlen++;
}
static u32 mv_val(u32 ls, u32 pos, u32 dur) /* 0..80 in 1/16 */
{
    u32 v = S.mfrom * 16u, a, n = sub_n[S.ssub], r = S.lfo & 3u;
    if (pos > dur) pos = dur;
    if (S.mk) {
        if (S.mk > 1 && S.rat && n <= SUB_MIDI_MAX) { /* one level per repeat */
            u32 i = !pos && !S.mpos ? 0 : S.mpos * n + (S.rn ? S.redge >> 1 : n - 1u), tn = n * S.mlen - 1u;
            a = i >= tn ? 256u : i * 256u / tn;
        } else {
            u32 t = S.mpos * dur + pos, tot = S.mlen * dur;
            a = t >= tot ? 256u : t * 256u / tot;
        }
        v = (u32)((int)v + ((int)S.mto - (int)S.mfrom) * (int)a / 16);
    }
    if (r) { /* triangle, starts closed at START; a bar is 16 steps or 12 triplets */
        static const u8 dep[4] = { 40, 80, 20, 40 };
        u32 per = (PAT[0x31] ? 12u : 16u) << (r - 1u), p = ((ls % per) * dur + pos) * 512u / (per * dur);
        v += dep[S.lfo >> 2 & 3u] * 16u * (p > 256u ? 512u - p : p) / 256u;
    }
    return v > CUT_MAX * 16u ? CUT_MAX * 16u : v;
}
static int usb_ok(void) { return USB_FREE || M8(M32(0x20000574u) + 0xdu) != 3; }
static void mv_tick(void) /* main loop, about every ms; runs masked */
{
    u32 d, p = S.since, ls = S.lstep;
    if (S.psc && !S.pt && PCV != S.pset) { /* pitch bend moved the oscillator */
        S.pcv = (u16)PCV; PCV = S.pset = (u16)(S.pcv * S.psc / 0x41a0u);
    }
    if (!S.mk && !(S.lfo & 3u)) return;
    d = step_ticks();
    if (S.aud) { ls = p / d; p %= d; if (S.mk > 1 && S.rat) p = S.redge ? p | 1u : 0; }
    u32 v = mv_val(ls, p, d);
    cutoff(1, v);
    /* MIDI: one controller at a time, so a note never waits for more than one message */
    if (++S.cw < 6 || !usb_ok()) return;
    if (!S.ci) {
        S.cv = (u8)cc_val(v);
        if (S.cc_on && S.cv == S.cc_last) return;
        S.ci = 1; S.cc_on = 1;
    }
    while (S.ci <= CC_MAX && cc_cfg[S.ci] == 0xffu) S.ci++;
    if (S.ci <= CC_MAX) {
        struct tx t; t.k = 0;
        u8 c = cc_cfg[S.ci++];
        add(&t, 0xb0, c & 0x7fu, (c & 0x80u) ? 127u - S.cv : S.cv);
        flush(&t);
        S.cw = 0;
        while (S.ci <= CC_MAX && cc_cfg[S.ci] == 0xffu) S.ci++;
    }
    if (S.ci > CC_MAX) { S.ci = 0; S.cc_last = S.cv; }
}

void hk_fast(void) /* TIMER14, 100 us, highest priority: no MIDI from here */
{
    if (S.since < 60000u) S.since++;
    punch_tick();
    u32 n = S.rn;
    if (n) {
        if (S.grace) S.grace--;
        if (!PLAYING && !S.aud && !S.grace) { S.rn = 0; if (S.rg) { ring(0); GPIOB_BC = 0x20; } }
        else if ((S.racc += 2u * n) >= S.rdur) {
            S.racc -= S.rdur;
            u32 e = S.redge + 1u; /* 2n edges per step, wraps at 256 for 128 */
            if (e >= 2u * n) { if (S.aud || S.rg) e = 0; else { S.rn = 0; e = 0xffffu; } }
            if (e != 0xffffu) {
                S.redge = (u8)e;
                if (S.rat > 1) { /* ring: silent for the last eighth, unless slide or a longer note */
                    if (e == 7 && !S.aud && !SEQ_SLIDE && st_step_kind(SEQ_STEP) != 1) { ring(0); S.rn = 0; GPIOB_BC = 0x20; }
                } else if (e & 1u) {
                    if (!(e == 2u * n - 1u && SEQ_SLIDE && !S.aud)) { GPIOB_BC = 0x20; S.moff = n <= SUB_MIDI_MAX; }
                } else {
                    if (!GATE_MUTE) GPIOB_BOP = 0x20;
                    S.mon = n <= SUB_MIDI_MAX;
                }
            }
        }
    }
    st_fast();
}
static u32 mask_seq(void) { u32 o; __asm volatile("mrs %0, basepri\n msr basepri, %1\n isb" : "=&r"(o) : "r"(0x40u)); return o; }
static void unmask(u32 o) { __asm volatile("msr basepri, %0" :: "r"(o)); }
void hk_main(void) /* main loop: MIDI for the repeats */
{
    if ((S.moff || S.mon) && usb_ok()) {
        struct tx t; t.k = 0;
        u32 o = mask_seq(); /* the step interrupt must not cut into a message */
        if (LEG_FLAG) { add(&t, 0x80, NOTE_MIDI, 0x40); NOTE_MIDI = LEG_MIDI; NOTE_ON = 1; LEG_FLAG = 0; }
        if (S.moff && NOTE_ON) { add(&t, 0x80, NOTE_MIDI, 0x40); NOTE_ON = 0; }
        S.moff = 0;
        if (S.mon && (PLAYING || S.aud)) {
            if (NOTE_ON) add(&t, 0x80, NOTE_MIDI, 0x40);
            if (S.mk > 1 && sub_n[S.ssub] <= 8u) { u32 v = mv_val(S.lstep, 1, step_ticks()); cutoff(1, v); add_cc(&t, 1, v); }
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
    if (!S.rat && st_step_kind(SEQ_STEP) != 1 && !SEQ_SLIDE) {
        GPIOB_BC = 0x20;
        if (NOTE_ON) st_note_off(NOTE_MIDI);
    }
    st_trig_tail();
}
static int beat(void);
static u32 fx_of(u32 n);
void hk_step_end(void) /* end of every step, before the step counter moves on */
{
    u32 b = 1u << (SEQ_STEP & 15u);
    S.meas = S.since; S.since = 0; S.mlast = 0;
    S.lstep = S.lstep >= 191u ? 0 : S.lstep + 1u; /* whole number of LFO periods */
    if (M16(PAT_A + 0x36u) & b) { if (S.rg) { ring(0); GPIOB_BC = 0x20; } S.ssub = 0; S.rn = 0; S.rat = 0; if (S.mk) { S.mk = 0; S.mfrom = S.mto; } } /* rest: a pending note off still goes out */
    else if (M16(PAT_A + 0x34u) & b) {
        S.ssub = subix(S.sub, SEQ_NOTE - 1u); /* the note counter has already moved on */
        rat_start(S.ssub, step_ticks());
    } else if (S.mpos < 15u && ++S.mpos && S.ssub) { /* tied step: keep repeating */
        rat_start(S.ssub, step_ticks());
        if (!GATE_MUTE && !S.rg) GPIOB_BOP = 0x20;
        S.mon = sub_n[S.ssub] <= SUB_MIDI_MAX;
    }
    if (beat() && S.cur) { /* no new note on this beat: change under the sounding one */
        fx_set(S.cur, 0);
        fx_set(S.cur, fx_of(SEQ_NOTE - 1u));
        cutoff(S.pon, mv_val(S.lstep, 0, step_ticks()));
    }
    st_trig_tail();
}

/* the internal voice has already been triggered here, so its timing is unchanged */
static void note_out(u32 n, u32 vel, int leg)
{
    struct tx t; t.k = 0;
    S.moff = S.mon = 0;
    if (!leg && NOTE_ON) add(&t, 0x80, NOTE_MIDI, 0x40); /* last repeat still open */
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
    S.ssub = subix(S.sub, 0);
    u32 d = step_ticks(); /* the first step starts with a clock tick already spent */
    if (!EXT_CLOCK) { S.since = (u16)(d / (PAT[0x31] ? 8u : 6u)); d -= S.since; }
    rat_start(S.ssub, d);
}
void hk_boot(void)            /* main(): before any EEPROM access */
{
    zero((volatile u8 *)&S, sizeof(struct st));
    st_gpio_init();
}
/* the standalone effect changes on the beat: every 4 steps of the pattern, 3 in triplets */
static int beat(void)
{
    if (S.live == S.livep || (SEQ_STEP & 15u) % (PAT[0x31] ? 3u : 4u)) return 0;
    S.live = S.livep;
    return 1;
}
static u32 fx_of(u32 n) { return S.live ? S.live : nib(S.fx, n); }
static void play(u32 note, u32 n, u32 ls)
{
    beat();
    punch_wait();
    if (S.rg) ring(0); /* slide out of a ring: stock sets the gate right after this */
    S.cur = (u8)note;
    mv_step(n);
    S.pv = (u16)mv_val(ls, 0, step_ticks());
    st_set_note(note);
    fx_set(note, fx_of(n));
    cutoff(S.pon, S.pv);
    S.np = S.pin ? S.pin : raw(S.pu, n);
    punch(note);
}
void hk_step_note(u32 note) { play(note, SEQ_NOTE, S.lstep + 1u); } /* step player; the step counts from hk_step_end */
void hk_first_note(u32 note) { S.lstep = 0; play(note, 0, 0); }     /* START */
static u8 check(const u8 *e, u32 n) { u8 x = 0x5a; while (n--) x ^= *e++; return x; }
void hk_load(u32 addr, u8 *dst, u32 len) /* working pattern reload */
{
    st_ee_read(addr, dst, len);
    st_ee_read(addr + 0x38u, (u8 *)S.cut, 8);
    u8 e[EXT_LEN + 1u];
    st_ee_read(EXT_EE + (addr >> 1), e, EXT_LEN + 1u);
    if (check(e, EXT1) != e[EXT1]) zero(e, EXT1);
    if (check(e + EXT1 + 1u, 8) != e[EXT_LEN]) zero(e + EXT1 + 1u, 8); /* also older versions */
    copy(S.sub, e, EXT_LEN);
}
static void wipe(void) { zero(S.cut, 8); zero(S.sub, EXT_LEN); }
void hk_ee_write(u32 addr, const u8 *src, u32 len) /* replaces 0x08003b06 */
{
    addr &= 0xffffu;
    st_ee_raw(0xa0, addr, src, len);
    st_delay(5);
    if (len != 0x38u || addr >= 0x1000u || (addr & 0x3fu)) return;
    u8 tail[8], e[EXT_LEN + 1u];
    zero(tail, 8); zero(e, EXT_LEN);
    if ((u32)src == PAT_A) {
        if (!M16(PAT_A + 0x34u) && M16(PAT_A + 0x36u) == 0xffffu) wipe(); /* cleared */
        copy(tail, S.cut, 8); copy(e, S.sub, EXT_LEN);
    } else if ((u32)src == CLIP_A) {
        copy(S.cut, S.clip, 8); copy(S.sub, S.clipext, EXT_LEN);
        copy(tail, S.clip, 8); copy(e, S.clipext, EXT_LEN);
    }
    e[EXT1] = check(e, EXT1);
    e[EXT_LEN] = check(e + EXT1 + 1u, 8);
    st_ee_raw(0xa0, addr + 0x38u, tail, 8);
    st_delay(5);
    st_ee_raw(0xa0, EXT_EE + (addr >> 1), e, EXT_LEN + 1u);
    st_delay(5);
}
void hk_rand(void)
{
    if (!UI && MODE == 3 && !TAP && !PLAYING) wipe();
    st_rand();
}
void hk_copy(void)
{
    st_copy();
    if (FN_HELD) { copy(S.clip, S.cut, 8); copy(S.clipext, S.sub, EXT_LEN); }
}

/* ---- step entry ---- */
static int held(u32 id) { return KEY(id) >= 3; }
static u32 note(void)
{
    int n = 24 + S.semi + 12 * S.oct;
    return n < 12 ? 12 : n > 48 ? 48 : (u32)n;
}
static void prev_cut(u8 val, u8 mode) /* preview: a slide has no next note yet and holds */
{
    mv(mode, val, lev(val));
    both(S.pon, mv_val(0, 0, step_ticks()));
}
static void sound(u32 n, u32 acc, u8 val, u8 sub, u8 mode, u8 fx)
{
    punch_wait();
    rat_stop();
    if (S.aud) { st_note_off(S.midi); if (sub) GPIOB_BC = 0x20; }
    st_set_note(n);
    fx_set(n, fx);
    st_gate_on(0x19);
    if (acc) GPIOB_BC = 8; else GPIOB_BOP = 8;
    S.midi = (u8)(n + 12u);
    S.ssub = sub; S.since = 0; S.cur = (u8)n;
    prev_cut(val, mode);
    S.rvel = acc ? VEL_ACC : VEL_NORM;
    st_note_on(n, S.rvel);
    S.rnote = S.midi;
    S.aud = 1;
    punch(n);
    if (sub) rat_start(sub, step_ticks()); /* preview keeps repeating */
}
static void aud_on(void) { S.np = S.npu; sound(note(), S.acc, S.val, S.nsub, S.nmode, S.nfx); }
static void aud_last(void)
{
    if (S.fresh || !S.nidx) return;
    u32 n = S.nidx - 1u;
    S.np = raw(S.pu, n);
    sound(PAT[1 + n] & 0x7fu, PAT[0x11 + n], nib(S.cut, n), subix(S.sub, n), two(S.md, n), nib(S.fx, n));
}
static void quiet(void) { fx_set(0, 0); S.mk = 0; S.mfrom = 0; S.lstep = 0; both(0, 0); }
static void aud_off(void)
{
    if (!S.aud) return;
    punch_wait();
    rat_stop();
    S.aud = 0;
    st_all_off();
    st_note_off(S.midi);
    quiet();
}
static void last_nib(volatile u8 *a, u8 ix)
{
    if (S.fresh || !S.nidx) return;
    put_nib(a, S.nidx - 1u, ix);
    DIRTY = 1;
    aud_last();
}
/* FUNCTION + DOWN / UP with no note held: cutoff of the last entered note one up or down */
static u8 nudge(u32 c, int d, u32 semi)
{
    int k = c ? (int)c + d : (int)semi + 1;
    return (u8)(k < 1 ? 1 : k > 13 ? 13 : k);
}
/* FUNCTION + ACCENT / TIME: LFO of the whole pattern, also without entering notes */
static void set_lfo(u32 rate)
{
    if (rate) S.lfo = (u8)((S.lfo & 12u) | ((S.lfo + 1u) & 3u));
    else S.lfo = (u8)((S.lfo & 3u) | ((S.lfo & 12u) >= 8u ? 0 : (S.lfo & 12u) + 4u));
    DIRTY = 1;
    if (!S.lshow) S.lshow = 1;
    if (S.open) aud_on(); else aud_last();
}
static void begin(void)
{
    if (!S.fresh) return;
    for (u32 i = 0; i < 16; i++) { PAT[1 + i] = 0x18; PAT[0x11 + i] = 0; PAT[0x21 + i] = 0; }
    PAT[0] = 0;
    M16(PAT_A + 0x34u) = 0;
    M16(PAT_A + 0x36u) = 0xffff;
    wipe();
    S.fresh = S.pos = S.nidx = 0;
}
static void step(int k)
{
    u16 b = (u16)(1u << S.pos), m = M16(PAT_A + 0x34u), r = M16(PAT_A + 0x36u);
    M16(PAT_A + 0x34u) = k == 2 ? m | b : m & (u16)~b;
    M16(PAT_A + 0x36u) = k == 0 ? r | b : r & (u16)~b;
    PAT[0x32] = ++S.pos;
    DIRTY = 1;
}
static u32 room(void) { return S.fresh ? 16u : 16u - S.pos; }
static void commit(void)
{
    if (!S.open) return;
    S.open = 0;
    aud_off();
    begin();
    u32 n = S.nidx & 15u;
    PAT[1 + n] = (u8)(note() | (S.semi == 12 ? 0x80u : 0)); /* stock marks the high C key */
    PAT[0x11 + n] = S.acc;
    PAT[0x21 + n] = S.slide;
    put_nib(S.cut, n, S.val);
    put_nib(S.sub, n, S.nsub);
    put_nib(S.fx, n, S.nfx);
    put_nib(S.pu, n, S.npu);
    put_two(S.md, n, S.nmode);
    S.nidx++;
    step(2);
    for (u32 i = 1; i < S.len && room(); i++) step(1);
}
static void undo(void)
{
    if (!S.pos) return;
    int k = kind(S.pos - 1u);
    S.pos--; step(0); S.pos--;
    if (k == 2 && S.nidx) S.nidx--;
    PAT[0x32] = S.pos ? S.pos : 1;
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

/* punch p with the level of the held button changed: C off, D, E, F and up */
static u8 level(u32 p, u32 semi)
{
    semi = (semi + 1u) >> 1;
    if (semi > 3u) semi = 3;
    S.amark = 0;
    return (u8)(held(K_ACC) ? (p & 12u) | semi : (p & 3u) | semi << 2);
}
static int down(u32 id)
{
    if (id != K_TIME) S.tm_down = 0; /* another key cancels the TIME gesture */
    int fn = held(K_FN);
    if (fn && id == K_ACC) { set_lfo(1); return 1; }
    if (fn && id == K_TIME) { set_lfo(0); return 1; }
    S.lshow = 0;
    if (fn && id == K_SLIDE) { /* cutoff movement: none, slide, open, close */
        if (S.open) { S.nmode = (S.nmode + 1u) & 3u; aud_on(); }
        else if (!S.fresh && S.nidx) { u32 n = S.nidx - 1u; put_two(S.md, n, (two(S.md, n) + 1u) & 3u); DIRTY = 1; aud_last(); }
        return 1;
    }
    if (id >= 4 && id <= 16) {
        u8 semi = (u8)(id - 4u);
        if (S.open && fn) { S.val = semi + 1u; if (S.aud) prev_cut(S.val, S.nmode); return 1; }
        if (fn) { last_nib(S.cut, semi + 1u); return 1; }
        if (held(K_UP)) { /* UP (0 / triplet) + key: subdivision */
            u8 ix = sub_key[semi];
            S.upmark = 0;
            if (ix == 0xffu) return 1;
            if (S.open) { S.nsub = ix; aud_on(); } else last_nib(S.sub, ix);
            return 1;
        }
        if (held(K_DOWN)) { /* DOWN + key: effect */
            S.dnmark = 0;
            if (S.open) { S.nfx = semi; aud_on(); }
            else if (S.fresh) { S.np = 0; S.live = S.livep = semi; sound(24, 0, 0, 0, 0, semi); } /* nothing entered yet: whole pattern */
            else last_nib(S.fx, semi);
            return 1;
        }
        if (held(K_ACC) || held(K_SLIDE)) { /* ACCENT or SLIDE + key: punch */
            u8 v = level(S.open ? S.npu : raw(S.pu, S.nidx - 1u), semi);
            if (S.open) { S.npu = v; aud_on(); } else last_nib(S.pu, v);
            return 1;
        }
        commit();
        if (!room()) return 1;
        begin();
        S.open = 1; S.key = (u8)id; S.semi = semi;
        S.oct = 0;
        S.acc = S.slide = S.val = S.nsub = S.nmode = S.nfx = S.npu = 0; S.len = 1;
        aud_on();
        return 1;
    }
    switch (id) {
    case K_DOWN: case K_UP: {
        int d = id == K_UP ? 1 : -1;
        S.upmark = S.dnmark = 0;
        if (!S.open) { if (fn) { u32 n = S.nidx - 1u; last_nib(S.cut, nudge(nib(S.cut, n), d, (PAT[1 + (n & 15u)] & 0x7fu) % 12u)); } return 1; }
        if (fn) {
            S.val = nudge(S.val, d, S.semi);
            prev_cut(S.val, S.nmode);
            return 1;
        }
        if (d > 0) S.upmark = 1; else S.dnmark = 1; /* octave on release, unless used with a key */
        return 1;
    }
    case K_ACC: case K_SLIDE: S.amark = (u8)id; return S.open || !S.fresh; /* on / off at release, unless used with a key */
    case K_WRITE:
        if (!S.open) { if (S.fresh) return 0; if (S.pos && room()) step(kind(S.pos - 1u) ? 1 : 0); return 1; } /* last note longer */
        if (S.len < room()) S.len++;
        return 1;
    case K_BACK:  if (S.open) return 1; if (S.fresh) return 0; undo(); return 1;
    case K_FN:    return 1; /* never leaves PITCH MODE: only selects cutoff */
    case K_PITCH: leave(); return 1;
    case K_TIME:  if (!S.open) { S.tm_down = 1; S.tm_long = 0; S.tm_n = 0; } return 1;
    case K_START: leave(); return 0;
    default:      return 1; /* CLEAR does nothing during step entry */
    }
}
static void up(u32 id)
{
    if (S.open) { if (id == S.key) commit(); }
    else if (id >= 4) aud_off(); /* end of preview */
    if (S.open && id == S.amark) { if (id == K_ACC) { S.acc ^= 1; aud_on(); } else S.slide ^= 1; }
    if (id == K_UP) {
        if (S.upmark && S.open && S.oct < 1) { S.oct++; aud_on(); }
        S.upmark = 0;
    }
    if (id == K_DOWN) {
        if (S.dnmark && S.open && S.oct > -1) { S.oct--; aud_on(); }
        S.dnmark = 0;
    }
    if (id == K_TIME && S.tm_down) {
        S.tm_down = 0;
        if (!S.tm_long && room()) { begin(); step(0); } /* short: note off */
        S.tm_long = 0;
    }
}
static void leds(void)
{
    u32 w = LEDS & ~(0x7ffc00u | 0x368u), last = S.nidx ? S.nidx - 1u : 0;
    if (S.open || S.nidx) { /* FUNCTION / UP held: show the chosen cutoff / subdivision key */
        u8 v = S.open ? S.val : nib(S.cut, last), x = S.open ? S.nsub : subix(S.sub, last);
        u8 f = S.open ? S.nfx : nib(S.fx, last), m = S.open ? S.nmode : two(S.md, last);
        if (held(K_FN)) { if (v && !S.lshow) w |= 0x400000u >> (v - 1u); if (m) w |= m == 1 ? 0x20u : m == 2 ? 0x100u : 0x200u; }
        else if (held(K_DOWN)) w |= 0x400000u >> f;
        else if (held(K_UP)) { for (u32 i = 0; i < 13; i++) if (sub_key[i] == x) w |= 0x400000u >> i; }
        else if (S.open) w |= 0x400000u >> S.semi;
    }
    if (S.lshow && held(K_FN)) { /* LFO: rate on C D E F, depth on G A B */
        static const u8 rk[4] = { 0, 2, 4, 5 }, dk[4] = { 9, 11, 7, 9 };
        w |= 0x400000u >> rk[S.lfo & 3u] | 0x400000u >> dk[S.lfo >> 2 & 3u] | ((S.lfo & 3u) ? 0x40u : 0);
    } else if (S.open && !held(K_FN)) {
        if (S.acc) w |= 0x40;
        if (S.slide) w |= 0x20;
        if (S.val) w |= 8;
        if (S.oct > 0) w |= 0x100;
        if (S.oct < 0) w |= 0x200;
    } else if (S.tm_down && S.tm_long && S.nidx && PAT[0x20 + S.nidx]) w |= 0x20; /* show the slide */
    LEDS = w;
}

static int live_down(u32 id)
{
    u32 semi = id - 4u;
    if (semi < 13u) {
        if (held(K_DOWN)) { S.livep = (u8)semi; if (!PLAYING) S.live = (u8)semi; return 1; }
        if (S.pin) { S.pin = level(S.pin, semi) | 0x80u; return 1; }
    } else if (PLAYING && (id == K_ACC || id == K_SLIDE)) { /* works while held */
        S.pin |= id == K_ACC ? 3u : 4u;
        S.amark = (u8)id; S.tm_n = 0;
        return 1;
    }
    return 0;
}
static void live_up(u32 id)
{
    if (id != K_ACC && id != K_SLIDE) return;
    S.pin &= id == K_ACC ? 12u : 3u;
    if (S.amark == id && S.tm_n < 30) fake(id); /* short tap: section A / B as usual */
}

void hk_dispatch(void) /* every key scan, between stock scan and stock dispatch */
{
    int on = UI == 1 && MODE == 3 && !PLAYING && !TAP;
    if (!on) {
        if (S.in) { S.in = 0; S.open = 0; aud_off(); }
        if (!PLAYING && !S.pt) quiet();
    } else if (!S.in) {
        S.in = S.fresh = 1;
        S.open = S.pos = S.nidx = S.tm_down = S.tm_long = 0;
    }
    /* outside step entry: DOWN + key = effect over the whole pattern, ACCENT / SLIDE = punch-in */
    int free = !S.in && !UI && !TAP && !held(K_FN), lv = free && held(K_DOWN);
    if (lv && !S.held) S.ledsv = LEDS;
    if (!lv && S.held) LEDS = S.ledsv;
    S.held = (u8)lv;
    u32 n = S.tm_n;
    if (n < 1000) S.tm_n = (u16)(n + 1u);
    int ev = 0;
    for (u32 id = 0; id < 24; id++) {
        volatile u8 *k = &KEY(id);
        u32 s = *k, bit = 1u << id, own = S.own;
        if (s == 3) {
            own &= ~bit;
            ev = 1;
            if (S.in ? down(id) : free && live_down(id)) { own |= bit; if (*k == 3) *k = 4; }
        } else if (own & bit) {
            if (s == 1) { *k = 0; own &= ~bit; ev = 1; if (S.in) up(id); else live_up(id); }
            else if (s == 5) *k = 6;
        }
        S.own = own;
    }
    if (lv) LEDS = (LEDS & ~0x7ffc00u) | 0x400000u >> S.livep;
    if (S.in) {
        if (S.tm_down) {
            if (!S.tm_long && S.tm_n >= 80) { /* 400 ms */
                S.tm_long = 1; /* long: slide of the last note on/off */
                if (!S.fresh && S.nidx) { PAT[0x20 + S.nidx] ^= 1; DIRTY = 1; ev = 1; }
            }
        }
    }
    if (S.in && S.fresh && !S.open) { /* stock lights, except while the LFO is being set */
        if (S.lshow && held(K_FN)) { if (S.lshow == 1) { S.ledsv = LEDS; S.lshow = 2; } leds(); }
        else if (S.lshow == 2) { LEDS = S.ledsv; S.lshow = 0; }
    } else if (S.in && (ev || S.open)) leds();
    st_dispatch();
}
