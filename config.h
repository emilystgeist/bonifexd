#ifndef CONFIG_H
#define CONFIG_H

#include "neslib.h"
#include <stdint.h>
#include <stdlib.h>

// Game states
#define STATE_TITLE   0
#define STATE_CREDITS 1
#define STATE_GAME    2

// Playfield geometry (8x16 Dr. Mario bottle)
#define BOARD_W 8
#define BOARD_H 16
#define BOARD_ORIGIN_X 12
#define BOARD_ORIGIN_Y 7

// Cell encoding: bits 0-1 = color (1=Red, 2=Yellow, 3=Blue), bits 2-4 = type
#define CELL_EMPTY   0x00
#define TYPE_VIRUS   0x04
#define TYPE_PILL_L  0x08

#include "title.h"
#define TYPE_PILL_R  0x0C
#define TYPE_PILL_T  0x10
#define TYPE_PILL_B  0x14
#define TYPE_SINGLE  0x18

#define COLOR_MASK   0x03
#define TYPE_MASK    0x1C

// Tile IDs (currently mapped to chr_generic.s ASCII characters)
#define TILE_EMPTY   0x00
#define TILE_BRICK_A 0x23  // '#'
#define TILE_BRICK_B 0x3D  // '='
#define TILE_WALL    0x23  // '#'
#define TILE_PILL    0x4F  // 'O'
#define TILE_VIRUS   0x40  // '@'
#define TILE_CANDLE  0x49  // 'I'
#define TILE_FLAME_A 0x2A  // '*'
#define TILE_FLAME_B 0x5E  // '^'

// Shared state
uint8_t game_state;
uint8_t frame_cnt;
uint8_t state_timer;
uint8_t pad_curr, pad_prev, pad_trig;

uint8_t board[BOARD_W * BOARD_H];
uint8_t attr_shadow[64];
uint8_t vram_buf[32];
uint8_t vram_idx;

const uint8_t palette[32] = {
  0x0F, 0x00, 0x10, 0x30,  // BG 0: Gothic gray/white
  0x0F, 0x06, 0x16, 0x26,  // BG 1: Red
  0x0F, 0x08, 0x18, 0x28,  // BG 2: Yellow
  0x0F, 0x02, 0x12, 0x22,  // BG 3: Blue
  0x0F, 0x00, 0x10, 0x30,  // SPR 0: Candle wax
  0x0F, 0x06, 0x16, 0x26,  // SPR 1: Red pill
  0x0F, 0x08, 0x18, 0x28,  // SPR 2: Yellow pill
  0x0F, 0x01, 0x11, 0x31   // SPR 3: Blue candle flame
};

void vram_buf_reset(void) {
  vram_idx = 0;
  vram_buf[0] = NT_UPD_EOF;
}

void vram_buf_put(uint16_t addr, uint8_t val) {
  if (vram_idx + 4 >= sizeof(vram_buf)) return;
  vram_buf[vram_idx++] = MSB(addr);
  vram_buf[vram_idx++] = LSB(addr);
  vram_buf[vram_idx++] = val;
  vram_buf[vram_idx]   = NT_UPD_EOF;
}

#endif
