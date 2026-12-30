/* Step entry: PITCH MODE while stopped in PATTERN WRITE. */

static int held(u32 id) { return KEY(id) >= 3; }

/* ---- the note being edited and its place in the extras ---- */
#define ATTR(packed, field, width, max) { offsetof(struct extras, packed), offsetof(struct state, field), (width) << 4 | (max) }
static const u8 attrs[][3] = {
    ATTR(cut, ed_cut, 4, 13), ATTR(sub, ed_sub, 4, SUB_MAX), ATTR(fx, ed_fx, 4, FX_MAX), ATTR(vib, ed_vib, 1, 1),
    ATTR(punch, ed_punch, 4, 15), ATTR(lfo, ed_lfo, 4, LFO_MAX), ATTR(lfo_depth, ed_lfo_depth, 4, 13),
    ATTR(move, ed_move, 2, 3)
};
enum { ATTR_LOAD, ATTR_STORE, ATTR_CLEAR };
static __attribute__((noinline, noclone)) void ed_attrs(u32 n, int what)
{
    for (const u8 *a = attrs[0]; a != attrs[sizeof attrs / sizeof attrs[0]]; a += 3) {
        volatile u8 *packed = (volatile u8 *)&S.x + a[0], *field = (volatile u8 *)&S + a[1];
        u32 width = a[2] >> 4;
        if (what == ATTR_STORE) put(packed, n, width, *field);
        else *field = what == ATTR_CLEAR ? 0 : (u8)get_max(packed, n, width, a[2] & 15u);
    }
}
static void ed_clear(void)
{
    S.ed_oct = 0; S.ed_acc = S.ed_slide = 0;
    S.ed_len = 1;
    ed_attrs(0, ATTR_CLEAR);
}
static void ed_store(u32 n)
{
    PAT_NOTE[n] = (u8)(ed_note() | (S.ed_semi == 12 ? 0x80u : 0)); /* stock marks the high C key */
    PAT_ACC[n] = S.ed_acc;
    PAT_SLIDE[n] = S.ed_slide;
    ed_attrs(n, ATTR_STORE);
    DIRTY = 1;
}
static void ed_load(u32 n) /* the last note, just before pos */
{
    u32 note = PAT_NOTE[n], step = S.pos;
    u32 semi = (note & 0x80u) ? 12 : note % 12u;
    S.ed_semi = (u8)semi;
    S.ed_oct = (signed char)((int)((note & 0x7fu) - semi) / 12 - 2);
    S.ed_acc = PAT_ACC[n];
    S.ed_slide = PAT_SLIDE[n];
    ed_attrs(n, ATTR_LOAD);
    S.ed_len = 1;
    while (step) {
        u32 kind = step_kind(--step);
        if (kind == NOTE) break;
        if (kind == TIE) S.ed_len++;
    }
}
static void edited(void) /* hear it; a released note is already in the pattern */
{
    if (!S.open) {
        if (!S.notes) return;
        ed_store(S.notes - 1u);
    }
    preview();
}

/* ---- the pattern ---- */
static void entry_start(void) /* the first input replaces the old pattern */
{
    if (!S.fresh) return;
    for (u32 i = 0; i < 16; i++) { PAT_NOTE[i] = 0x18; PAT_ACC[i] = 0; PAT_SLIDE[i] = 0; }
    PAT[0] = 0;
    PAT_MASKS = PAT_CLEARED;
    clear_extras();
    S.fresh = S.pos = S.notes = 0;
}
static u32 room(void) { return S.fresh ? 16u : 16u - S.pos; }
static void set_step(u32 pos, u32 kind)
{
    u32 bit = 1u << pos, masks = PAT_MASKS & ~(bit | bit << 16);
    if (kind == NOTE) masks |= bit;
    if (kind == REST) masks |= bit << 16;
    PAT_MASKS = masks;
    PAT_LEN = S.pos ? S.pos : 1;
    DIRTY = 1;
}
static void add_step(u32 kind) { set_step(S.pos++, kind); }
static void commit(void) /* the held note goes into the pattern */
{
    if (!S.open) return;
    S.open = 0;
    S.released = 1;
    entry_start();
    ed_store(S.notes++ & 15u);
    add_step(NOTE);
    for (u32 i = 1; i < S.ed_len && room(); i++) add_step(TIE);
}
static void rest(void) { preview_stop(); if (room()) { entry_start(); add_step(REST); } }
static void undo(void)
{
    if (S.pos) {
        u32 kind = step_kind(--S.pos);
        set_step(S.pos, REST);
        if (kind == TIE && S.ed_len > 1) S.ed_len--;
        if (kind == NOTE && S.notes && --S.notes) ed_load(S.notes - 1u);
    }
    if (S.pos && S.notes && step_kind(S.pos - 1u) != REST) preview(); else preview_stop();
}
static void repeat_note(void) /* the last note once more, as a step of its own */
{
    if (!room()) return;
    S.ed_len = S.open = 1;
    commit();
    preview();
}
static void stock_tap(u32 id) /* have stock see a key pressed and released */
{
    KEY(id) = 3; st_dispatch();
    KEY(id) = 1; st_dispatch();
    KEY(id) = 0;
}
static void leave(void)
{
    commit();
    preview_stop();
    S.entry = 0;
    u8 fn = KEY(K_FN);
    FN_COMBO = 0;
    stock_tap(K_FN); /* back to normal mode */
    KEY(K_FN) = fn;
    st_save();       /* now, instead of up to a second later */
}

