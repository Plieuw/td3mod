/* The extras travel with the pattern: load, save, copy, clear. */

#define PATTERNS_END 0x1000u
#define CUT_EE(addr) ((addr) + 0x38u)                  /* behind the pattern, left free by stock */
#define REC_EE(addr) (0x2800u + ((addr) >> 1))         /* unused by stock: 64 x 32 bytes */
#define LFO_EE(addr) (0x3400u + ((addr) >> 1))         /* also */
#define OLD_LFO_EE(addr) (0x3200u + ((addr) >> 3))     /* older versions: 2 bits of speed per note and a check */
#define LFO_CHECKED  (offsetof(struct extras, lfo_check) - offsetof(struct extras, lfo))
#define REC_CHECKED  (offsetof(struct extras, check) - offsetof(struct extras, sub))

static u8 checksum(const u8 *p, u32 n) { u8 x = 0x5a; while (n--) x ^= *p++; return x; }
/* vib and punch fill the record, so their check is in the high bits of marks; 0 = older version */
static u32 check_bits(const struct extras *x)
{
    u32 c = checksum(x->vib, sizeof x->vib + sizeof x->punch);
    return ((c ^ c << 4) & 0xf0u) | 0x80u;
}
static void clear_extras(void) { zero(&S.x, sizeof S.x); }

static void old_lfo(u32 addr) /* 1, 2 or 4 bars per note, depth for the whole pattern; before that also the speed */
{
    static const u8 speed[4] = { 0, LFO_16, LFO_16 + 2u, LFO_16 + 3u }, depth[4] = { LFO_HALF, 13, 4, LFO_HALF };
    u8 old[5];
    st_ee_read(addr, old, 5);
    int valid = checksum(old, 4) == old[4];
    for (u32 n = 0; n < 16; n++) {
        put(S.x.lfo, n, 4, speed[valid ? get(old, n, 2) : S.x.marks & 3u]);
        put(S.x.lfo_depth, n, 4, depth[S.x.marks >> 2 & 3u]);
    }
}
void hk_load(u32 addr, u8 *dst, u32 len) /* a pattern is read from the EEPROM */
{
    struct extras *x = &S.x;
    st_ee_read(addr, dst, len);
    st_ee_read(CUT_EE(addr), x->cut, 8);
    st_ee_read(REC_EE(addr), x->sub, 32);
    st_ee_read(LFO_EE(addr), x->lfo, 17);
    if (checksum(x->sub, REC_CHECKED) != x->check) zero(x->sub, REC_CHECKED);
    u32 mark = x->marks & 0xf0u;
    if (mark != check_bits(x)) { /* before punch: the byte after vib is its check */
        if (mark || checksum(x->vib, 2) != x->punch[0]) zero(x->vib, 2);
        zero(x->punch, sizeof x->punch);
    }
    if (checksum(x->lfo, LFO_CHECKED) != x->lfo_check) old_lfo(OLD_LFO_EE(addr));
}

static void ee_write(u32 addr, const u8 *src, u32 len) { st_ee_raw(0xa0, addr, src, len); st_delay(5); }
void hk_ee_write(u32 addr, const u8 *src, u32 len) /* anything is written to the EEPROM */
{
    addr &= 0xffffu;
    ee_write(addr, src, len);
    if (len != PAT_SIZE || addr >= PATTERNS_END || (addr & 0x3fu)) return;
    struct extras none, *x = &S.x;
    if ((u32)src == CLIP_ADDR) copy(x, &S.clip, sizeof S.clip); /* stock also pastes in RAM */
    else if ((u32)src != PAT_ADDR) zero(x = &none, sizeof none); /* from elsewhere: no extras */
    else if (PAT_MASKS == PAT_CLEARED) clear_extras();
    x->marks = (u8)check_bits(x);
    x->check = checksum(x->sub, REC_CHECKED);
    x->lfo_check = checksum(x->lfo, LFO_CHECKED);
    ee_write(CUT_EE(addr), x->cut, 8);
    ee_write(REC_EE(addr), x->sub, 32);
    ee_write(LFO_EE(addr), x->lfo, 17);
}
void hk_copy(void)
{
    st_copy();
    if (FN_HELD) copy(&S.clip, &S.x, sizeof S.clip);
}
void hk_rand(void) /* a new random pattern has no extras */
{
    if (!UI && MODE == 3 && !TAP && !PLAYING) clear_extras();
    st_rand();
}
void hk_boot(void) /* main(), before any EEPROM access */
{
    zero(&S, sizeof S);
    st_gpio_init();
}
