/* Everything that moves during a note: cutoff movement, LFO and vibrato. */

#define VIBRATO_DIV 2 /* triangle of +-256 / 2: half a semitone (255 counts) up and down */

static u32 step_ticks(void) /* length of a step in 100 us */
{
    if (EXT_CLOCK) return S.step_len ? S.step_len : 1250u;
    u32 clocks = (M32(TIM_TEMPO + T_PRESCALE) + 1u) * (M32(TIM_TEMPO + T_PERIOD) + 1u);
    return clocks * (PAT_TRIPLET ? 8u : 6u) / 16800u;
}
static u32 step_kind(u32 step) { u32 m = PAT_MASKS >> step; return m & 0x10000u ? REST : m & 1u ? NOTE : TIE; }
static u32 lfo_rate(void) { return S.live_lfo ? S.live_lfo : S.lfo; }

static u32 cut_level(u32 cut) { return cut ? ((cut - 1u) * CUT_MAX + 6u) / 12u : 0; }
static void move_start(u32 move, u32 cut, u32 next) /* next: cutoff to slide to */
{
    u32 from = cut_level(cut);
    if (move == MOVE_CLOSE && !from) from = CUT_MAX;
    S.move = (u8)move;
    S.mv_step = 0; S.mv_steps = 1; S.mv_last = 0;
    S.mv_from = (u8)from;
    S.mv_to = (u8)(move == MOVE_SLIDE ? cut_level(next) : move == MOVE_OPEN ? CUT_MAX : 0);
    S.filter_on = cut || move || lfo_rate();
}
static u32 stored_cut(u32 n) { return get_max(S.x.cut, n, 4, 13); }
static void move_note(u32 n) /* note n of the pattern starts at SEQ_STEP */
{
    u32 move = get(S.x.move, n, 2), len = PAT_LEN, step = SEQ_STEP & 15u, next = 0;
    if (len > 16u) len = 16;
    if (move == MOVE_SLIDE) { /* from the last note to the first */
        u32 notes = 0;
        for (u32 i = 0; i < len; i++) if (step_kind(i) == NOTE) notes++;
        next = stored_cut(n + 1u < notes ? n + 1u : 0);
    }
    move_start(move, stored_cut(n), next);
    if (move) while (++step < len && step_kind(step) == TIE) S.mv_steps++;
}

static const u8 sub_count[] = { 1, 2, 3, 4, 8, 12 };    /* repeats per step */
static const u8 ring_times[] = { 2, 3, 4, 6, 8, 12 };   /* the next indexes: only octaves and fifths */
#define RING sizeof sub_count                           /* the first of those */
#define SUB_MAX (RING + sizeof ring_times - 1u)
#define SUB_CC_MAX 4u                                   /* the last one with a CC per repeat (8 repeats) */

/* opening of the filter, 0..CUT_MAX in 1/16, pos of len ticks into the given step */
static u32 filter_level(u32 step, u32 pos, u32 len)
{
    u32 v = S.mv_from * 16u, rate = lfo_rate(), sub = S.rep_sub;
    if (pos > len) pos = len;
    if (S.move) {
        u32 i, total;
        if (S.move > MOVE_SLIDE && sub && sub < RING) { /* one level per repeat */
            u32 n = sub_count[sub];
            i = !pos && !S.mv_step ? 0 : S.mv_step * n + (S.rep_count ? S.rep_edge >> 1 : n - 1u);
            total = n * S.mv_steps - 1u;
        } else {
            i = S.mv_step * len + pos;
            total = S.mv_steps * len;
        }
        int part = i >= total ? 256 : (int)(i * 256u / total);
        v += (u32)((S.mv_to - S.mv_from) * part / 16);
    }
    if (rate) { /* triangle, closed at START and running on under every note; a bar is 16 steps or 12 triplets */
        static const u8 depth[4] = { 40, 80, 20, 40 };
        u32 per = ((PAT_TRIPLET ? 12u : 16u) << (rate - 1u)) * len;
        u32 p = (PLAYING ? step * len + pos : S.ticks) % per * 512u / per;
        v += depth[S.x.depth >> 2 & 3u] * 16u * (p > 256u ? 512u - p : p) / 256u;
    }
    return v > CUT_MAX * 16u ? CUT_MAX * 16u : v;
}

static void motion_tick(void) /* main loop, about every ms, step interrupt masked */
{
    if (punch_has_cv()) return;
    int moves = S.move || lfo_rate();
    if (!S.vib) {
        if (S.pitch_per && PITCH_CV != S.pitch_set) pitch(0); /* stock moved it: pitch bend */
        if (!moves) return;
    }
    u32 pos = S.since, len = step_ticks();
    if (S.vib) { /* one cycle per step, starts at the note itself */
        u32 p = (pos % len * 1024u / len + 256u) & 1023u;
        pitch(((int)(p < 512u ? p : 1024u - p) - 256) / VIBRATO_DIV);
    }
    if (!moves) return;
    if (S.preview) { pos %= len; if (S.move > MOVE_SLIDE && S.rep_sub) pos = S.rep_edge ? pos | 1u : 0; }
    u32 v = filter_level(S.lfo_step, pos, len);
    cutoff(1, v);
    /* one controller at a time, so a note never waits for more than one message */
    if (++S.cc_wait < 6 || !usb_ready()) return;
    if (!S.cc_next) {
        S.cc_val = (u8)cc_value(v);
        if (S.cc_on && S.cc_val == S.cc_last) return;
        S.cc_next = 1; S.cc_on = 1;
    }
    struct tx t; t.n = 0;
    while (S.cc_next <= CC_MAX && !(t.n && cc_cfg[S.cc_next] != 0xffu)) add_cc(&t, S.cc_next++, S.cc_val); /* and skip the unused */
    send(&t);
    S.cc_wait = 0;
    if (S.cc_next > CC_MAX) { S.cc_next = 0; S.cc_last = S.cc_val; }
}