/* ---- changes to the note ---- */
static void set_cut(int cut)
{
    S.ed_cut = (u8)(cut < 1 ? 1 : cut > 13 ? 13 : cut);
    if (S.open) preview_filter(); else edited(); /* a held note only moves the filter */
}
#define TAP_LFO 0x80u /* in tap_key: ACCENT / TIME pressed with FUNCTION */
static void set_lfo(int depth, u32 key) /* key 1..13, or 0: the next one */
{
    if (!S.open && !S.notes) return;
    if (depth) S.ed_lfo_depth = (u8)(key ? key : S.ed_lfo_depth > 12 ? 4 : S.ed_lfo_depth + 3u);
    else S.ed_lfo = (u8)(key ? key - 1u : S.ed_lfo < LFO_MAX ? S.ed_lfo + 1u : 0);
    /* the first one chosen brings a usual value for the other */
    if (!S.ed_lfo_depth) S.ed_lfo_depth = LFO_HALF;
    if (depth && !S.ed_lfo && S.ed_sub < FM) S.ed_lfo = LFO_16;
    edited();
}
/* a punch with the level of the held button changed: C off, D, E, F and up */
static u8 punch_level(u32 punch, u32 semi)
{
    u32 level = (semi + 1u) >> 1;
    if (level > 3u) level = 3;
    S.tap_key = 0;
    return (u8)(held(K_ACC) ? (punch & 0x8cu) | level : (punch & 0x83u) | level << 2);
}

