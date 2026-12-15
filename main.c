#include "neslib.h"
#include <stdint.h>
#include <stdlib.h>

//#link "chr_generic.s"

#define STATE_TITLE    0
#define STATE_CREDITS  1
#define STATE_GAME     2
#define STATE_GAMEOVER    3
#define STATE_STAGE_CLEAR 4
#define STATE_VICTORY     5

#define PHASE_FALLING 0
#define PHASE_CLEAR   1
#define PHASE_CASCADE 2

// 8x12 grid of 16x16 cells (16x24 tiles total, aligned to even 2x2 attribute blocks!)
#define BOARD_W 8
#define BOARD_H 12
#define BOARD_ORIGIN_X 6
#define BOARD_ORIGIN_Y 4

#define CELL_EMPTY   0x00
#define TYPE_VIRUS   0x04
#define TYPE_PILL_L  0x08
#define TYPE_PILL_R  0x0C
#define TYPE_PILL_T  0x10
#define TYPE_PILL_B  0x14
#define TYPE_SINGLE  0x18
#define COLOR_MASK   0x03
#define TYPE_MASK    0x1C

#define TILE_EMPTY   0x00
#define TILE_BRICK_A 0x01
#define TILE_BRICK_B 0x02
#define TILE_WALL    0x03
#define TILE_CANDLE  0x0B
#define TILE_FLAME_A 0x0C
#define TILE_FLAME_B 0x0D

uint8_t game_state, play_phase, frame_cnt, state_timer;
uint8_t stage_num, virus_count, next_c1, next_c2, combo_mult;
uint16_t score;
uint8_t pad_curr, pad_prev, pad_trig;

uint8_t board[BOARD_W * BOARD_H];
uint8_t clear_mask[BOARD_W * BOARD_H];
uint8_t dirty_mask[BOARD_W * BOARD_H];
uint8_t attr_shadow[64];
uint8_t vram_buf[64];
uint8_t vram_idx;

const int8_t sin_tbl[32] = {
   0,  9, 18, 27, 34, 40, 44, 47,
  48, 47, 44, 40, 34, 27, 18,  9,
   0, -9,-18,-27,-34,-40,-44,-47,
 -48,-47,-44,-40,-34,-27,-18, -9
};

struct Capsule {
  uint8_t x, y, color1, color2, rot, drop_timer;
} cap;

