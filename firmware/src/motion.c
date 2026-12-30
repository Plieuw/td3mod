/* Everything that moves during a note: cutoff movement, LFO and vibrato. */

#define VIBRATO_DIV 2 /* triangle of +-256 / 2: half a semitone (255 counts) up and down */

static u32 step_ticks(void) /* length of a step in 100 us */
{
    if (EXT_CLOCK) return S.step_len ? S.step_len : 1250u;
    u32 clocks = (M32(TIM_TEMPO + T_PRESCALE) + 1u) * (M32(TIM_TEMPO + T_PERIOD) + 1u);
    return clocks * (PAT_TRIPLET ? 8u : 6u) / 16800u;
}
static u32 step_kind(u32 step) { u32 m = PAT_MASKS >> step; return m & 0x10000u ? REST : m & 1u ? NOTE : TIE; }

/* ---- LFO: there is one, and it always runs on. A note only sets how fast it goes from there
 * and how much of it is heard; under a note without LFO it goes on silently at the last speed. ---- */
#define LFO_CYCLE 384u  /* a multiple of all speeds, so it never drifts from the steps */
#define LFO_16 8u       /* index of 16 steps */
#define LFO_HALF 7u     /* depth */
static const u8 lfo_steps[] = { 16, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 64, 128 }; /* per cycle; [0]: none chosen yet */
#define LFO_MAX (sizeof lfo_steps - 1u)
static u32 lfo_speed(void) { return S.live_lfo ? S.live_lfo : S.lfo; } /* 0 = not heard */
static u32 lfo_period(void)
{
    u32 speed = lfo_speed();
    if (speed) S.lfo_last = (u8)speed;
    return lfo_steps[S.lfo_last];
}
static void lfo_advance(void) { S.lfo_phase = (u16)((S.lfo_phase + LFO_CYCLE / lfo_period()) % LFO_CYCLE); } /* one step */
static u32 lfo_depth(void) { return S.lfo_depth ? S.lfo_depth : LFO_HALF; }
static u32 lfo_level(u32 pos, u32 len) /* triangle, starts closed at START; 0..CUT_MAX in 1/16 */
{
    u32 steps = lfo_period(), cycle = LFO_CYCLE * len;
    if (!PLAYING) pos = S.ticks % (steps * len);
    u32 at = (S.lfo_phase * len + LFO_CYCLE / steps * pos) % cycle;
    if (at > cycle / 2u) at = cycle - at;
    return lfo_depth() * (CUT_MAX * 16u / 13u) * (at / (len * 3u / 4u)) / 256u;
}

static u32 cut_level(u32 cut) { return cut ? ((cut - 1u) * CUT_MAX + 6u) / 12u : 0; }
static void move_start(u32 move, u32 cut, u32 next) /* next: cutoff to slide to */
{
    u32 from = cut_level(cut);
    if (move == MOVE_CLOSE && !from) from = CUT_MAX;
    S.move = (u8)move;
    S.mv_step = 0; S.mv_steps = 1; S.mv_last = 0;
    S.mv_from = (u8)from;
    S.mv_to = (u8)(move == MOVE_SLIDE ? cut_level(next) : move == MOVE_OPEN ? CUT_MAX : 0);
    S.filter_on = cut || move || lfo_speed();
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
static const u8 ring_times[] = { 2, 4, 8, 1, 2, 3 };    /* the next indexes: 3 x ring modulation, 3 x FM */
#define RING sizeof sub_count                           /* the first of those */
#define FM (RING + 3u)
#define SUB_MAX (RING + sizeof ring_times - 1u)
#define SUB_CC_MAX 4u                                   /* the last one with a CC per repeat (8 repeats) */

/* opening of the filter, 0..CUT_MAX in 1/16, pos of len ticks into the step */
static u32 filter_level(u32 pos, u32 len)
{
    u32 v = S.mv_from * 16u, sub = S.rep_sub;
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
    if (lfo_speed()) v += lfo_level(pos, len);
    return v > CUT_MAX * 16u ? CUT_MAX * 16u : v;
}

static void motion_tick(void) /* main loop, about every ms, step interrupt masked */
{
    if (punch_has_cv()) return;
    int moves = S.move || lfo_speed();
    u32 pos = S.since, len = step_ticks();
    int bend = 0;
    if (S.vib) { /* one cycle per step, starts at the note itself */
        u32 p = (pos % len * 1024u / len + 256u) & 1023u;
        bend = ((int)(p < 512u ? p : 1024u - p) - 256) / VIBRATO_DIV;
    }
    pitch(bend); /* also without: stock may have moved it, by pitch bend */
    if (!moves) return;
    if (S.preview) { pos %= len; if (S.move > MOVE_SLIDE && S.rep_sub) pos = S.rep_edge ? pos | 1u : 0; }
    u32 v = filter_level(pos, len);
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
