/* plieuwski sequencer add-on for the TD-3 / TD-3-MO 1.3.7 application.
 * Lives in free flash behind the stock image; stock code is reached by address.
 * SPDX-License-Identifier: MIT */
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef volatile uint32_t v32;
#define M8(a)  (*(volatile u8 *)(a))
#define M16(a) (*(volatile u16 *)(a))
#define M32(a) (*(v32 *)(a))
#define FN(a, ret, ...) ((ret (*)(__VA_ARGS__))((a) | 1u))
/* stock functions */
#define st_dispatch   FN(0x08004fd8u, void, void)
#define st_ee_raw     FN(0x08004994u, void, u32, u32, const u8 *, u32)
#define st_delay      FN(0x080034d8u, void, u32)
#define st_ee_read    FN(0x08003ae8u, void, u32, u8 *, u32)
#define st_set_note   FN(0x0800767cu, void, u32)
#define st_gate_on    FN(0x0800427cu, void, u32)
#define st_all_off    FN(0x080041a8u, void, void)
#define st_note_on    FN(0x08007e04u, void, u32, u32)
#define st_note_off   FN(0x08007d90u, void, u32)
#define st_rand       FN(0x080076fcu, void, void)
#define st_copy       FN(0x08003060u, void, void)
#define st_usb_tx     FN(0x080099c0u, void, const u32 *, u32)
#define st_din_tx     FN(0x08009dd4u, void, const u8 *, u32)
#define st_save       FN(0x080039fcu, void, void)
#define st_step_kind  FN(0x08004360u, int, u32)
#define st_trig_tail  FN(0x08006170u, void, void)
#define st_fast       FN(0x080083dcu, void, void)
#define st_main       FN(0x080067c0u, void, void)
#define st_gpio_init  FN(0x080040e4u, void, void)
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
#define GPIOB_BOP M32(0x48000418u)
#define GPIOB_BC  M32(0x48000428u)

#define CUT_MAX 80u
#define SUB_EE  0x2000u /* unused by stock: 64 x 16 bytes, 8 data + check */
#define SUB_MIDI_MAX 16u /* more repeats than this go out as one MIDI note */
#define VEL_ACC 125u  /* also set in build.py: accent >= 120 for the MB33 II */
#define VEL_NORM 63u  /* also set in build.py: < 64 for Avalon and Devil Fish */
enum { K_CLEAR = 0, K_START = 1, K_PITCH = 2, K_FN = 3, K_DOWN = 17, K_UP = 18, K_ACC = 19, K_TIME = 20, K_SLIDE = 21, K_BACK = 22, K_WRITE = 23 };

struct st {
    u8 sub[8], clipsub[8];    /* repeats per note, same packing, index into sub_n */
    u8 cut[8], clip[8];       /* 16 nibbles each: 0/14/15 none, 1..13 value */
    u32 own;
    u16 tm_n, pwm_base;
    u8 in, fresh, open, key, semi, acc, slide, val, nsub, len, aud, pos, nidx;
    u8 tm_down, tm_long, applied, midi;
    signed char oct;
    u8 pend, cc_on, cc_last;
    volatile u8 rn, redge, rat, moff, mon, rnote, rvel, ssub, upmark, grace;
    volatile u16 rdur, since, meas;
    volatile u32 racc;
};
#define S (*(volatile struct st *)0x20001a40u) /* above the stock stack top (0x20001a20) */

static u8 nib(const volatile u8 *c, u32 i)
{
    u8 b = c[(i & 15u) >> 1];
    b = (i & 1u) ? b >> 4 : b & 15u;
    return b > 13u ? 0 : b;
}
static void zero(volatile u8 *p, u32 n) { while (n--) *p++ = 0; }
static void copy(volatile u8 *d, const volatile u8 *s, u32 n) { while (n--) *d++ = *s++; }