const uint8_t palette[32] = {
  0x0F, 0x00, 0x10, 0x30,
  0x0F, 0x06, 0x16, 0x26,
  0x0F, 0x08, 0x18, 0x28,
  0x0F, 0x02, 0x12, 0x22,
  0x0F, 0x00, 0x10, 0x30,
  0x0F, 0x06, 0x16, 0x26,
  0x0F, 0x08, 0x18, 0x28,
  0x0F, 0x01, 0x11, 0x31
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

uint8_t get_meta_base(uint8_t cell) {
  if (cell == CELL_EMPTY) return TILE_EMPTY;
  if ((cell & TYPE_MASK) == TYPE_VIRUS) return (frame_cnt & 0x10) ? 0x14 : 0x10;
  return 0x18;
}

void write_cell_vram_now(uint8_t gx, uint8_t gy) {
  uint8_t cell = board[gy * BOARD_W + gx];
  uint8_t ntx = BOARD_ORIGIN_X + (gx << 1);
  uint8_t nty = BOARD_ORIGIN_Y + (gy << 1);
  uint8_t attr_i = ((nty >> 2) << 3) + (ntx >> 2);
  uint8_t shift  = ((nty & 2) << 1) + (ntx & 2);
  uint8_t base   = get_meta_base(cell);

  attr_shadow[attr_i] = (attr_shadow[attr_i] & ~(0x03 << shift)) | ((cell & COLOR_MASK) << shift);
  vram_adr(NTADR_A(ntx, nty));
  vram_put(base ? base : 0);
  vram_put(base ? base + 1 : 0);
  vram_adr(NTADR_A(ntx, nty + 1));
  vram_put(base ? base + 2 : 0);
  vram_put(base ? base + 3 : 0);
  vram_adr(0x23C0 + attr_i);
  vram_put(attr_shadow[attr_i]);
}

uint8_t flush_dirty_vram(void) {
  uint8_t i, gx, gy, cell, ntx, nty, attr_i, shift, base, sent = 0;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) {
    if (dirty_mask[i]) {
      if (sent >= 3) return 1; // 3 cells = 15 VRAM writes (safely inside VBlank)
      dirty_mask[i] = 0;
      gx = i & 7;
      gy = i >> 3;
      cell = board[i];
      ntx = BOARD_ORIGIN_X + (gx << 1);
      nty = BOARD_ORIGIN_Y + (gy << 1);
      attr_i = ((nty >> 2) << 3) + (ntx >> 2);
      shift  = ((nty & 2) << 1) + (ntx & 2);
      base   = get_meta_base(cell);

      attr_shadow[attr_i] = (attr_shadow[attr_i] & ~(0x03 << shift)) | ((cell & COLOR_MASK) << shift);
      vram_buf_put(NTADR_A(ntx, nty),         base ? base : 0);
      vram_buf_put(NTADR_A(ntx + 1, nty),     base ? base + 1 : 0);
      vram_buf_put(NTADR_A(ntx, nty + 1),     base ? base + 2 : 0);
      vram_buf_put(NTADR_A(ntx + 1, nty + 1), base ? base + 3 : 0);
      vram_buf_put(0x23C0 + attr_i, attr_shadow[attr_i]);
      sent++;
    }
  }
  return 0;
}
void init_title_screen(void) {
  uint8_t x, y;
  ppu_off(); oam_clear();
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
  }
  for (y = 9; y <= 13; ++y) {
    vram_adr(NTADR_A(8, y));
    for (x = 0; x < 16; ++x) vram_put(TILE_EMPTY);
  }
  vram_adr(NTADR_A(11, 11)); vram_write("BONIFEX D", 9);
  vram_buf[0] = MSB(NTADR_A(10, 18)) | NT_UPD_HORZ;
  vram_buf[1] = LSB(NTADR_A(10, 18));
  vram_buf[2] = 11; vram_buf[14] = NT_UPD_EOF;
  set_vram_update(vram_buf);
  game_state = STATE_TITLE; ppu_on_all();
}

void update_title_screen(void) {
  uint8_t i, idx_x, idx_y, sprid = 0, cx, cy, flame_tile;
  const char *msg = (frame_cnt & 0x20) ? "PRESS START" : "           ";
  for (i = 0; i < 11; ++i) vram_buf[3 + i] = msg[i];
  oam_clear();
  flame_tile = (frame_cnt & 0x08) ? TILE_FLAME_A : TILE_FLAME_B;
  for (i = 0; i < 4; ++i) {
    idx_y = ((frame_cnt >> 2) + (i * 8)) & 31; idx_x = (idx_y + 8) & 31;
    cx = 124 + sin_tbl[idx_x] + (sin_tbl[idx_x] >> 1); cy = 112 + sin_tbl[idx_y];
    sprid = oam_spr(cx, cy - 8, flame_tile, 3, sprid);
    sprid = oam_spr(cx, cy, TILE_CANDLE, 0, sprid);
  }
  if (pad_trig & PAD_START) { set_vram_update(NULL); srand(frame_cnt); stage_num = 1; score = 0; game_state = STATE_CREDITS; }
}

void init_credits_screen(void) {
  ppu_off();
  oam_clear();

  // Clear entire nametable to black
  vram_adr(NTADR_A(0, 0));
  vram_fill(TILE_EMPTY, 960);

  // Centered credit lines (update text & string lengths to match your credits!)
  vram_adr(NTADR_A(3, 5));
  vram_write("DEDICATED TO SPIKE S.", 21);

  vram_adr(NTADR_A(4, 7));
  vram_write("IN DECEMBER 2026,", 18);

  vram_adr(NTADR_A(3, 9));
  vram_write("OF WHOM, I CAN SAY,", 18);

  vram_adr(NTADR_A(4, 11));
  vram_write("(FOLGERS VOICE)", 16);

  vram_adr(NTADR_A(2, 13));
  vram_write("YOU'RE MY PRESENT THIS YEAR", 28);

  state_timer = 720; // Auto-advance after 12 seconds (180 frames at 60Hz)
  game_state = STATE_CREDITS;
  ppu_on_all();
}

