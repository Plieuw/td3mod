/* The extras travel with the pattern: load, save, copy, clear. */

#define PATTERNS_END 0x1000u
#define PAT_FREE_EE  0x38u                             /* behind a pattern, unused by stock */
#define REC_EE(addr) (0x2800u + ((addr) >> 1))         /* unused by stock: 64 x 32 bytes */
#define LFO_EE(addr) (0x3200u + ((addr) >> 3))         /* also: 64 x 8 bytes */
#define REC_CHECKED  offsetof(struct extras, check) - offsetof(struct extras, sub)

static u8 checksum(const u8 *p, u32 n) { u8 x = 0x5a; while (n--) x ^= *p++; return x; }
/* vib and punch fill the record, so their check is in the 4 free bits of depth; 0 = older version */
static u32 check_bits(const struct extras *x)
{
    u32 c = checksum(x->vib, sizeof x->vib + sizeof x->punch);
    return ((c ^ c << 4) & 0xf0u) | 0x80u;
}
static void clear_extras(void) { zero(&S.x, sizeof S.x); }

void hk_load(u32 addr, u8 *dst, u32 len) /* a pattern is read from the EEPROM */
{
    struct extras *x = &S.x;
    st_ee_read(addr, dst, len);
    st_ee_read(addr + PAT_FREE_EE, x->cut, sizeof x->cut);
    st_ee_read(REC_EE(addr), x->sub, 32);
    st_ee_read(LFO_EE(addr), x->lfo, 5);
    if (checksum(x->sub, REC_CHECKED) != x->check) zero(x->sub, REC_CHECKED);
    u32 mark = x->depth & 0xf0u;
    if (mark != check_bits(x)) { /* before punch: the byte after vib is its check */
        if (mark || checksum(x->vib, 2) != x->punch[0]) zero(x->vib, 2);
        zero(x->punch, sizeof x->punch);
    }
    if (checksum(x->lfo, 4) != x->lfo_check) /* before the LFO per note: the same rate for all */
        for (u32 i = 0; i < 4; i++) x->lfo[i] = (u8)((x->depth & 3u) * 0x55u);
}

static void ee_write(u32 addr, const u8 *src, u32 len) { st_ee_raw(0xa0, addr, src, len); st_delay(5); }
void hk_ee_write(u32 addr, const u8 *src, u32 len) /* anything is written to the EEPROM */
{
    addr &= 0xffffu;
    ee_write(addr, src, len);
    if (len != PAT_SIZE || addr >= PATTERNS_END || (addr & 0x3fu)) return;
    int paste = (u32)src == CLIP_ADDR;
    struct extras x;
    zero(&x, sizeof x);
    if (paste) copy(&S.x, &S.clip, sizeof S.x); /* stock also pastes in RAM */
    if (paste || (u32)src == PAT_ADDR) { /* any other source has no extras */
        if (!paste && PAT_MASKS == PAT_CLEARED) clear_extras();
        copy(&x, &S.x, sizeof x);
    }
    x.depth = (u8)((x.depth & 15u) | check_bits(&x));
    x.check = checksum(x.sub, REC_CHECKED);
    x.lfo_check = checksum(x.lfo, 4);
    ee_write(addr + PAT_FREE_EE, x.cut, sizeof x.cut);
    ee_write(REC_EE(addr), x.sub, 32);
    ee_write(LFO_EE(addr), x.lfo, 5);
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
