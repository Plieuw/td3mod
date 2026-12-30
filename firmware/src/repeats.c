/* Subdivisions: the gate is repeated from the 100 us interrupt, MIDI follows from the main loop.
 * Ring modulation runs along as a subdivision that only counts the position in the step. */

/* ---- ring modulation: a spare timer switches the gate, so the VCA, at a whole multiple of
 * the note. Every sideband is then a harmonic of the note.
 * FM: the same timer moves the pitch up and down instead, by the depth of the LFO. ---- */
static void ring_stop(void)
{
    S.ring_on = 0; /* from here on the interrupt leaves the gate alone */
    M32(TIM_RING + T_START) = 0;
    fm(0);
}
#define SEMITONE 255u /* of the pitch CV: note 0 at 0, full at note 65. FM goes up to 26 up and down, as far as that allows */
static void ring_start(u32 sub)
{
    ring_stop();
    if (sub >= FM) {
        u32 semi = 2u * lfo_depth(), note = S.note, top = (note > 32u ? 65u - note : note) - 2u; /* room for pitch bend and vibrato */
        fm((int)pitch_scale((semi > top ? top : semi) * SEMITONE));
    }
    RCU_APB2 |= 1u << 17;
    st_irq_on(21, 0, 0);
    carrier(TIM_RING, 0x10000u, note_period(S.note) / (2u * ring_times[sub - RING]));
    M32(TIM_RING + T_UPDATE) = 1;
    M32(TIM_RING + T_IRQ) = 0;
    M32(TIM_RING + T_IRQ_ON) = 1;
    S.ring_on = 1;
    M32(TIM_RING + T_START) = 1;
}
static void ring_end(void) { if (S.ring_on) { ring_stop(); gate_off(); } }
void hk_ring(void) /* TIMER15 */
{
    M32(TIM_RING + T_IRQ) = 0;
    if (!S.ring_on) return;
    if (S.fm_off) fm(-S.fm_off);
    else if (gate_is_on()) gate_off(); else gate_on();
}

#define RING_EDGES 8u /* the step in eighths; silent in the last one */

static void repeats_start(u32 sub, u32 len)
{
    u32 n = sub < RING ? sub_count[sub] : RING_EDGES / 2u, before = S.rep_sub;
    S.rep_count = 0; /* off while changing: the 100 us interrupt preempts this one */
    S.rep_sub = (u8)sub;
    S.rep_off_due = S.rep_on_due = 0;
    S.rep_phase = 0; S.rep_edge = 0; S.rep_grace = 100;
    S.rep_len = (u16)(len < 4u * n ? 4u * n : len > 60000u ? 60000u : len);
    if (sub < RING) ring_stop();
    else if (!S.ring_on || before != sub) ring_start(sub); /* a tied step runs on without a new phase */
    S.rep_count = n > 1 ? (u8)n : 0;
}
static void repeats_stop(void)
{
    S.rep_count = 0;
    ring_stop();
    S.rep_sub = 0;
    S.rep_off_due = S.rep_on_due = 0;
}
static void repeats_end(void) { S.rep_count = 0; ring_end(); }
static int holds_on(void) { return SEQ_SLIDE || st_step_kind(SEQ_STEP) == 1; } /* the note runs into the next step */

static void repeats_tick(void) /* 100 us */
{
    u32 n = S.rep_count;
    if (!n) return;
    if (S.rep_grace) S.rep_grace--;
    if (!PLAYING && !S.preview && !S.rep_grace) { repeats_end(); return; }
    /* phase in quarters of a repeat: 1 on, 3 off; ring modulation counts equal eighths */
    int ring = S.rep_sub >= RING;
    u32 edge = S.rep_edge, len = S.rep_len * (ring ? 2u : edge & 1u ? 3u : 1u), phase = S.rep_phase + 4u * n;
    if (phase < len) { S.rep_phase = phase; return; }
    S.rep_phase = phase - len;
    edge++;
    if (edge >= 2u * n) {
        if (!S.preview && !S.ring_on) { S.rep_count = 0; return; }
        edge = 0;
    }
    S.rep_edge = (u8)edge;
    if (ring) {
        if (edge == RING_EDGES - 1u && !S.preview && !holds_on()) repeats_end();
        return;
    }
    if (S.hit == HIT_BURST && !(BURST_SLOTS >> (edge >> 1) & 1u)) return;
    if (!(edge & 1u)) { gate_on(); S.rep_on_due = 1; }
    else if (edge != 2u * n - 1u || !SEQ_SLIDE || S.preview) { gate_off(); S.rep_off_due = 1; }
}
static void repeats_midi(void) /* main loop */
{
    if (!(S.rep_off_due || S.rep_on_due) || !usb_ready()) return;
    struct tx t; t.n = 0;
    u32 old = mask_seq(); /* the step interrupt must not cut into a message */
    if (LEG_FLAG) { add_off(&t); NOTE_MIDI = LEG_MIDI; NOTE_ON = 1; LEG_FLAG = 0; }
    if (S.rep_off_due && NOTE_ON) { add_off(&t); NOTE_ON = 0; }
    S.rep_off_due = 0;
    if (S.rep_on_due && (PLAYING || S.preview)) {
        if (NOTE_ON) add_off(&t);
        if (S.move > MOVE_SLIDE && S.rep_sub <= SUB_CC_MAX) {
            u32 v = filter_level(1, step_ticks());
            cutoff(1, v);
            add_cutoff(&t, 1, v);
        }
        add(&t, 0x90, S.midi_note, S.midi_vel);
        NOTE_MIDI = S.midi_note; NOTE_VEL = S.midi_vel; NOTE_ON = 1;
    }
    S.rep_on_due = 0;
    send(&t);
    unmask(old);
}
static void repeats_join(u32 sub) /* fall in with the running step, as if it had started with it */
{
    u32 pos = S.since;
    repeats_stop();
    repeats_start(sub, step_ticks());
    u32 n = sub < RING ? sub_count[sub] : RING_EDGES / 2u, len = S.rep_len;
    if (pos >= len) pos = len - 1u;
    u32 phase = pos * 4u * n, quarter = phase / len, edge, on, last = 2u * n - 1u;
    if (!sub || sub >= RING) { /* two equal halves */
        edge = quarter >> 1;
        quarter = edge * 2u;
    } else { /* one quarter on, three off */
        u32 off = (quarter & 3u) != 0;
        quarter = (quarter & ~3u) + off;
        edge = (quarter >> 1) + off;
    }
    on = sub >= RING ? edge != last : !(edge & 1u);
    if (edge == last && holds_on()) on = 1;
    S.rep_phase = phase - quarter * len;
    S.rep_edge = (u8)edge;
    if (on) {
        gate_on();
        S.rep_on_due = !NOTE_ON;
    } else {
        if (sub >= RING) { ring_stop(); S.rep_count = 0; }
        gate_off();
        S.rep_off_due = NOTE_ON != 0;
    }
}