void update_credits_screen(void) {
  if (state_timer > 0) state_timer--;
  if (state_timer == 0 || (pad_trig & (PAD_START | PAD_A))) game_state = STATE_GAME;
}

void get_second_offset(uint8_t rot, int8_t *dx, int8_t *dy) {
  if (rot == 0)      { *dx = 1;  *dy = 0;  }
  else if (rot == 1) { *dx = 0;  *dy = -1; }
  else if (rot == 2) { *dx = -1; *dy = 0;  }
  else               { *dx = 0;  *dy = 1;  }
}

uint8_t is_cell_free(int8_t gx, int8_t gy) {
  if (gx < 0 || gx >= BOARD_W || gy >= BOARD_H) return 0;
  if (gy < 0) return 1;
  return board[gy * BOARD_W + gx] == CELL_EMPTY;
}

uint8_t can_place_capsule(int8_t nx, int8_t ny, uint8_t nrot) {
  int8_t dx, dy; get_second_offset(nrot, &dx, &dy);
  return is_cell_free(nx, ny) && is_cell_free(nx + dx, ny + dy);
}

void spawn_viruses(uint8_t target) {
  uint8_t placed = 0, tries = 0, gx, gy, col, idx;
  virus_count = 0;
  while (placed < target && tries < 250) {
    tries++; gx = rand8() & 7; gy = 4 + (rand8() & 7); // Rows 4..11
    idx = gy * BOARD_W + gx;
    if (board[idx] != CELL_EMPTY) continue;
    col = (rand8() % 3) + 1;
    if (gx >= 2 && (board[idx - 1] & COLOR_MASK) == col && (board[idx - 2] & COLOR_MASK) == col) continue;
    if (gy <= 9 && (board[idx + 8] & COLOR_MASK) == col && (board[idx + 16] & COLOR_MASK) == col) continue;
    board[idx] = TYPE_VIRUS | col; placed++; virus_count++;
  }
}

uint8_t find_matches(void) {
  uint8_t x, y, i, col, run, found = 0;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) clear_mask[i] = 0;
  for (y = 0; y < BOARD_H; ++y) {
    run = 1;
    for (x = 1; x <= BOARD_W; ++x) {
      col = (x < BOARD_W) ? (board[y * BOARD_W + x] & COLOR_MASK) : 0;
      if (col != 0 && col == (board[y * BOARD_W + x - 1] & COLOR_MASK)) run++;
      else { if (run >= 4) { for (i = x - run; i < x; ++i) clear_mask[y * BOARD_W + i] = 1; found = 1; } run = 1; }
    }
  }
  for (x = 0; x < BOARD_W; ++x) {
    run = 1;
    for (y = 1; y <= BOARD_H; ++y) {
      col = (y < BOARD_H) ? (board[y * BOARD_W + x] & COLOR_MASK) : 0;
      if (col != 0 && col == (board[(y - 1) * BOARD_W + x] & COLOR_MASK)) run++;
      else { if (run >= 4) { for (i = y - run; i < y; ++i) clear_mask[i * BOARD_W + x] = 1; found = 1; } run = 1; }
    }
  }
  return found;
}

