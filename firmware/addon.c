/* plieuwski sequencer add-on for the TD-3 / TD-3-MO 1.3.7 application.
 * Lives in free flash behind the stock image; build.py replaces calls in the stock code by the
 * hk_ functions. One translation unit, so the compiler can share and inline across modules.
 * SPDX-License-Identifier: MIT */
#include "src/stock.h"
#include "src/state.h"
#include "src/packed.h"

/* One-shots on the black keys: the key is the value. From D# up they also set the repeats. */
enum { HIT_SNAP = 5, HIT_TRIPLET = 7, HIT_BURST = 10, HIT_HARMONIC = 12, HIT_DIVE = 14 };
#define BURST_SLOTS 0xe91u /* of the 12 slots: 0, 4, 7, 9, 10, 11, so faster and faster */

#include "src/midi.c"
#include "src/tone.c"
#include "src/motion.c"
#include "src/repeats.c"
#include "src/player.c"
#include "src/storage.c"
#include "src/preview.c"
#include "src/entry.c"
#include "src/live.c"
#include "src/keys.c"
