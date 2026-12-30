/* All RAM of the add-on: S, at 0x20001a20 (addon.ld), from the top of the stock stack up. */

/* What the add-on stores with a pattern. EEPROM: cut in the 8 bytes stock leaves free behind the
 * pattern, sub up to and including punch as one record of 32 bytes, the LFO and its check as a second. */
struct extras {
    u8 cut[8];     /* per note 4 bits: cutoff, 0 = none, 1..13 */
    u8 sub[8];     /* per note 4 bits: subdivision or ring modulation, see sub_count */
    u8 fx[8];      /* per note 4 bits: oscillator or filter modulation, see fx_ratio */
    u8 move[4];    /* per note 2 bits: cutoff movement, MOVE_ */
    u8 marks;      /* bits 4-7 check of vib and punch; bits 0-3 only in older versions: LFO of the whole pattern */
    u8 check;      /* of sub up to and including marks */
    u8 vib[2];     /* per note 1 bit: vibrato */
    u8 punch[8];   /* per note 4 bits: bits 0-1 ACCENT level, bits 2-3 SLIDE level */
    u8 lfo[8];     /* per note 4 bits: speed, 0 = off, see lfo_steps */
    u8 lfo_depth[8]; /* per note 4 bits: 1..13 */
    u8 lfo_check;
};
enum { MOVE_NONE, MOVE_SLIDE, MOVE_OPEN, MOVE_CLOSE };
enum { TIME_IDLE, TIME_PRESSED, TIME_LONG };
enum { LIVE_BUSY, LIVE_IDLE, LIVE_FX, LIVE_SUB, LIVE_PLAY }; /* see live_mode() */

/* Fields that an interrupt changes are volatile; the others are read again after mask_seq().
 * The first 32 bytes take short instructions. The fields there were chosen by measuring, which
 * saves 200 bytes of flash; within a block the order is free. */
struct state {
    u8 live;                   /* LIVE_; first, for the tests */
    /* step entry */
    u8 entry;                  /* step entry is running */
    u8 fresh;                  /* nothing entered yet, the old pattern is still there */
    u8 open;                   /* a note key is held */
    u8 time_state;             /* TIME_ */
    u8 lfo_view;               /* the lights show the LFO: 1 speed, 2 depth */
    u8 pos;                    /* step to be entered next */
    u8 notes;                  /* entered so far */
    u8 octave_key;             /* DOWN / UP pressed and not yet used with a key */
    u8 tap_key;                /* ACCENT / SLIDE pressed and not yet used with a key */
    /* the note being entered or, once released, the last one entered */
    u8 ed_len;                 /* in steps */
    u8 ed_slide;
    u8 ed_cut;
    /* letting it hear */
    volatile u8 preview;       /* step entry lets a note sound */
    /* the sounding note */
    volatile u8 vib;           /* of the sounding note */
    u8 note_ix;                /* number of the sounding note in the pattern */
    /* cutoff movement and filter */
    volatile u8 move;          /* of the sounding note, MOVE_ */
    volatile u8 mv_step;       /* steps into the movement */
    u8 filter_on;              /* this note opens the filter */
    volatile u8 ring_on;
    /* repeats of the gate */
    volatile u8 rep_sub;       /* active subdivision */
    volatile u8 rep_count;     /* repeats per step, 0 = off */
    volatile u8 rep_on_due;    /* note on to be sent from the main loop */
    volatile u8 rep_off_due;   /* note off to be sent from the main loop */
    volatile u8 rep_grace;     /* 100 us in which PLAYING may still be 0 */
    /* punch */
    volatile u8 punch_t;       /* 100 us since the start of a punch, 0 = none */
    /* MIDI */
    volatile u8 cc_next;       /* controller to be sent next, 0 = none */
    volatile u8 midi_note;
    volatile u8 midi_vel;
    volatile u8 cc_on;         /* the receiver has a cutoff from us */
    /* punch-in FX */
    u8 live_punch;             /* 0x80 + punch for every note */
    volatile u8 hit;           /* key of the one-shot in this step */
    volatile u8 hit_next;      /* key of the one-shot waiting for a note */
    /* ---- 16 and 32 bits ---- */
    volatile u16 since;        /* 100 us since the start of the step or preview */
    volatile u16 step_len;     /* last step measured, for an external clock */
    u16 lfo_phase;             /* of the one LFO at the start of the step, 0..LFO_CYCLE */
    u16 mv_last;               /* since at the last motion_tick */
    volatile u16 rep_len;      /* step length for the repeats, 100 us */
    u16 hold;                  /* key scans since TIME, ACCENT or SLIDE was pressed */
    u16 filter_knob;           /* filter CV without the add-on */
    u16 filter_per;            /* carrier period of the filter CV while modulating, 0 = stock */
    u16 filter_start;          /* opening at the start of the note */
    u16 pitch_base;            /* pitch CV from stock */
    u16 pitch_set;             /* pitch CV as we left it */
    u16 pitch_per;             /* same for the pitch CV */
    u16 punch_filter;          /* filter CV to return to */
    u16 punch_pitch;           /* pitch CV to return to */
    volatile u32 rep_phase;
    volatile u32 ticks;        /* 100 us, runs on: LFO while not playing */
    u32 own_keys;              /* keys kept from stock until released */
    u32 saved_leds;
    /* ---- the other bytes ---- */
    /* step entry */
    u8 open_key;               /* the note key held */
    /* the note being entered or, once released, the last one entered */
    u8 ed_acc;
    u8 ed_semi;                /* 0..12 */
    signed char ed_oct;
    u8 ed_sub;
    u8 ed_fx;
    u8 ed_move;
    u8 ed_vib;
    u8 ed_lfo;
    u8 ed_lfo_depth;
    u8 ed_punch;
    /* letting it hear */
    u8 released;               /* preview: key is up, the note may end */
    /* the sounding note */
    u8 sounding;               /* the step is not a rest */
    volatile u8 note;          /* sounding note */
    u8 lfo;                    /* speed for the sounding note, 0 = it hears no LFO */
    u8 lfo_depth;              /* same */
    /* cutoff movement and filter */
    u8 mv_from;
    u8 mv_to;
    u8 mv_steps;               /* length of the movement */
    volatile u8 filter_ours;   /* we changed the filter CV */
    /* repeats of the gate */
    volatile u8 rep_edge;      /* 2 per repeat, even = gate on */
    /* punch */
    u8 punch;                  /* running punch */
    /* MIDI */
    volatile u8 cc_last;
    u8 lfo_last;               /* speed at which it runs on under notes without LFO */
    u8 cc_val;
    u8 cc_wait;
    /* punch-in FX */
    u8 live_fx_key;            /* held with DOWN, 0 = none */
    u8 live_lfo;               /* LFO speed for every note */
    u8 live_sub_key;           /* held with UP */
    u32 fm_set;                /* pitch CV as FM last wrote it */
    volatile int fm_off;       /* part of it that is FM, 0 = no FM */
    u32 spare[0];              /* room for new fields: x keeps its place */
    struct extras x; /* 0x20001a98, read by the tests */
    struct extras clip;        /* copied */
};
_Static_assert(offsetof(struct state, live) == 0, "the tests expect live at 0x20001a20");
_Static_assert(offsetof(struct state, x) == 0x78, "the tests expect the extras at 0x20001a98");
extern struct state S;
