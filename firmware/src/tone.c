/* Filter, pitch and the effects made with them.
 *
 * The chip never sees the audio, but both control voltages are PWM. Their carrier is normally
 * 10 or 25 kHz and filtered away. For an effect it runs at a ratio of the note, from the
 * crystal clock, so the ripple modulates the oscillator or the filter at audio rate. The
 * average voltage, so the pitch or the cutoff, stays the same. */

#define CUT_MAX 80u   /* opening of the filter, 127 = from the knob to fully open */
#define FILTER_OPEN (FILTER_FULL - 1u)

/* on = 0: knob only; v = 0..CUT_MAX in 1/16 opens the filter from there */
static void cutoff(int on, u32 v)
{
    if (!IS_MO) return;
    if (!on && !S.filter_per) {
        if (S.filter_ours) { FILTER_CV = S.filter_knob; S.filter_ours = 0; }
        return;
    }
    if (!S.filter_ours) { S.filter_knob = (u16)FILTER_CV; S.filter_ours = 1; }
    u32 cv = S.filter_knob > FILTER_OPEN ? FILTER_OPEN : S.filter_knob;
    cv += (FILTER_OPEN - cv) * v / (127u * 16u);
    FILTER_CV = S.filter_per ? cv * S.filter_per / FILTER_FULL : cv;
}

static u32 pitch_scale(u32 cv) { return S.pitch_per ? cv * S.pitch_per / PITCH_FULL : cv; }
/* FM adds fm_off to the pitch, which changes sign at every edge; fm_set is what it wrote last, so
 * a pitch written by anyone else is taken over as it is */
static u32 pitch_now(void) { u32 cv = PITCH_CV; return cv == S.fm_set ? cv - (u32)S.fm_off : cv; }
static void fm(int off) { u32 cv = pitch_now(); S.fm_off = off; PITCH_CV = S.fm_set = cv + (u32)off; }
static void pitch(int bend) /* the last pitch from stock + bend, at the current carrier */
{
    irq_off(); /* FM interrupts everything */
    u32 cv = pitch_now();
    if (cv != S.pitch_set) S.pitch_base = (u16)cv;
    S.pitch_set = (u16)pitch_scale((u32)(S.pitch_base + bend));
    PITCH_CV = S.fm_set = S.pitch_set + (u32)S.fm_off;
    irq_on();
}

/* 168 MHz / C1..B1 */
static const u32 octave_period[12] = { 5137112, 4848788, 4576646, 4319778, 4077328, 3848485, 3632487, 3428611, 3236178, 3054545, 2883107, 2721291 };
static u32 note_period(u32 note) { return (octave_period[note % 12u] << 1) >> (note / 12u); }

/* set a timer to a period in clocks, 0 = back to stock; gives the period in counts, 0 = stock */
static u32 carrier(u32 timer, u32 stock, u32 clocks)
{
    u32 div = clocks / stock, counts = clocks ? clocks / (div + 1u) : stock;
    M32(timer + T_PRESCALE) = div;
    M32(timer + T_PERIOD) = counts - 1u;
    return clocks ? counts : 0;
}

/* per key, twice the ratio to the note:  C  C# D  D# E  F  F# G  G# A  A# B  C' */
static const u8 fx_ratio[] =            { 0, 1, 1, 2, 2, 3, 4, 4, 6, 6, 10, 8, 16 };
#define FX_MAX (sizeof fx_ratio - 1u)
#define FX_OSCILLATOR 0x1ab4u /* the white keys; the black ones modulate the filter, C is off */
static void modulate(u32 note, u32 fx) /* after st_set_note(), before cutoff() */
{
    if (!IS_MO || (!fx && !S.filter_per && !S.pitch_per)) return;
    if (S.now.vib && !S.pitch_per) pitch(0);
    u32 clocks = fx ? 2u * note_period(note) / fx_ratio[fx] : 0, osc = FX_OSCILLATOR >> fx & 1u;
    if (osc || S.pitch_per) {
        S.pitch_per = (u16)carrier(TIM_PITCH, PITCH_FULL, osc ? clocks : 0);
        pitch(0);
        M32(TIM_PITCH + T_UPDATE) = 1;
    }
    if (osc) clocks = 0;
    if (clocks || S.filter_per) {
        S.filter_per = (u16)carrier(TIM_FILTER, FILTER_FULL, clocks);
        cutoff(clocks != 0, 0);
        M32(TIM_FILTER + T_UPDATE) = 1;
    }
}

/* ---- punch: the first 4 to 12 ms of a note ----
 * ACCENT level, bit 0: filter fully open for 4 ms; bit 1: accent on and the gate pulsing for
 * 12 ms, which pumps the accent capacitor. SLIDE level: start 1 or 2 octaves higher (1, 2) or
 * an octave lower (3), then fall to the note through the slide capacitor. */
#define PUNCH_CV_END 40u
#define PUNCH_END 120u
static int punch_has_cv(void) { return S.punch_t && S.punch_t <= PUNCH_CV_END; } /* filter and pitch are not the note's own */
static void punch_wait(void) { while (punch_has_cv()) ; }
static void punch_start(u32 note, u32 punch)
{
    punch &= 15u;
    if (!IS_MO || !punch) return;
    S.punch = (u8)punch;
    S.punch_filter = (u16)FILTER_CV;
    S.punch_pitch = (u16)PITCH_CV;
    u32 jump = punch >> 2;
    if (jump) {
        note += jump == 3u ? -12u : 12u * jump;
        note = note < 12u ? 12u : note > 48u ? 48u : note;
        slide_cap_off();
        PITCH_CV = pitch_scale(NOTE_CV[note - 12u]);
    }
    S.punch_t = 1;
}
static void punch_tick(void) /* 100 us */
{
    u32 t = S.punch_t;
    if (!t) return;
    u32 level = S.punch & 3u, pulse = t % 20u;
    if ((level & 1u) && t <= PUNCH_CV_END)
        FILTER_CV = t == PUNCH_CV_END ? S.punch_filter : S.filter_per ? S.filter_per : FILTER_OPEN;
    if (t == PUNCH_CV_END && S.punch > 3u) { slide_cap_on(); PITCH_CV = S.punch_pitch; }
    if (level > 1u) {
        accent_on();
        if (!S.rep_count && (PLAYING || S.preview)) { if (pulse == 10u) gate_off(); if (!pulse) gate_on(); }
    }
    if (t == PUNCH_END) { if (level > 1u && S.midi_vel != VEL_ACC) accent_off(); t = -1u; }
    S.punch_t = (u8)(t + 1u);
}
