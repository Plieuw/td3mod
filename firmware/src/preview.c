/* Every input in step entry is heard. The ed_ fields hold the note, so a held note and the
 * last one entered are edited and heard by the same code. */

static u32 ed_note(void)
{
    int n = 24 + S.ed_semi + 12 * S.ed_oct;
    return n < 12 ? 12 : n > 48 ? 48 : (u32)n;
}
static void cutoff_both(int on, u32 v) /* the filter and MIDI */
{
    struct tx t; t.n = 0;
    cutoff(on, v);
    add_cutoff(&t, on, v);
    send(&t);
}
static void preview_filter(void) /* a slide has no next note yet and stays where it is */
{
    S.now = S.ed;
    move_start(S.now.cut);
    cutoff_both(S.filter_on, filter_level(0, step_ticks()));
}
static void preview(void)
{
    u32 note = ed_note();
    S.now = S.ed;
    S.since = 0;
    if (S.preview && S.now.sub) gate_off();
    sound(note, S.now.cut);
    st_gate_on(0x19);
    if (S.ed_acc) accent_on(); else accent_off();
    note_out(note, S.ed_acc ? VEL_ACC : VEL_NORM, 0);
    S.preview = 1; S.released = 0;
    if (S.now.sub) repeats_start(S.now.sub, step_ticks());
}
static void quiet(void) /* everything the add-on does to the sound back to stock */
{
    S.hit_next = S.hit = 0;
    punch_wait();
    if (S.now.vib) pitch(0);
    S.now.vib = 0;
    modulate(0, 0);
    S.now.move = MOVE_NONE; S.mv_from = 0; S.lfo_phase = 0;
    cutoff_both(0, 0);
}
static void preview_stop(void)
{
    if (!S.preview) return;
    repeats_stop();
    S.preview = 0;
    st_all_off();
    st_note_off(S.midi_note);
    quiet();
}
static void preview_tick(void) /* a released note lasts as long as it will in the pattern */
{
    if (!S.preview || !S.released) return;
    u32 step = step_ticks(), len = S.ed_len * step;
    if (!S.rep_sub) len -= step / 2u;
    if (S.since >= (len > 59999u ? 59999u : len)) preview_stop();
}
