/* The step player: hooks in the stock sequencer, called in place of a stock function. */

/* What a note plays: a one-shot goes before a held key, a held key before the pattern.
 * A filter snap leaves the repeats alone. */
static u32 key_sub(u32 key) { return key > K_LOW_C ? key - K_LOW_CIS : 0; } /* C..C': straight on the white keys, triplets on the black ones; C# has none */
static u32 sub_of(u32 n)
{
    u32 key = S.hit > HIT_SNAP ? S.hit : S.live_sub_key;
    return key ? key_sub(key) : get_max(S.x.sub, n, 4, SUB_MAX);
}
static u32 fx_of(u32 n) { u32 key = S.live_fx_key; return key ? key - K_LOW_C : get_max(S.x.fx, n, 4, FX_MAX); }
static u32 hit_punch(u32 punch)
{
    if (S.hit == HIT_SNAP || S.hit == HIT_HARMONIC) punch |= 1u;
    if (S.hit == HIT_DIVE) punch = (punch & 3u) | 5u;
    return punch;
}

static void play(u32 note, u32 n)
{
    punch_wait();
    S.rep_count = 0;              /* the previous step must not fire into the new note */
    if (S.ring_on) ring_stop();   /* slide out of a ring: stock sets the gate right after this */
    S.note = (u8)note; S.note_ix = (u8)n;
    S.vib = (u8)get(S.x.vib, n, 1);
    S.lfo = (u8)get(S.x.lfo, n, 4);
    S.lfo_depth = (u8)get(S.x.lfo_depth, n, 4);
    move_note(n);
    S.filter_start = (u16)filter_level(0, step_ticks());
    st_set_note(note);
    modulate(note, fx_of(n));
    cutoff(S.filter_on, S.filter_start);
    S.hit = S.hit_next; S.hit_next = 0;
    punch_start(note, hit_punch(S.live_punch ? S.live_punch : get(S.x.punch, n, 4)));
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
    repeats_start(sub_of(0), len);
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
        if (S.move) { S.move = MOVE_NONE; S.mv_from = S.mv_to; }
    } else if (kind == NOTE) {
        S.sounding = 1;
        repeats_start(sub_of(S.note_ix), step_ticks());
    } else if (S.mv_step < 15u) { /* tie: keep repeating */
        S.mv_step++;
        u32 before = S.rep_sub, sub = before;
        if (S.hit) { S.hit = 0; sub = sub_of(S.note_ix); }
        if (before || sub) {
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