static const u8 sub_n[11] = { 1, 2, 3, 4, 8, 12, 16, 24, 32, 64, 128 };
/* C..C': straight on the white keys, triplets on the black ones, 0xff = no function */
static const u8 sub_key[13] = { 0, 0xff, 1, 2, 3, 4, 5, 6, 7, 8, 0xff, 9, 10 };
static u8 subix(const volatile u8 *c, u32 i)
{
    u8 b = c[(i & 15u) >> 1];
    b = (i & 1u) ? b >> 4 : b & 15u;
    return b > 10u ? 0 : b;
}
static void put_nib(volatile u8 *c, u32 n, u8 v)
{
    c += (n & 15u) >> 1;
    *c = (n & 1u) ? (u8)((*c & 15u) | v << 4) : (u8)((*c & 0xf0u) | v);
}

/* 0 = knob only (whatever the filter PWM was); 1..13 opens the filter from there */
static void cutoff(u8 n)
{
    if (!IS_MO) return;
    if (!n) {
        if (S.applied) { PWM = S.pwm_base; S.applied = 0; }
        return;
    }
    if (!S.applied) { S.pwm_base = (u16)PWM; S.applied = 1; }
    u32 v = ((n - 1u) * CUT_MAX + 6u) / 12u, b = S.pwm_base > 0x1a3fu ? 0x1a3fu : S.pwm_base;
    PWM = b + (0x1a3fu - b) * v / 127u;
}

/* Cutoff over MIDI. [0] = value of a step without cutoff, then up to 8 controllers,
 * bit 7 = inverted (0 is open), 0xff = unused. The web installer rewrites these bytes. */
#define CC_MAX 8u
__attribute__((used)) const volatile u8 cc_cfg[1 + CC_MAX] = { 40, 74, 0x80 | 107, 40, 50, 69, 0xff, 0xff, 0xff };

struct tx { u32 pk[CC_MAX + 2u]; u8 din[(CC_MAX + 2u) * 3u]; u32 k; };
static void add(struct tx *t, u32 st, u32 a, u32 b)
{
    st |= OUT_CH & 15u;
    t->pk[t->k] = st >> 4 | st << 8 | a << 16 | b << 24;
    t->din[3u * t->k] = (u8)st; t->din[3u * t->k + 1u] = (u8)a; t->din[3u * t->k + 2u] = (u8)b;
    t->k++;
}
/* one USB transfer: a second one from the same interrupt would flush the first */
static void flush(struct tx *t) { if (t->k) { st_usb_tx(t->pk, t->k * 4u); st_din_tx(t->din, t->k * 3u); } }

static void add_cc(struct tx *t, u8 n)
{
    if (!n && !S.cc_on) return; /* nothing sent for patterns without cutoff */
    u32 base = cc_cfg[0] & 0x7fu, v = n ? ((n - 1u) * CUT_MAX + 6u) / 12u : 0;
    v = base + (127u - base) * v / 127u;
    if (S.cc_on && S.cc_last == v) { if (!n) S.cc_on = 0; return; }
    S.cc_on = n != 0;
    S.cc_last = (u8)v;
    for (u32 i = 1; i <= CC_MAX; i++) {
        u8 c = cc_cfg[i];
        if (c != 0xffu) add(t, 0xb0, c & 0x7fu, (c & 0x80u) ? 127u - v : v);
    }
}
static void cc_out(u8 n) { struct tx t; t.k = 0; add_cc(&t, n); flush(&t); }
static void both(u8 n) { cutoff(n); cc_out(n); }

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
    u32 n = sub_n[ix];
    S.rn = 0; /* off while changing: the 100 us interrupt preempts this one */
    S.moff = S.mon = 0;
    S.racc = 0; S.redge = 0; S.grace = 100;
    S.rdur = (u16)(dur < 2u * n ? 2u * n : dur > 60000u ? 60000u : dur);
    S.rat = n > 1;
    S.rn = n > 1 ? (u8)n : 0;
}
static void rat_stop(void) { S.rn = 0; S.rat = 0; S.moff = S.mon = 0; }

