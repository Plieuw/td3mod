/* Small helpers: arrays with 1, 2 or 4 bits per note, note 0 in the low bits. */
static u32 get(const volatile u8 *a, u32 note, u32 width)
{
    u32 bit = (note & 15u) * width;
    return a[bit >> 3] >> (bit & 7u) & ((1u << width) - 1u);
}
static u32 get_max(const volatile u8 *a, u32 note, u32 width, u32 max) /* unknown values count as 0 */
{
    u32 v = get(a, note, width);
    return v > max ? 0 : v;
}
static void put(volatile u8 *a, u32 note, u32 width, u32 v)
{
    u32 bit = (note & 15u) * width;
    a += bit >> 3;
    bit &= 7u;
    *a = (u8)((*a & ~(((1u << width) - 1u) << bit)) | v << bit);
}
static void zero(volatile void *p, u32 n) { volatile u8 *b = p; while (n--) *b++ = 0; }
static void copy(volatile void *to, const volatile void *from, u32 n)
{
    volatile u8 *d = to;
    const volatile u8 *s = from;
    while (n--) *d++ = *s++;
}
