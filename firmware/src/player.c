/* The step player: hooks in the stock sequencer, called in place of a stock function. */

/* ---- the extras of note n in the pattern ---- */
#define FX(packed, width, max) { offsetof(struct extras, packed), (width) << 4 | (max) }
static const struct { u8 at, width_max; } fx_table[sizeof(struct fx)] = {
    FX(cut, 4, 13), FX(sub, 4, SUB_MAX), FX(fx, 4, FX_MAX), FX(vib, 1, 1),
    FX(punch, 4, 15), FX(lfo, 4, LFO_MAX), FX(lfo_depth, 4, 13), FX(move, 2, 3)
};
static void fx_load(struct fx *to, u32 n)
{
    for (u32 i = 0; i < sizeof *to; i++) {
        u32 v = get((u8 *)&S.x + fx_table[i].at, n, fx_table[i].width_max >> 4);
        ((u8 *)to)[i] = v > (fx_table[i].width_max & 15u) ? 0 : (u8)v; /* unknown values count as 0 */
    }
}
static void fx_store(u32 n)
{
    for (u32 i = 0; i < sizeof S.ed; i++) put((u8 *)&S.x + fx_table[i].at, n, fx_table[i].width_max >> 4, ((u8 *)&S.ed)[i]);
}

/* What a note plays: a one-shot goes before a held key, a held key before the pattern.
 * A filter snap leaves the repeats alone. */
static u32 key_sub(u32 key) { return key > K_LOW_C ? key - K_LOW_CIS : 0; } /* C..C': straight on the white keys, triplets on the black ones; C# has none */
static u32 sub_now(void)
{
    u32 key = S.hit > HIT_SNAP ? S.hit : S.live_sub_key;
    return key ? key_sub(key) : S.now.sub;
}
static u32 fx_now(void) { u32 key = S.live_fx_key; return key ? key - K_LOW_C : S.now.fx; }
static u32 hit_punch(u32 punch)
{
    if (S.hit == HIT_SNAP || S.hit == HIT_HARMONIC) punch |= 1u;
    if (S.hit == HIT_DIVE) punch = (punch & 3u) | 5u;
    return punch;
}

static void sound(u32 note, u32 next_cut) /* everything but the gate, as in S.now */
{
    punch_wait();
    repeats_stop();
    S.note = (u8)note;
    move_start(next_cut);
    S.filter_start = (u16)filter_level(0, step_ticks());
    st_set_note(note);
    modulate(note, fx_now());
    cutoff(S.filter_on, S.filter_start);
    punch_start(note, hit_punch(S.live_punch ? S.live_punch : S.now.punch));
}
static void play(u32 note, u32 n) /* note n of the pattern starts at SEQ_STEP */
{
    u32 len = PAT_LEN > 16u ? 16u : PAT_LEN, step = SEQ_STEP & 15u, notes = 0;
    struct fx next;
    for (u32 i = 0; i < len; i++) notes += step_kind(i) == NOTE;
    fx_load(&next, n + 1u < notes ? n + 1u : 0); /* from the last note to the first */
    fx_load(&S.now, n);
    S.hit = S.hit_next; S.hit_next = 0;
    sound(note, next.cut);
    while (++step < len && step_kind(step) == TIE) S.mv_steps++;
}
void hk_first_note(u32 note) { S.lfo_phase = S.lfo_last = 0; S.ticks = 0; play(note, 0); } /* START */
void hk_step_note(u32 note) { lfo_advance(); play(note, SEQ_NOTE); }

void hk_note_on(u32 note, u32 vel) { note_out(note, vel, 0); }
void hk_note_leg(u32 note, u32 vel) { note_out(note, vel, NOTE_ON != 0); }
void hk_first_on(u32 note, u32 vel)
{
    note_out(note, vel, 0);
    S.since = 0; S.step_len = 0; S.mv_last = 0;
    S.sounding = 1;
    u32 len = step_ticks(); /* the first step starts with a clock tick already spent */
    if (!EXT_CLOCK) { S.since = (u16)(len / (PAT_TRIPLET ? 8u : 6u)); len -= S.since; }
    repeats_start(sub_now(), len);
}
void hk_half(void) /* halfway a step: gate and note off, unless it is repeated or holds on */
{
    if (!S.rep_sub && !holds_on()) {
        gate_off();
        if (NOTE_ON) st_note_off(NOTE_MIDI);
    }
    st_trig_tail();
}
void hk_step_end(void) /* between two steps: the new note is known, the step counter not yet moved on */
{
    u32 kind = step_kind(SEQ_STEP & 15u);
    S.step_len = S.since; S.since = 0; S.mv_last = 0;
    if (kind != NOTE) lfo_advance(); /* else hk_step_note already did, at the speed of the note before */
    if (kind == REST) { /* a pending note off still goes out */
        repeats_end();
        S.sounding = S.rep_sub = S.hit = 0;
        if (S.now.move) { S.now.move = MOVE_NONE; S.mv_from = S.mv_to; }
    } else if (kind == NOTE) {
        S.sounding = 1;
        repeats_start(sub_now(), step_ticks());
    } else if (S.sounding && S.mv_step < 15u) { /* tie: keep repeating, but not after a rest */
        S.mv_step++;
        S.hit = 0; /* a one-shot lasts one step */
        u32 sub = sub_now();
        if (S.rep_sub || sub) {
            repeats_start(sub, step_ticks());
            if (!S.ring_on) gate_on();
            S.rep_on_due = sub < RING && (sub || !NOTE_ON);
        }
    }
    st_trig_tail();
}
void hk_fast(void) /* TIMER14, 100 us, highest priority: no MIDI from here */
{
    S.ticks++;
    if (S.since < 60000u) S.since++;
    punch_tick();
    repeats_tick();
    st_fast();
}
void hk_main(void) /* main loop */
{
    repeats_midi();
    if ((PLAYING || S.preview) && (u16)(S.since - S.mv_last) >= 10u) {
        u32 old = mask_seq();
        S.mv_last = S.since;
        motion_tick();
        unmask(old);
    }
    st_main();
}
