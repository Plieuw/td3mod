/* plieuwski sequencer add-on for the TD-3 / TD-3-MO 1.3.7 application.
 * Lives in free flash behind the stock image; stock code is reached by address.
 * SPDX-License-Identifier: MPL-2.0 */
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
#define st_note_leg   FN(0x08007e58u, void, u32, u32)
#define st_usb_tx     FN(0x080099c0u, void, const u32 *, u32)
#define st_din_tx     FN(0x08009dd4u, void, const u8 *, u32)
#define st_save       FN(0x080039fcu, void, void)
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
#define VEL_ACC 125u  /* also set in build.py: accent >= 120 for the MB33 II */
#define VEL_NORM 63u  /* also set in build.py: < 64 for Avalon and Devil Fish */
enum { K_CLEAR = 0, K_START = 1, K_PITCH = 2, K_FN = 3, K_DOWN = 17, K_UP = 18, K_ACC = 19, K_TIME = 20, K_SLIDE = 21, K_BACK = 22, K_WRITE = 23 };

struct st {
    u8 cut[8], clip[8];       /* 16 nibbles each: 0/14/15 none, 1..13 value */
    u32 own;
    u16 tm_n, pwm_base;
    u8 in, fresh, open, key, semi, acc, slide, val, len, aud, pos, nidx;
    u8 tm_down, tm_long, applied, midi;
    signed char oct;
    u8 pend, cc_on, cc_last;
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

static void cc_out(u8 n)
{
    if (!n && !S.cc_on) return; /* nothing sent for patterns without cutoff */
    u32 base = cc_cfg[0] & 0x7fu, v = n ? ((n - 1u) * CUT_MAX + 6u) / 12u : 0;
    v = base + (127u - base) * v / 127u;
    if (S.cc_on && S.cc_last == v) { if (!n) S.cc_on = 0; return; }
    S.cc_on = n != 0;
    S.cc_last = (u8)v;
    u32 pk[CC_MAX], k = 0;
    u8 din[CC_MAX * 3u], st = 0xb0u | (OUT_CH & 15u);
    for (u32 i = 1; i <= CC_MAX; i++) {
        u8 c = cc_cfg[i];
        if (c == 0xffu) continue;
        u8 x = (u8)((c & 0x80u) ? 127u - v : v);
        c &= 0x7fu;
        pk[k] = 0x0bu | (u32)st << 8 | (u32)c << 16 | (u32)x << 24;
        din[3u * k] = st; din[3u * k + 1u] = c; din[3u * k + 2u] = x;
        k++;
    }
    if (!k) return;
    st_usb_tx(pk, k * 4u);
    st_din_tx(din, k * 3u);
}
static void both(u8 n) { cutoff(n); cc_out(n); }

/* ---- hooks called in place of stock calls ---- */
/* the internal voice has already been triggered here, so its timing is unchanged */
void hk_note_on(u32 n, u32 vel) { cc_out(S.pend); st_note_on(n, vel); }
void hk_note_leg(u32 n, u32 vel) { cc_out(S.pend); st_note_leg(n, vel); }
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
}
void hk_ee_write(u32 addr, const u8 *src, u32 len) /* replaces 0x08003b06 */
{
    addr &= 0xffffu;
    st_ee_raw(0xa0, addr, src, len);
    st_delay(5);
    if (len != 0x38u || addr >= 0x1000u || (addr & 0x3fu)) return;
    u8 tail[8];
    zero(tail, 8);
    if ((u32)src == PAT_A) {
        if (!M16(PAT_A + 0x34u) && M16(PAT_A + 0x36u) == 0xffffu) zero(S.cut, 8); /* cleared */
        copy(tail, S.cut, 8);
    } else if ((u32)src == CLIP_A) {
        copy(S.cut, S.clip, 8);
        copy(tail, S.clip, 8);
    }
    st_ee_raw(0xa0, addr + 0x38u, tail, 8);
    st_delay(5);
}
void hk_rand(void)
{
    if (!UI && MODE == 3 && !TAP && !PLAYING) zero(S.cut, 8);
    st_rand();
}
void hk_copy(void)
{
    st_copy();
    if (FN_HELD) copy(S.clip, S.cut, 8);
}