void hk_fast(void) /* TIMER14, 100 us, highest priority: no MIDI from here */
{
    if (S.since < 60000u) S.since++;
    u32 n = S.rn;
    if (n) {
        if (S.grace) S.grace--;
        if (!PLAYING && !S.aud && !S.grace) S.rn = 0;
        else if ((S.racc += 2u * n) >= S.rdur) {
            S.racc -= S.rdur;
            u32 e = S.redge + 1u; /* 2n edges per step, wraps at 256 for 128 */
            if (e >= 2u * n) { if (S.aud) e = 0; else { S.rn = 0; e = 0xffffu; } }
            if (e != 0xffffu) {
                S.redge = (u8)e;
                if (e & 1u) {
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
    if ((S.moff || S.mon) && (USB_FREE || M8(M32(0x20000574u) + 0xdu) != 3)) {
        struct tx t; t.k = 0;
        u32 o = mask_seq(); /* the step interrupt must not cut into a message */
        if (LEG_FLAG) { add(&t, 0x80, NOTE_MIDI, 0x40); NOTE_MIDI = LEG_MIDI; NOTE_ON = 1; LEG_FLAG = 0; }
        if (S.moff && NOTE_ON) { add(&t, 0x80, NOTE_MIDI, 0x40); NOTE_ON = 0; }
        S.moff = 0;
        if (S.mon && (PLAYING || S.aud)) {
            if (NOTE_ON) add(&t, 0x80, NOTE_MIDI, 0x40);
            add(&t, 0x90, S.rnote, S.rvel);
            NOTE_MIDI = S.rnote; NOTE_VEL = S.rvel; NOTE_ON = 1;
        }
        S.mon = 0;
        flush(&t);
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
void hk_step_end(void) /* end of every step, before the step counter moves on */
{
    u32 b = 1u << (SEQ_STEP & 15u);
    S.meas = S.since; S.since = 0;
    if (M16(PAT_A + 0x36u) & b) { S.ssub = 0; S.rn = 0; S.rat = 0; } /* rest: a pending note off still goes out */
    else if (M16(PAT_A + 0x34u) & b) {
        S.ssub = subix(S.sub, SEQ_NOTE - 1u); /* the note counter has already moved on */
        rat_start(S.ssub, step_ticks());
    } else if (S.ssub) { /* tied step: keep repeating */
        rat_start(S.ssub, step_ticks());
        if (!GATE_MUTE) GPIOB_BOP = 0x20;
        S.mon = sub_n[S.ssub] <= SUB_MIDI_MAX;
    }
    st_trig_tail();
}

/* the internal voice has already been triggered here, so its timing is unchanged */
static void note_out(u32 n, u32 vel, int leg)
{
    struct tx t; t.k = 0;
    S.moff = S.mon = 0;
    if (!leg && NOTE_ON) add(&t, 0x80, NOTE_MIDI, 0x40); /* last repeat still open */
    add_cc(&t, S.pend);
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
    S.since = 0; S.meas = 0;
    S.ssub = subix(S.sub, 0);
    u32 d = step_ticks(); /* the first step starts with a clock tick already spent */
    if (!EXT_CLOCK) d -= d / (PAT[0x31] ? 8u : 6u);
    rat_start(S.ssub, d);
}
void hk_boot(void)            /* main(): before any EEPROM access */
{
    zero((volatile u8 *)&S, sizeof(struct st));
    st_gpio_init();
}
void hk_step_note(u32 note)   /* step player */
{
    S.pend = nib(S.cut, SEQ_NOTE);
    cutoff(S.pend);
    st_set_note(note);
}
void hk_first_note(u32 note)  /* START */
{
    S.pend = nib(S.cut, 0);
    cutoff(S.pend);
    st_set_note(note);
}
void hk_load(u32 addr, u8 *dst, u32 len) /* working pattern reload */
{
    st_ee_read(addr, dst, len);
    st_ee_read(addr + 0x38u, (u8 *)S.cut, 8);
    u8 b[9], x = 0xa5;
    st_ee_read(SUB_EE + (addr >> 2), b, 9);
    for (u32 i = 0; i < 8; i++) x ^= b[i];
    for (u32 i = 0; i < 8; i++) S.sub[i] = x == b[8] ? b[i] : 0;
}
void hk_ee_write(u32 addr, const u8 *src, u32 len) /* replaces 0x08003b06 */
{
    addr &= 0xffffu;
    st_ee_raw(0xa0, addr, src, len);
    st_delay(5);
    if (len != 0x38u || addr >= 0x1000u || (addr & 0x3fu)) return;
    u8 tail[8], sb[9];
    zero(tail, 8); zero(sb, 9);
    if ((u32)src == PAT_A) {
        if (!M16(PAT_A + 0x34u) && M16(PAT_A + 0x36u) == 0xffffu) { zero(S.cut, 8); zero(S.sub, 8); } /* cleared */
        copy(tail, S.cut, 8); copy(sb, S.sub, 8);
    } else if ((u32)src == CLIP_A) {
        copy(S.cut, S.clip, 8);
        copy(tail, S.clip, 8);
        copy(S.sub, S.clipsub, 8);
        copy(sb, S.clipsub, 8);
    }
    st_ee_raw(0xa0, addr + 0x38u, tail, 8);
    st_delay(5);
    sb[8] = 0xa5;
    for (u32 i = 0; i < 8; i++) sb[8] ^= sb[i];
    st_ee_raw(0xa0, SUB_EE + (addr >> 2), sb, 9);
    st_delay(5);
}
void hk_rand(void)
{
    if (!UI && MODE == 3 && !TAP && !PLAYING) { zero(S.cut, 8); zero(S.sub, 8); }
    st_rand();
}
void hk_copy(void)
{
    st_copy();
    if (FN_HELD) { copy(S.clip, S.cut, 8); copy(S.clipsub, S.sub, 8); }
}

/* ---- step entry ---- */
static int held(u32 id) { return KEY(id) >= 3; }
static u32 note(void)
{
    int n = 24 + S.semi + 12 * S.oct;
    return n < 12 ? 12 : n > 48 ? 48 : (u32)n;
}
static void sound(u32 n, u32 acc, u8 val, u8 sub)
{
    rat_stop();
    if (S.aud) { st_note_off(S.midi); if (sub) GPIOB_BC = 0x20; }
    cutoff(val);
    st_set_note(n);
    st_gate_on(0x19);
    if (acc) GPIOB_BC = 8; else GPIOB_BOP = 8;
    S.midi = (u8)(n + 12u);
    cc_out(val);
    st_note_on(n, acc ? VEL_ACC : VEL_NORM);
    S.rnote = S.midi; S.rvel = acc ? VEL_ACC : VEL_NORM;
    S.aud = 1;
    if (sub) rat_start(sub, step_ticks()); /* preview keeps repeating */
}
static void aud_on(void) { sound(note(), S.acc, S.val, S.nsub); }
static void aud_off(void)
{
    if (!S.aud) return;
    rat_stop();
    S.aud = 0;
    st_all_off();
    st_note_off(S.midi);
    both(0);
}
/* FUNCTION + key with no note held: cutoff of the last entered note, audible while held */
static void last_cut(u8 v, int d)
{
    if (S.fresh || !S.nidx) return;
    u32 n = S.nidx - 1u, p = PAT[1 + n] & 0x7fu;
    if (d) {
        u32 c = nib(S.cut, n);
        int k = c ? (int)c + d : (int)(p % 12u) + 1;
        v = (u8)(k < 1 ? 1 : k > 13 ? 13 : k);
    }
    put_nib(S.cut, n, v);
    DIRTY = 1;
    sound(p, PAT[0x11 + n], v, subix(S.sub, n));
}
static void last_sub(u8 ix)
{
    if (S.fresh || !S.nidx) return;
    u32 n = S.nidx - 1u;
    put_nib(S.sub, n, ix);
    DIRTY = 1;
    sound(PAT[1 + n] & 0x7fu, PAT[0x11 + n], nib(S.cut, n), ix);
}
static void begin(void)
{
    if (!S.fresh) return;
    for (u32 i = 0; i < 16; i++) { PAT[1 + i] = 0x18; PAT[0x11 + i] = 0; PAT[0x21 + i] = 0; }
    PAT[0] = 0;
    M16(PAT_A + 0x34u) = 0;
    M16(PAT_A + 0x36u) = 0xffff;
    zero(S.cut, 8); zero(S.sub, 8);
    S.fresh = S.pos = S.nidx = 0;
}
static int kind(u32 s) { return (M16(PAT_A + 0x36u) >> s & 1) ? 0 : (M16(PAT_A + 0x34u) >> s & 1) ? 2 : 1; }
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

static int down(u32 id)
{
    if (id != K_TIME) S.tm_down = 0; /* another key cancels the TIME gesture */
    int fn = held(K_FN);
    if (id >= 4 && id <= 16) {
        u8 semi = (u8)(id - 4u);
        if (S.open && fn) { S.val = semi + 1u; if (S.aud) both(S.val); return 1; }
        if (fn) { last_cut(semi + 1u, 0); return 1; }
        if (held(K_UP)) { /* UP (0 / triplet) + key: subdivision */
            u8 ix = sub_key[semi];
            S.upmark = 0;
            if (ix == 0xffu) return 1;
            if (S.open) { S.nsub = ix; aud_on(); } else last_sub(ix);
            return 1;
        }
        commit();
        if (!room()) return 1;
        S.open = 1; S.key = (u8)id; S.semi = semi;
        S.oct = (signed char)-held(K_DOWN);
        S.acc = S.slide = S.val = S.nsub = 0; S.len = 1;
        aud_on();
        return 1;
    }
    switch (id) {
    case K_DOWN: case K_UP: {
        int d = id == K_UP ? 1 : -1;
        S.upmark = 0;
        if (!S.open) { if (fn) last_cut(0, d); return 1; }
        if (fn) {
            int c = S.val ? S.val + d : S.semi + 1;
            S.val = (u8)(c < 1 ? 1 : c > 13 ? 13 : c);
            both(S.val);
            return 1;
        }
        if (d > 0) { S.upmark = 1; return 1; } /* octave on release, unless used for a subdivision */
        int o = S.oct + d;
        if (o >= -1 && o <= 1) { S.oct = (signed char)o; aud_on(); }
        return 1;
    }
    case K_ACC:   if (!S.open) return !S.fresh; S.acc ^= 1; aud_on(); return 1;
    case K_SLIDE: if (!S.open) return !S.fresh; S.slide ^= 1; return 1;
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
    else if (id >= 4 && id <= K_UP) aud_off(); /* end of preview */
    if (id == K_UP) {
        if (S.upmark && S.open && S.oct < 1) { S.oct++; aud_on(); }
        S.upmark = 0;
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
        if (held(K_FN)) { if (v) w |= 0x400000u >> (v - 1u); }
        else if (held(K_UP)) { for (u32 i = 0; i < 13; i++) if (sub_key[i] == x) w |= 0x400000u >> i; }
        else if (S.open) w |= 0x400000u >> S.semi;
    }
    if (S.open) {
        if (S.acc) w |= 0x40;
        if (S.slide) w |= 0x20;
        if (S.val) w |= 8;
        if (S.oct > 0) w |= 0x100;
        if (S.oct < 0) w |= 0x200;
    } else if (S.tm_down && S.tm_long && S.nidx && PAT[0x20 + S.nidx]) w |= 0x20; /* show the slide */
    LEDS = w;
}

void hk_dispatch(void) /* every key scan, between stock scan and stock dispatch */
{
    int on = UI == 1 && MODE == 3 && !PLAYING && !TAP;
    if (!on) {
        if (S.in) { S.in = 0; S.open = 0; aud_off(); }
        if (!PLAYING) both(0);
    } else if (!S.in) {
        S.in = S.fresh = 1;
        S.open = S.pos = S.nidx = S.tm_down = S.tm_long = 0;
    }
    int ev = 0;
    for (u32 id = 0; id < 24; id++) {
        u8 s = KEY(id);
        u32 bit = 1u << id;
        if (s == 3 && S.in) {
            S.own &= ~bit;
            ev = 1;
            if (down(id)) { S.own |= bit; if (KEY(id) == 3) KEY(id) = 4; }
        } else if (S.own & bit) {
            if (s == 1) { KEY(id) = 0; S.own &= ~bit; ev = 1; if (S.in) up(id); }
            else if (s == 5) KEY(id) = 6;
        }
    }
    if (S.in) {
        if (S.tm_n < 1000) S.tm_n++;
        if (S.tm_down) {
            if (!S.tm_long && S.tm_n >= 80) { /* 400 ms */
                S.tm_long = 1; /* long: slide of the last note on/off */
                if (!S.fresh && S.nidx) { PAT[0x20 + S.nidx] ^= 1; DIRTY = 1; ev = 1; }
            }
        }
    }
    if (S.in && (ev || S.open) && !(S.fresh && !S.open)) leds();
    st_dispatch();
}