/* ---- keys; the answer of entry_down: keep this key from stock ---- */
static int fn_down(u32 id) /* with FUNCTION: cutoff; gives 0 if the key does the same as without */
{
    S.tap_key = 0;
    if (id == K_ACC || id == K_TIME) { /* LFO speed / depth: with a key, or the next one on release */
        S.lfo_view = id == K_TIME ? 2 : 1;
        S.tap_key = (u8)(id | TAP_LFO);
        return 1;
    }
    if (IS_NOTE_KEY(id) && (held(K_ACC) || held(K_TIME))) { set_lfo(held(K_TIME), id - K_LOW_C + 1u); return 1; }
    S.lfo_view = 0;
    if (id == K_SLIDE) { S.ed_move = (S.ed_move + 1u) & 3u; edited(); }
    else if (IS_NOTE_KEY(id)) set_cut((int)(id - K_LOW_C + 1u));
    else if (id == K_DOWN || id == K_UP) {
        S.octave_key = 0;
        set_cut(S.ed_cut ? S.ed_cut + (id == K_UP ? 1 : -1) : S.ed_semi + 1);
    }
    else return 0;
    return 1;
}
static void note_key_down(u32 id)
{
    u32 semi = id - K_LOW_C;
    if (held(K_UP)) {
        S.octave_key = 0;
        if (id != K_LOW_CIS) { S.ed_sub = (u8)key_sub(id); edited(); }
    } else if (held(K_DOWN)) {
        S.octave_key = 0;
        int listen = S.fresh && !S.open; /* nothing entered yet: only let it hear, on a low C */
        if (listen) { ed_clear(); S.ed_semi = 0; }
        S.ed_fx = (u8)semi;
        if (listen) preview(); else edited();
    } else if (held(K_ACC) || held(K_SLIDE)) {
        S.ed_punch = punch_level(S.ed_punch, semi);
        edited();
    } else {
        commit();
        if (!room()) return;
        entry_start();
        S.open = 1; S.open_key = (u8)id;
        ed_clear();
        S.ed_semi = (u8)semi;
        preview();
    }
}
static int entry_down(u32 id)
{
    int fn = held(K_FN);
    if (id != K_TIME) S.time_state = TIME_IDLE; /* another key cancels the TIME gesture */
    if (fn) { if (fn_down(id)) return 1; }
    S.lfo_view = 0;
    if (IS_NOTE_KEY(id)) { note_key_down(id); return 1; }
    switch (id) {
    case K_DOWN: case K_UP:
        S.octave_key = (u8)id; /* octave on release, unless used with a key */
        if (KEY(K_DOWN + K_UP - id) > 3) { S.octave_key = 0; S.ed_vib ^= 1; edited(); } /* both: vibrato */
        break;
    case K_ACC: case K_SLIDE:
        S.tap_key = (u8)id; /* on / off on release, unless used with a key */
        return S.open || !S.fresh;
    case K_TIME: case K_WRITE:
        if (S.open) { if (S.ed_len < room()) S.ed_len++; preview(); } /* tie */
        else if (id == K_TIME) { S.time_state = TIME_PRESSED; S.hold = 0; } /* rest, or slide if held */
        else if (S.fresh) return 0;
        else if (S.notes) repeat_note();
        else rest();
        break;
    case K_BACK:
        if (S.open) break;
        if (S.fresh) return 0;
        undo();
        break;
    case K_PITCH: leave(); break;
    case K_START: leave(); return 0;
    } /* neither FUNCTION nor CLEAR leaves step entry */
    return 1;
}
static void entry_up(u32 id)
{
    if (id == K_CLEAR) return; /* 0 also means no octave_key or tap_key */
    if (S.open) {
        if (id == S.open_key) commit();
        else if (id == S.tap_key) { if (id == K_ACC) S.ed_acc ^= 1; else S.ed_slide ^= 1; preview(); }
    } else if (id >= K_LOW_C) S.released = 1;
    if (S.tap_key == (id | TAP_LFO)) { S.tap_key = 0; set_lfo(id == K_TIME, 0); }
    if (id == S.octave_key) {
        int oct = S.ed_oct + (id == K_UP ? 1 : -1);
        S.octave_key = 0;
        if (S.open && oct >= -1 && oct <= 1) { S.ed_oct = (signed char)oct; preview(); }
    }
    if (id == K_TIME) {
        if (S.time_state == TIME_PRESSED) rest();
        S.time_state = TIME_IDLE;
    }
}
static int time_held(void) /* TIME for 400 ms: slide of the last note on / off */
{
    if (S.time_state != TIME_PRESSED || S.hold < 80) return 0;
    S.time_state = TIME_LONG;
    if (!S.notes) return 0;
    S.ed_slide ^= 1;
    edited();
    return 1;
}

/* ---- lights ---- */
static void entry_leds(void)
{
    u32 w = LEDS & ~(LED_KEYS | LED_UP | LED_DOWN | LED_ACC | LED_SLIDE | LED_FN);
    int fn = held(K_FN);
    if (S.open || S.notes) { /* the chosen key for the button that is held */
        if (fn) {
            static const u8 move[4] = { 0, LED_SLIDE >> 4, LED_UP >> 4, LED_DOWN >> 4 };
            if (S.ed_cut && !S.lfo_view) w |= LED_KEY(S.ed_cut - 1u);
            w |= (u32)move[S.ed_move] << 4;
        }
        else if (held(K_DOWN)) w |= LED_KEY(S.ed_fx);
        else if (held(K_UP)) w |= LED_KEY(S.ed_sub ? S.ed_sub + 1u : 0);
        else if (S.open) w |= LED_KEY(S.ed_semi);
    }
    if (S.lfo_view && fn) {
        if (S.ed_lfo) w |= LED_ACC;
        w |= LED_KEY(S.lfo_view == 1 ? S.ed_lfo : S.ed_lfo_depth ? S.ed_lfo_depth - 1u : 0);
    } else if (S.open && !fn) {
        if (S.ed_acc) w |= LED_ACC;
        if (S.ed_slide) w |= LED_SLIDE;
        if (S.ed_cut) w |= LED_FN;
        if (S.ed_oct > 0) w |= LED_UP;
        if (S.ed_oct < 0) w |= LED_DOWN;
        if (S.ed_vib) w |= LED_UP | LED_DOWN;
    } else if (S.time_state == TIME_LONG && S.notes && S.ed_slide) w |= LED_SLIDE;
    LEDS = w;
}
static void entry_begin(void)
{
    S.entry = S.fresh = 1;
    S.live_fx_key = S.live_sub_key = S.live_punch = S.live_lfo = 0;
    S.open = S.pos = S.notes = S.time_state = 0;
}
static void entry_tick(int changed) /* after the keys */
{
    preview_tick();
    changed |= time_held();
    if ((!S.fresh || S.open) && (changed || S.open)) entry_leds(); /* nothing entered yet: stock lights */
}