void execute_clear(void) {
  uint8_t i, type;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) {
    if (clear_mask[i]) {
      type = board[i] & TYPE_MASK;
      if (type == TYPE_VIRUS) { if (virus_count > 0) virus_count--; score += (10 * combo_mult); } else { score += (2 * combo_mult); }
      if (type == TYPE_PILL_L && (i & 7) < 7 && !clear_mask[i + 1]) board[i + 1] = TYPE_SINGLE | (board[i + 1] & COLOR_MASK);
      else if (type == TYPE_PILL_R && (i & 7) > 0 && !clear_mask[i - 1]) board[i - 1] = TYPE_SINGLE | (board[i - 1] & COLOR_MASK);
      else if (type == TYPE_PILL_T && i < 88 && !clear_mask[i + 8]) board[i + 8] = TYPE_SINGLE | (board[i + 8] & COLOR_MASK);
      else if (type == TYPE_PILL_B && i >= 8 && !clear_mask[i - 8]) board[i - 8] = TYPE_SINGLE | (board[i - 8] & COLOR_MASK);
      board[i] = CELL_EMPTY; dirty_mask[i] = 1;
    }
  }
}

uint8_t apply_cascade_step(void) {
  int8_t y, x;
  uint8_t idx, type, moved = 0;
  for (y = BOARD_H - 2; y >= 0; --y) {
    for (x = 0; x < BOARD_W; ++x) {
      idx = y * BOARD_W + x; type = board[idx] & TYPE_MASK;
      if (board[idx] == CELL_EMPTY || type == TYPE_VIRUS) continue;
      if (type == TYPE_PILL_L) {
        if (x < 7 && board[idx + 8] == CELL_EMPTY && board[idx + 9] == CELL_EMPTY) {
          board[idx + 8] = board[idx]; board[idx + 9] = board[idx + 1];
          board[idx] = CELL_EMPTY; board[idx + 1] = CELL_EMPTY;
          dirty_mask[idx] = dirty_mask[idx + 1] = dirty_mask[idx + 8] = dirty_mask[idx + 9] = 1;
          moved = 1;
        }
      } else if (type != TYPE_PILL_R && board[idx + 8] == CELL_EMPTY) {
        board[idx + 8] = board[idx]; board[idx] = CELL_EMPTY;
        dirty_mask[idx] = dirty_mask[idx + 8] = 1; moved = 1;
      }
    }
  }
  return moved;
}
#define APU_PL2_VOL  (*(volatile uint8_t*)0x4004)
#define APU_PL2_LO   (*(volatile uint8_t*)0x4006)
#define APU_PL2_HI   (*(volatile uint8_t*)0x4007)
#define APU_NOI_VOL  (*(volatile uint8_t*)0x400C)
#define APU_NOI_LO   (*(volatile uint8_t*)0x400E)
#define APU_NOI_HI   (*(volatile uint8_t*)0x400F)

#define SFX_ROTATE   1
#define SFX_LOCK     2
#define SFX_CLEAR    3
#define SFX_STAGE    4
#define SFX_GAMEOVER 5

uint8_t sfx_id, sfx_timer;

void play_sfx(uint8_t id) {
  sfx_id = id;
  sfx_timer = 0;
}

void update_sfx(void) {
  uint16_t p = 0;
  if (!sfx_id) return;
  sfx_timer++;

  if (sfx_id == SFX_ROTATE) {
    if (sfx_timer == 1) { APU_PL2_VOL = 0x79; APU_PL2_LO = 130; APU_PL2_HI = 0x08; }
    else if (sfx_timer >= 4) { APU_PL2_VOL = 0x70; sfx_id = 0; }
  } else if (sfx_id == SFX_LOCK) {
    if (sfx_timer == 1) { APU_NOI_VOL = 0x1A; APU_NOI_LO = 0x0C; APU_NOI_HI = 0x08; }
    else if (sfx_timer >= 5) { APU_NOI_VOL = 0x10; sfx_id = 0; }
  } else if (sfx_id == SFX_CLEAR) {
    if (sfx_timer == 1) { p = 142; APU_NOI_VOL = 0x19; APU_NOI_LO = 0x05; APU_NOI_HI = 0x08; }
    else if (sfx_timer == 5) { p = 112; APU_NOI_VOL = 0x10; }
    else if (sfx_timer == 9) p = 95;
    else if (sfx_timer >= 15) { APU_PL2_VOL = 0x70; sfx_id = 0; return; }
    if (p) { APU_PL2_VOL = 0x7D; APU_PL2_LO = p & 0xFF; APU_PL2_HI = (p >> 8) | 0x08; }
  } else if (sfx_id == SFX_STAGE) {
    if (sfx_timer == 1) p = 142;
    else if (sfx_timer == 7) p = 112;
    else if (sfx_timer == 13) p = 95;
    else if (sfx_timer == 19) p = 71;
    else if (sfx_timer >= 32) { APU_PL2_VOL = 0x70; sfx_id = 0; return; }
    if (p) { APU_PL2_VOL = 0x7E; APU_PL2_LO = p & 0xFF; APU_PL2_HI = (p >> 8) | 0x08; }
  } else if (sfx_id == SFX_GAMEOVER) {
    if (sfx_timer == 1) p = 284;
    else if (sfx_timer == 9) p = 301;
    else if (sfx_timer == 17) p = 319;
    else if (sfx_timer == 25) p = 426;
    else if (sfx_timer >= 42) { APU_PL2_VOL = 0x70; sfx_id = 0; return; }
    if (p) { APU_PL2_VOL = 0x7C; APU_PL2_LO = p & 0xFF; APU_PL2_HI = (p >> 8) | 0x08; }
  }
}


