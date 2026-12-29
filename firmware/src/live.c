/* Punch-in FX, outside step entry: a button and a key, on while the key is held. */

#define BLACK_KEYS 0x54au

static int live_mode(void)
{
    if (S.entry || UI || TAP || held(K_FN)) return LIVE_BUSY; /* the keys are for something else */
    return held(K_DOWN) ? LIVE_FX : held(K_UP) ? LIVE_SUB : PLAYING ? LIVE_PLAY : LIVE_IDLE;
}

/* ---- change it under the sounding note, now and again on release ---- */
static void tone_now(int fx) /* fx = 0: the effect stays, so leave its carrier alone */
{
    if (!PLAYING || !S.note) return;
    punch_wait();
    if (fx) modulate(S.note, fx_of(S.note_ix));
    cutoff(S.filter_on, filter_level(S.lfo_step, S.since, step_ticks()));
}
static void live_fx(u32 key) { S.live_fx_key = (u8)key; tone_now(1); }
static void live_lfo(u32 rate) { S.live_lfo = (u8)rate; S.filter_on |= rate; tone_now(0); } /* 1 = one bar */
static void live_sub(u32 key)
{
    S.live_sub_key = (u8)key;
    if (S.hit <= HIT_SNAP && PLAYING && S.sounding) repeats_join(sub_of(S.note_ix));
}

static int live_down(u32 id, int mode) /* 1 = keep this key from stock */
{
    if (IS_NOTE_KEY(id)) {
        u32 semi = id - K_LOW_C, old = mask_seq();
        if (mode == LIVE_FX && id == K_LOW_CIS && held(K_UP)) live_lfo(1);
        else if (mode == LIVE_FX) live_fx(id);
        else if (mode == LIVE_SUB && !(BLACK_KEYS >> semi & 1u)) live_sub(id);
        else if (mode == LIVE_SUB) { if (PLAYING) S.hit_next = (u8)id; }
        else if (S.live_punch) S.live_punch = punch_level(S.live_punch, semi);
        else id = 0;
        unmask(old);
        return id != 0;
    }
    if (!PLAYING || (id != K_ACC && id != K_SLIDE)) return 0;
    S.live_punch |= id == K_ACC ? 0x83u : 0x84u;
    S.tap_key = (u8)id; S.hold = 0;
    return 1;
}
static void live_up(u32 id)
{
    if (id != K_ACC && id != K_SLIDE) return;
    S.live_punch = held(K_ACC + K_SLIDE - id) ? S.live_punch & (id == K_ACC ? 0x8cu : 0x83u) : 0;
    if (S.tap_key == id && S.hold < 30) stock_tap(id); /* short tap: section A / B as usual */
}
static void live_end(u32 id) /* also when step entry started in the meantime */
{
    u32 old = mask_seq();
    if (id == S.live_fx_key) live_fx(0);
    if (id == S.live_sub_key) live_sub(0);
    if (id == K_LOW_CIS && S.live_lfo) live_lfo(0);
    unmask(old);
}

/* The keyboard shows the effect or, while playing, the note. Stock works out its lights anew every
 * 20 ms, so ours are put in at the end of that: the other lights stay as they are. */
void hk_led(void)
{
    st_led_status();
    u32 mode = S.live, key = S.live_fx_key;
    if (mode <= LIVE_IDLE) return;
    if (mode == LIVE_SUB) key = S.hit_next ? S.hit_next : S.hit ? S.hit : S.live_sub_key;
    if (mode == LIVE_PLAY) key = !S.sounding ? 0 : S.note >= 36 && S.note % 12u == 0 ? K_HIGH_C : K_LOW_C + S.note % 12u;
    LEDS = (LEDS & ~LED_KEYS) | (key ? LED_KEY(key - K_LOW_C) : 0);
}
static void live_begin(int mode) /* stock's own keys are kept, and back at once when it ends */
{
    if (mode > LIVE_IDLE && S.live <= LIVE_IDLE) S.saved_leds = LEDS & LED_KEYS;
    if (mode <= LIVE_IDLE && S.live > LIVE_IDLE) LEDS = (LEDS & ~LED_KEYS) | S.saved_leds;
    S.live = (u8)mode;
}
