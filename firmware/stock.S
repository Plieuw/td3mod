/* TD-3 1.3.7 Thumb entry points. Keep them in a separate object so that
 * binutils 2.44 retains the function type on direct calls.
 * SPDX-License-Identifier: MIT */
#define AT(name, addr) .global name ; .type name, %function ; .thumb_set name, addr
AT(st_dispatch, 0x08004fd9)
AT(st_ee_raw, 0x08004995)
AT(st_delay, 0x080034d9)
AT(st_ee_read, 0x08003ae9)
AT(st_set_note, 0x0800767d)
AT(st_gate_on, 0x0800427d)
AT(st_all_off, 0x080041a9)
AT(st_note_on, 0x08007e05)
AT(st_note_off, 0x08007d91)
AT(st_rand, 0x080076fd)
AT(st_copy, 0x08003061)
AT(st_usb_tx, 0x080099c1)
AT(st_din_tx, 0x08009dd5)
AT(st_save, 0x080039fd)
AT(st_step_kind, 0x08004361)
AT(st_trig_tail, 0x08006171)
AT(st_fast, 0x080083dd)
AT(st_main, 0x080067c1)
AT(st_irq_on, 0x0800b569)
AT(st_gpio_init, 0x080040e5)
