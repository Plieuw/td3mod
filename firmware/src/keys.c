/* Every key scan, between the stock scan and the stock dispatch. */

static int scan_keys(int mode) /* gives 1 if anything changed */
{
    int changed = 0;
    for (u32 id = 0; id < KEYS; id++) {
        u32 state = KEY(id), bit = 1u << id;
        if (state == 3) {
            S.own_keys &= ~bit;
            changed = 1;
            if (S.entry ? entry_down(id) : mode != LIVE_BUSY && live_down(id, mode)) {
                S.own_keys |= bit;
                if (KEY(id) == 3) KEY(id) = 4;
            }
        } else if (S.own_keys & bit) {
            if (state == 1) {
                KEY(id) = 0;
                S.own_keys &= ~bit;
                changed = 1;
                live_end(id);
                if (S.entry) entry_up(id); else live_up(id);
            } else if (state == 5) KEY(id) = 6; /* no key repeat */
        }
    }
    return changed;
}
void hk_dispatch(void)
{
    if (UI == 1 && MODE == 3 && !PLAYING && !TAP) {
        if (!S.entry) entry_begin();
    } else {
        if (S.entry) { S.entry = 0; S.open = 0; preview_stop(); }
        if (!PLAYING) { S.sounding = 0; quiet(); }
    }
    int mode = live_mode();
    live_begin(mode);
    if (S.hold < 1000) S.hold++;
    int changed = scan_keys(mode);
    if (S.entry) entry_tick(changed);
    st_dispatch();
}
