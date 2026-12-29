/* MIDI out: notes, and the cutoff as controllers for other synths. */

#define VEL_ACC 125u  /* also in build.py: accent >= 120 for the MB33 II */
#define VEL_NORM 63u  /* also in build.py: < 64 for Avalon and Devil Fish */

/* [0] = value of a step without cutoff, then up to 8 controllers, bit 7 = inverted (0 is open),
 * 0xff = unused. The web installer rewrites these bytes. */
#define CC_MAX 8u
__attribute__((used)) const volatile u8 cc_cfg[1 + CC_MAX] = { 40, 74, 0x80 | 107, 40, 50, 69, 0xff, 0xff, 0xff };

/* Messages are collected: a second USB transfer from the same interrupt would flush the first. */
#define TX_MAX (CC_MAX + 3u) /* two note offs (slide), the controllers and a note on */
struct tx { u32 usb[TX_MAX]; u8 din[TX_MAX * 3u]; u32 n; };
static void add(struct tx *t, u32 status, u32 a, u32 b)
{
    status |= OUT_CH & 15u;
    t->usb[t->n] = status >> 4 | status << 8 | a << 16 | b << 24;
    u8 *din = &t->din[3u * t->n++];
    din[0] = (u8)status; din[1] = (u8)a; din[2] = (u8)b;
}
static void add_off(struct tx *t) { add(t, 0x80, NOTE_MIDI, 0x40); }
static void send(struct tx *t) { if (t->n) { st_usb_tx(t->usb, t->n * 4u); st_din_tx(t->din, t->n * 3u); } }
static int usb_ready(void) { return USB_FREE || USB_STATE != 3; }

static u32 cc_value(u32 v) { u32 low = cc_cfg[0] & 0x7fu; return low + (127u - low) * v / (127u * 16u); } /* v as in cutoff() */
static void add_cc(struct tx *t, u32 i, u32 value)
{
    u32 cc = cc_cfg[i];
    if (cc != 0xffu) add(t, 0xb0, cc & 0x7fu, (cc & 0x80u) ? 127u - value : value);
}
static void add_cutoff(struct tx *t, int on, u32 v)
{
    if (S.cc_next) { S.cc_next = 0; S.cc_last = 0xff; } /* a gradual update was half way */
    if (!on && !S.cc_on) return; /* nothing for patterns without cutoff */
    v = cc_value(v);
    int same = S.cc_on && S.cc_last == v;
    S.cc_on = on != 0;
    if (same) return;
    S.cc_last = (u8)v;
    for (u32 i = 1; i <= CC_MAX; i++) add_cc(t, i, v);
}
/* The voice has already been triggered when stock gets here, so its timing is unchanged. */
static void note_out(u32 note, u32 vel, int legato)
{
    struct tx t; t.n = 0;
    S.rep_off_due = S.rep_on_due = 0;
    if (!legato && NOTE_ON) add_off(&t); /* the last repeat is still open */
    add_cutoff(&t, S.filter_on, S.filter_start);
    note = (note + 12u) & 0x7fu;
    add(&t, 0x90, note, vel);
    S.midi_note = (u8)note;
    S.midi_vel = (u8)vel;
    if (legato) { LEG_MIDI = (u8)note; LEG_FLAG = 1; } else { NOTE_MIDI = (u8)note; NOTE_ON = 1; }
    NOTE_VEL = (u8)vel;
    send(&t);
}
