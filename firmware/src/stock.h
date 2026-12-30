/* The stock 1.3.7 application as seen from the add-on: its functions, its RAM and the
 * hardware it uses. Everything with a fixed address is in this file and in stock.S. */
#include <stddef.h>
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define M8(a)  (*(volatile u8 *)(a))
#define M16(a) (*(volatile u16 *)(a))
#define M32(a) (*(volatile u32 *)(a))

/* ---- functions, addresses in stock.S ---- */
extern void st_dispatch(void);                         /* act on the key states */
extern void st_led_status(void);                       /* status lamps, the last step before all lights are sent out */
extern void st_main(void);                             /* one round of the main loop */
extern void st_fast(void);                             /* 100 us interrupt */
extern void st_trig_tail(void);                        /* tail of the half step and step end */
extern int st_step_kind(u32 step);                     /* 1 = the next step is a tie */
extern void st_set_note(u32 note);
extern void st_gate_on(u32);
extern void st_all_off(void);
extern void st_note_on(u32 note, u32 vel);             /* MIDI */
extern void st_note_off(u32 note);
extern void st_usb_tx(const u32 *packets, u32 bytes);
extern void st_din_tx(const u8 *data, u32 bytes);
extern void st_rand(void);
extern void st_copy(void);
extern void st_save(void);
extern void st_ee_read(u32 addr, u8 *dst, u32 len);
extern void st_ee_raw(u32 dev, u32 addr, const u8 *src, u32 len);
extern void st_delay(u32 ms);
extern void st_irq_on(u32 irq, u32 prio, u32 sub);
extern void st_gpio_init(void);

/* ---- keys: 0 up, 1 just released, 3 just pressed, 4..6 held ---- */
#define KEY(id)   M8(0x20000b24u + (id) * 8u)
enum { K_CLEAR = 0, K_START = 1, K_PITCH = 2, K_FN = 3, K_LOW_C = 4, K_LOW_CIS = 5, K_HIGH_C = 16, K_DOWN = 17,
    K_UP = 18, K_ACC = 19, K_TIME = 20, K_SLIDE = 21, K_BACK = 22, K_WRITE = 23, KEYS = 24 };
#define IS_NOTE_KEY(id) ((id) - K_LOW_C <= K_HIGH_C - K_LOW_C) /* unsigned */

/* ---- lights ---- */
#define LEDS      M32(0x20000398u)
#define LED_KEYS  0x7ffc00u                            /* the 13 keyboard keys */
#define LED_KEY(semi) (0x400000u >> (semi))
#define LED_DOWN  0x200u
#define LED_UP    0x100u
#define LED_ACC   0x40u
#define LED_SLIDE 0x20u
#define LED_FN    8u

/* ---- state ---- */
#define UI        M8(0x20000364u)                      /* 0 normal, 1 PITCH MODE, 2 TIME MODE */
#define FN_COMBO  M32(0x20000368u)
#define FN_HELD   M32(0x20000378u)
#define MODE      M8(0x200003d4u)                      /* 3 = PATTERN WRITE */
#define DIRTY     M32(0x20000408u)                     /* pattern has to be saved */
#define SEQ_STEP  M32(0x20000420u)
#define PLAYING   M32(0x20000428u)
#define SEQ_NOTE  M32(0x2000042cu)
#define SEQ_SLIDE M32(0x20000440u)
#define OUT_CH    M8(0x200004bcu)
#define NOTE_MIDI M8(0x200004c3u)                      /* note on that still needs a note off */
#define NOTE_ON   M32(0x200004dcu)
#define NOTE_VEL  M8(0x2000050cu)
#define LEG_FLAG  M32(0x20000500u)                     /* slide: the new note already sounds as well */
#define LEG_MIDI  M8(0x2000050du)
#define TAP       M32(0x2000055cu)
#define IS_MO     M8(0x2000056cu)
#define USB_FREE  M32(0x200000b8u)
#define USB_STATE M8(M32(0x20000574u) + 0xdu)          /* 3 = connected */
#define NOTE_CV   (&M16(0x20000c7cu))        /* pitch CV per note, from note 12 */
#define GATE_MUTE M32(0x20001450u)
#define EXT_CLOCK M8(0x20001464u)

/* ---- the pattern: 56 bytes ---- */
#define PAT_ADDR  0x20000d54u                          /* being played and edited */
#define CLIP_ADDR 0x20000ec2u                          /* copied */
#define PAT       (&M8(PAT_ADDR))
#define PAT_NOTE  (PAT + 1)
#define PAT_ACC   (PAT + 0x11)
#define PAT_SLIDE (PAT + 0x21)
#define PAT_TRIPLET PAT[0x31]
#define PAT_LEN   PAT[0x32]
#define PAT_MASKS M32(PAT_ADDR + 0x34u)                /* per step: bit s = note, bit 16 + s = rest */
#define PAT_CLEARED 0xffff0000u
#define PAT_SIZE  0x38u
enum { REST, TIE, NOTE };

/* ---- hardware ---- */
#define T_START   0x00u                                /* timer registers */
#define T_IRQ_ON  0x0cu
#define T_IRQ     0x10u
#define T_UPDATE  0x14u
#define T_PRESCALE 0x28u
#define T_PERIOD  0x2cu
#define TIM_FILTER 0x40012c00u                         /* TIMER0, output 0x34: filter CV */
#define TIM_PITCH 0x40000000u                          /* TIMER1, output 0x34: pitch CV */
#define TIM_TEMPO 0x40002000u                          /* TIMER13 */
#define TIM_RING  0x40014400u                          /* TIMER15, unused by stock */
#define FILTER_CV M32(TIM_FILTER + 0x34u)
#define PITCH_CV  M32(TIM_PITCH + 0x34u)
#define FILTER_FULL 0x1a40u                            /* stock periods */
#define PITCH_FULL 0x41a0u
#define RCU_APB2  M32(0x40021018u)

static void accent_on(void)  { M32(0x48000428u) = 8; }
static void accent_off(void) { M32(0x48000418u) = 8; }
static void slide_cap_on(void)  { M32(0x48000018u) = 8; }
static void slide_cap_off(void) { M32(0x48000028u) = 8; }
static int gate_is_on(void) { return M32(0x48000414u) & 0x20u; }
static void gate_off(void) { M32(0x48000428u) = 0x20; }
static void gate_on(void)  { if (!GATE_MUTE) M32(0x48000418u) = 0x20; }

/* Keep the step interrupt out of a piece of the main loop; the 100 us interrupt still runs. */
static u32 mask_seq(void)
{
    u32 old;
    __asm volatile("mrs %0, basepri\n msr basepri, %1\n isb" : "=&r"(old) : "r"(0x40u) : "memory");
    return old;
}
static void unmask(u32 old) { __asm volatile("msr basepri, %0" :: "r"(old) : "memory"); }
static void irq_off(void) { __asm volatile("cpsid i" ::: "memory"); }
static void irq_on(void) { __asm volatile("cpsie i" ::: "memory"); }
