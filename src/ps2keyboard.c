/*
 * Copyright (C) 2026 Nolan Baker
 *
 * This software may be modified and distributed under the terms
 * of the MIT license.  See the LICENSE file for details.
 */

#include "ps2keyboard.h"

static u32 ps2_keyboard_count(const Ps2Keyboard* kb) {
  return (kb->tail + PS2_KEYBOARD_QUEUE_SIZE - kb->head) %
         PS2_KEYBOARD_QUEUE_SIZE;
}

/* Returns byte |index| (0 or 1) of the serial encoding of |scan_code|.
 * The serial port shifts MSB first, so the 11-bit frame is laid out as:
 *   byte 0: start(0) d0 d1 d2 d3 d4 d5 d6
 *   byte 1: d7 parity stop(1) 0 0 0 0 0 */
static u8 ps2_frame_byte(u8 scan_code, u8 index) {
  int i;
  if (index == 0) {
    u8 frame0 = 0;
    for (i = 0; i < 7; ++i) {
      frame0 |= ((scan_code >> i) & 1) << (6 - i);
    }
    return frame0;
  }

  /* Odd parity: the parity bit makes the total number of 1s odd. */
  u8 ones = 0;
  for (i = 0; i < 8; ++i) {
    ones += (scan_code >> i) & 1;
  }
  u8 parity = (ones & 1) ? 0 : 1;
  return (scan_code & 0x80) | (parity << 6) | (1 << 5);
}

Bool ps2_keyboard_queue_scan_codes(Ps2Keyboard* kb, const PS2ScanCode* codes,
                                   u32 count) {
  if (!kb->connected ||
      ps2_keyboard_count(kb) + count > PS2_KEYBOARD_QUEUE_SIZE - 1) {
    return FALSE;
  }
  u32 i;
  for (i = 0; i < count; ++i) {
    kb->queue[kb->tail] = (u8)codes[i];
    kb->tail = (kb->tail + 1) % PS2_KEYBOARD_QUEUE_SIZE;
  }
  return TRUE;
}

Bool ps2_keyboard_queue_key(Ps2Keyboard* kb, PS2ScanCode code, Bool extended,
                            Bool released) {
  PS2ScanCode sequence[3];
  u32 count = 0;
  if (extended) {
    sequence[count++] = PS2_SCANCODE_EXTENDED;
  }
  if (released) {
    sequence[count++] = PS2_SCANCODE_BREAK;
  }
  sequence[count++] = code;
  return ps2_keyboard_queue_scan_codes(kb, sequence, count);
}

Bool ps2_keyboard_begin_serial_byte(Ps2Keyboard* kb, u8* out_byte) {
  if (kb->head == kb->tail) {
    return FALSE;
  }
  *out_byte = ps2_frame_byte(kb->queue[kb->head], kb->frame_byte);
  kb->in_flight = TRUE;
  return TRUE;
}

void ps2_keyboard_end_serial_byte(Ps2Keyboard* kb, Bool completed) {
  if (!kb->in_flight) {
    return;
  }
  kb->in_flight = FALSE;
  if (!completed) {
    return;
  }
  if (kb->frame_byte == 0) {
    kb->frame_byte = 1;
  } else {
    kb->frame_byte = 0;
    kb->head = (kb->head + 1) % PS2_KEYBOARD_QUEUE_SIZE;
  }
}

void ps2_keyboard_clear(Ps2Keyboard* kb) {
  if (kb->head != kb->tail && (kb->in_flight || kb->frame_byte != 0)) {
    kb->tail = (kb->head + 1) % PS2_KEYBOARD_QUEUE_SIZE;
  } else {
    kb->head = kb->tail = 0;
    kb->frame_byte = 0;
  }
}

void ps2_keyboard_reset(Ps2Keyboard* kb) {
  kb->head = kb->tail = 0;
  kb->frame_byte = 0;
  kb->in_flight = FALSE;
}