void queue_hud_vram(void) {
  uint16_t s = score;
  uint8_t d4 = 0, d3 = 0, d2 = 0, d1 = 0;
  while (s >= 10000) { s -= 10000; d4++; }
  while (s >= 1000)  { s -= 1000;  d3++; }
  while (s >= 100)   { s -= 100;   d2++; }
  while (s >= 10)    { s -= 10;    d1++; }

  vram_buf_put(NTADR_A(24, 13), '0' + (virus_count / 10));
  vram_buf_put(NTADR_A(25, 13), '0' + (virus_count % 10));

  vram_buf_put(NTADR_A(24, 16), '0' + d4);
  vram_buf_put(NTADR_A(25, 16), '0' + d3);
  vram_buf_put(NTADR_A(26, 16), '0' + d2);
  vram_buf_put(NTADR_A(27, 16), '0' + d1);
  vram_buf_put(NTADR_A(28, 16), '0' + (uint8_t)s);
  vram_buf_put(NTADR_A(29, 16), '0');

  if (combo_mult > 1) {
    vram_buf_put(NTADR_A(24, 18), 'x');
    vram_buf_put(NTADR_A(25, 18), '0' + combo_mult);
  } else {
    vram_buf_put(NTADR_A(24, 18), ' ');
    vram_buf_put(NTADR_A(25, 18), ' ');
  }
}

void init_game_screen(void);

void spawn_capsule(void) {
  cap.x = 3; cap.y = 0; cap.rot = 0;
  cap.color1 = next_c1; cap.color2 = next_c2;
  next_c1 = (rand8() % 3) + 1; next_c2 = (rand8() % 3) + 1;
  cap.drop_timer = 0; play_phase = PHASE_FALLING; combo_mult = 1;
  if (!can_place_capsule(cap.x, cap.y, cap.rot)) { play_sfx(SFX_GAMEOVER); set_vram_update(NULL); game_state = STATE_GAMEOVER; }
}

void init_game_screen(void) {
  uint8_t x, y; uint16_t i;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) { board[i] = CELL_EMPTY; dirty_mask[i] = 0; }
  for (i = 0; i < 64; ++i) attr_shadow[i] = 0x00;
  spawn_viruses(4 + (stage_num << 1));

  ppu_off(); oam_clear();
  vram_adr(NTADR_A(0, 0)); vram_fill(TILE_EMPTY, 1024);
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
  }
  // Carve out full-height black shaft (X = 5..22, Y = 0..27) so top of playfield is brick-free
  for (y = 0; y < 28; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, y));
    for (x = 0; x < 18; ++x) vram_put(TILE_EMPTY);
  }
  // Carve out clean black HUD box on the right
  for (y = 3; y <= 19; ++y) {
    vram_adr(NTADR_A(23, y));
    for (x = 0; x < 8; ++x) vram_put(TILE_EMPTY);
  }
  