/* ---- step entry ---- */
static u32 note(void)
{
    int n = 24 + S.semi + 12 * S.oct;
    return n < 12 ? 12 : n > 48 ? 48 : (u32)n;
}
static void sound(u32 n, u32 acc, u8 val)
{
    if (S.aud) st_note_off(S.midi);
    cutoff(val);
    st_set_note(n);
    st_gate_on(0x19);
    if (acc) GPIOB_BC = 8; else GPIOB_BOP = 8;
    S.midi = (u8)(n + 12u);
    cc_out(val);
    st_note_on(n, acc ? VEL_ACC : VEL_NORM);
    S.aud = 1;
}
static void aud_on(void) { sound(note(), S.acc, S.val); }
static void aud_off(void)
{
    if (!S.aud) return;
    S.aud = 0;
    st_all_off();
    st_note_off(S.midi);
    both(0);
}
static void put_cut(u32 n, u8 v)
{
    volatile u8 *c = &S.cut[(n & 15u) >> 1];
    *c = (n & 1u) ? (u8)((*c & 15u) | v << 4) : (u8)((*c & 0xf0u) | v);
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
    put_cut(n, v);
    DIRTY = 1;
    sound(p, PAT[0x11 + n], v);
}
static void begin(void)
{
    if (!S.fresh) return;
    for (u32 i = 0; i < 16; i++) { PAT[1 + i] = 0x18; PAT[0x11 + i] = 0; PAT[0x21 + i] = 0; }
    PAT[0] = 0;
    M16(PAT_A + 0x34u) = 0;
    M16(PAT_A + 0x36u) = 0xffff;
    zero(S.cut, 8);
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
    put_cut(n, S.val);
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

static int held(u32 id) { return KEY(id) >= 3; }
static int down(u32 id)
{
    if (id != K_TIME) S.tm_down = 0; /* another key cancels the TIME gesture */
    int fn = held(K_FN);
    if (id >= 4 && id <= 16) {
        u8 semi = (u8)(id - 4u);
        if (S.open && fn) { S.val = semi + 1u; if (S.aud) both(S.val); return 1; }
        if (fn) { last_cut(semi + 1u, 0); return 1; }
        commit();
        if (!room()) return 1;
        S.open = 1; S.key = (u8)id; S.semi = semi;
        S.oct = (signed char)(held(K_UP) - held(K_DOWN));
        S.acc = S.slide = S.val = 0; S.len = 1;
        aud_on();
        return 1;
    }
    switch (id) {
    case K_DOWN: case K_UP: {
        int d = id == K_UP ? 1 : -1;
        if (!S.open) { if (fn) last_cut(0, d); return 1; }
        if (fn) {
            int c = S.val ? S.val + d : S.semi + 1;
            S.val = (u8)(c < 1 ? 1 : c > 13 ? 13 : c);
            both(S.val);
            return 1;
        }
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
    else if (id >= 4 && id <= K_UP) aud_off(); /* end of cutoff preview */
    if (id == K_TIME && S.tm_down) {
        S.tm_down = 0;
        if (!S.tm_long && room()) { begin(); step(0); } /* short: note off */
        S.tm_long = 0;
    }
}
static void leds(void)
{
    static const u16 led_hi[8] = { 0x4000, 0x1000, 0x400, 0x200, 0x80, 0x20, 0x8, 0x4 }; /* >> 8 */
    static const u8 whites[8] = { 4, 6, 8, 9, 11, 13, 15, 16 };
    u32 w = LEDS & ~(0x56af60u | 8u);
    if (S.open) {
        for (u32 i = 0; i < 8; i++) if (whites[i] == S.key) w |= (u32)led_hi[i] << 8;
        if (S.acc) w |= 0x40;
        if (S.slide) w |= 0x20;
        if (S.val) w |= 8;
        if (S.oct > 0) w |= 0x100;
        if (S.oct < 0) w |= 0x200;
    }
    else if (S.tm_down && S.tm_long && S.nidx && PAT[0x20 + S.nidx]) w |= 0x20; /* show the slide */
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
