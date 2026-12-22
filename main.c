#include "neslib.h"
#include <stdint.h>

uint16_t rng_state = 0xACE1;
uint8_t my_rand8(void) {
  uint8_t bit = ((rng_state >> 0) ^ (rng_state >> 2) ^ (rng_state >> 3) ^ (rng_state >> 5)) & 1;
  rng_state = (rng_state >> 1) | (bit << 15);
  return (uint8_t)rng_state;
}
void my_srand(uint16_t s) { rng_state = s ? s : 0xACE1; }
#include "neslib.h"
#include <stdint.h>

uint16_t rng_state = 0xACE1;
uint8_t my_rand8(void) {
  uint8_t bit = ((rng_state >> 0) ^ (rng_state >> 2) ^ (rng_state >> 3) ^ (rng_state >> 5)) & 1;
  rng_state = (rng_state >> 1) | (bit << 15);
  return (uint8_t)rng_state;
}
void my_srand(uint16_t s) { rng_state = s ? s : 0xACE1; }
uint16_t rng_state = 0xACE1;
uint8_t my_rand8(void) {
  uint8_t bit = ((rng_state >> 0) ^ (rng_state >> 2) ^ (rng_state >> 3) ^ (rng_state >> 5)) & 1;
  rng_state = (rng_state >> 1) | (bit << 15);
  return (uint8_t)rng_state;
}
void my_my_srand(uint16_t s) { rng_state = s ? s : 0xACE1; }

//#define CFGFILE nes_32k.cfg
//#link "chr_generic.s"
//#link "DanseMacabre.c"
//#link "vs_mode.c"

#define STATE_TITLE    0
#define STATE_CREDITS  1
#define STATE_GAME     2
#define STATE_GAMEOVER    3
#define STATE_STAGE_CLEAR 4
#define STATE_VICTORY     5
#define STATE_VS          6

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
#define COLOR_FLAME  0x04
#define TYPE_MASK    0x1C

#define TILE_EMPTY   0x00
#define TILE_BRICK_A 0x01
#define TILE_BRICK_B 0x02
#define TILE_WALL    0x03
#define TILE_CANDLE  0x0B
#define TILE_FLAME_A 0x0C
#define TILE_FLAME_B 0x0D

void init_music(void);
void update_music(void);
void select_song(uint8_t id);
void init_vs_screen(void);
void update_vs_screen(void);
uint8_t get_song(void);

uint8_t game_state, play_phase, frame_cnt, state_timer;
uint8_t stage_num, virus_count, next_c1, next_c2, combo_mult, soul_charge;
uint8_t game_speed = 1;
uint8_t paused = 0;
uint8_t num_players = 0;
uint8_t das_timer = 0;
uint8_t hand_sec, hand_ticks, hand_col, hand_anim, hand_msg_timer;
const char *hand_msg;
const uint8_t speed_delays[3] = { 38, 22, 11 };
uint16_t score;
uint16_t hi_score = 500;
uint8_t pad_curr, pad_prev, pad_trig;

uint8_t board[256];
uint8_t clear_mask[256];
uint8_t dirty_mask[256];

uint8_t vs_shared_match(uint8_t p) {
  uint8_t x, y, i, col, run, found = 0;
  uint8_t *b = board + (p << 7);
  uint8_t *cm = clear_mask + (p << 7);
  for (i = 0; i < 128; ++i) cm[i] = 0;
  for (y = 0; y < 16; ++y) {
    run = 1;
    for (x = 1; x <= 8; ++x) {
      col = (x < 8) ? (b[y * 8 + x] & COLOR_MASK) : 0;
      if (col && col == (b[y * 8 + x - 1] & COLOR_MASK)) run++;
      else { if (run >= 4) { for (i = x - run; i < x; ++i) cm[y * 8 + i] = 1; found = 1; } run = 1; }
    }
  }
  for (x = 0; x < 8; ++x) {
    run = 1;
    for (y = 1; y <= 16; ++y) {
      col = (y < 16) ? (b[y * 8 + x] & COLOR_MASK) : 0;
      if (col && col == (b[(y - 1) * 8 + x] & COLOR_MASK)) run++;
      else { if (run >= 4) { for (i = y - run; i < y; ++i) cm[i * 8 + x] = 1; found = 1; } run = 1; }
    }
  }
  return found;
}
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
  // Background palettes (Skulls & locked capsules)
  0x0F, 0x00, 0x10, 0x30,  // BG 0: Charcoal bricks, white walls & text
  0x0F, 0x06, 0x16, 0x26,  // BG 1: Crimson Red
  0x0F, 0x0A, 0x1A, 0x2A,  // BG 2: Poison Green
  0x0F, 0x04, 0x14, 0x24,  // BG 3: Arcane Purple
  // Sprite palettes (Falling capsules, candles & blue flames)
  0x0F, 0x11, 0x21, 0x31,  // SPR 0: Cyan-Blue flames, icy candle wax & bone claw
  0x0F, 0x06, 0x16, 0x26,  // SPR 1: Crimson Red pill
  0x0F, 0x0A, 0x1A, 0x2A,  // SPR 2: Poison Green pill
  0x0F, 0x04, 0x14, 0x24   // SPR 3: Arcane Purple pill (matches BG 3 skulls!)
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



void draw_score_at(uint8_t x, uint8_t y) {
  uint16_t s = score;
  uint8_t d4 = 0, d3 = 0, d2 = 0, d1 = 0;
  while (s >= 10000) { s -= 10000; d4++; }
  while (s >= 1000)  { s -= 1000;  d3++; }
  while (s >= 100)   { s -= 100;   d2++; }
  while (s >= 10)    { s -= 10;    d1++; }
  vram_adr(NTADR_A(x, y));
  vram_write("SCORE ", 6);
  vram_put('0' + d4); vram_put('0' + d3); vram_put('0' + d2);
  vram_put('0' + d1); vram_put('0' + (uint8_t)s); vram_put('0');
}

void draw_hiscore_at(uint8_t x, uint8_t y) {
  uint16_t s = hi_score;
  uint8_t d4 = 0, d3 = 0, d2 = 0, d1 = 0;
  while (s >= 10000) { s -= 10000; d4++; }
  while (s >= 1000)  { s -= 1000;  d3++; }
  while (s >= 100)   { s -= 100;   d2++; }
  while (s >= 10)    { s -= 10;    d1++; }
  vram_adr(NTADR_A(x, y));
  vram_write("HI ", 3);
  vram_put('0' + d4); vram_put('0' + d3); vram_put('0' + d2);
  vram_put('0' + d1); vram_put('0' + (uint8_t)s); vram_put('0');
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
  for (y = 22; y <= 25; ++y) {
    vram_adr(NTADR_A(8, y));
    for (x = 0; x < 16; ++x) vram_put(TILE_EMPTY);
  }
  {
    uint8_t ly, lx, tid = 0x70;
    for (ly = 0; ly < 3; ++ly) {
      vram_adr(NTADR_A(8, 10 + ly));
      for (lx = 0; lx < 16; ++lx) vram_put(tid++);
    }
  }
  draw_hiscore_at(11, 23);
  vram_buf[0]  = MSB(NTADR_A(10, 18)) | NT_UPD_HORZ;
  vram_buf[1]  = LSB(NTADR_A(10, 18));
  vram_buf[2]  = 11;
  vram_buf[14] = MSB(NTADR_A(10, 24)) | NT_UPD_HORZ;
  vram_buf[15] = LSB(NTADR_A(10, 24));
  vram_buf[16] = 11;
  vram_buf[28] = MSB(NTADR_A(11, 23)) | NT_UPD_HORZ;
  vram_buf[29] = LSB(NTADR_A(11, 23));
  vram_buf[30] = 9;
  vram_buf[40] = NT_UPD_EOF;
  set_vram_update(vram_buf);
  game_state = STATE_TITLE; ppu_on_all();
}

void update_title_screen(void) {
  uint8_t i, idx_x, idx_y, sprid = 0, cx, cy, flame_tile;
  const char *msg = (frame_cnt & 0x20) ? "PRESS START" : "           ";
  const char *spd_str = (game_speed == 0) ? "SPEED: LOW " : (game_speed == 1) ? "SPEED: MED " : "SPEED: HIGH";

  const char *p_str = num_players ? "2 PLAYERS" : "1 PLAYER ";
  if (pad_trig & (PAD_UP | PAD_DOWN | PAD_SELECT)) { num_players ^= 1; play_sfx(SFX_ROTATE); }
  if (pad_trig & PAD_RIGHT) { game_speed = (game_speed + 1) % 3; play_sfx(SFX_ROTATE); }
  if (pad_trig & PAD_LEFT)  { game_speed = (game_speed + 2) % 3; play_sfx(SFX_ROTATE); }
  for (i = 0; i < 11; ++i) { vram_buf[3 + i] = msg[i]; vram_buf[17 + i] = spd_str[i]; }
  for (i = 0; i < 9; ++i)  { vram_buf[31 + i] = p_str[i]; }

  oam_clear();
  flame_tile = (frame_cnt & 0x08) ? TILE_FLAME_A : TILE_FLAME_B;
  for (i = 0; i < 6; ++i) {
    idx_y = ((frame_cnt >> 3) + (i * 5)) & 31;
    idx_x = (idx_y + 8) & 31;
    cx = 124 + (sin_tbl[idx_x] << 1);
    cy = 105+ sin_tbl[idx_y];
    sprid = oam_spr(cx, cy - 8, flame_tile, 0, sprid);
    sprid = oam_spr(cx, cy, TILE_CANDLE, 0, sprid);
  }

  if (pad_trig & PAD_START) {
    set_vram_update(NULL);
    my_srand(frame_cnt);
    stage_num = 1;
    score = 0;
    soul_charge = 0;
    if (num_players) { init_vs_screen(); game_state = STATE_VS; } else { game_state = STATE_CREDITS; }
  }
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
  if (num_players) { init_vs_screen(); game_state = STATE_VS; } else { game_state = STATE_CREDITS; }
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
    tries++; gx = my_rand8() & 7; gy = (stage_num <= 3 ? 6 : 5) + (my_rand8() % (stage_num <= 3 ? 6 : 7));
    idx = gy * BOARD_W + gx;
    if (board[idx] != CELL_EMPTY) continue;
    col = (my_rand8() % 3) + 1;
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
      if (type == TYPE_VIRUS) { if (virus_count > 0) virus_count--; if (soul_charge < 4) soul_charge++; score += (10 * (game_speed + 1) * combo_mult); } else { score += (2 * (game_speed + 1) * combo_mult); } if (score > hi_score) hi_score = score;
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
  vram_buf_put(NTADR_A(24, 19), '0' + soul_charge);

  if (combo_mult > 1) {
    vram_buf_put(NTADR_A(24, 20), 'x');
    vram_buf_put(NTADR_A(25, 20), '0' + combo_mult);
  } else {
    vram_buf_put(NTADR_A(24, 20), ' ');
    vram_buf_put(NTADR_A(25, 20), ' ');
  }
}

void init_game_screen(void);

void spawn_capsule(void) {
  cap.x = 3; cap.y = 0; cap.rot = 0;
  cap.color1 = next_c1; cap.color2 = next_c2;
  if (soul_charge >= 4) { next_c1 = COLOR_FLAME; soul_charge = 0; }
  else { next_c1 = (my_rand8() % 3) + 1; }
  next_c2 = (my_rand8() % 3) + 1;
  cap.drop_timer = 0; play_phase = PHASE_FALLING; combo_mult = 1;
  if (!can_place_capsule(cap.x, cap.y, cap.rot)) { hand_msg = "HEX SHIFT!  "; play_sfx(SFX_GAMEOVER); set_vram_update(NULL); game_state = STATE_GAMEOVER; }
}

void init_game_screen(void) {
  uint8_t x, y; uint16_t i;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) { board[i] = CELL_EMPTY; dirty_mask[i] = 0; }
  for (i = 0; i < 64; ++i) attr_shadow[i] = 0x00;
  spawn_viruses(4 + (stage_num << 1));
  hand_sec = 60; hand_ticks = 60; hand_col = my_rand8() & 7; hand_anim = 0;

  ppu_off(); oam_clear();
  vram_adr(NTADR_A(0, 0)); vram_fill(TILE_EMPTY, 1024);
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
  }
  for (y = 0; y < 28; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, y));
    for (x = 0; x < 18; ++x) vram_put(TILE_EMPTY);
  }
  for (y = 3; y <= 21; ++y) {
    vram_adr(NTADR_A(23, y));
    for (x = 0; x < 8; ++x) vram_put(TILE_EMPTY);
  }
  vram_adr(NTADR_A(9, 1));
  for (x = 0; x < 11; ++x) vram_put(TILE_EMPTY);

  for (y = 0; y < 24; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + y)); vram_put(TILE_WALL);
    vram_adr(NTADR_A(BOARD_ORIGIN_X + 16, BOARD_ORIGIN_Y + y)); vram_put(TILE_WALL);
  }
  vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + 24));
  for (x = 0; x < 18; ++x) vram_put(TILE_WALL);

  if (soul_charge >= 4) { next_c1 = COLOR_FLAME; soul_charge = 0; }
  else { next_c1 = (my_rand8() % 3) + 1; }
  next_c2 = (my_rand8() % 3) + 1;
  vram_adr(NTADR_A(24, 4));  vram_write("NEXT", 4);
  vram_adr(NTADR_A(24, 9));  vram_write("STAGE", 5);
  vram_adr(NTADR_A(24, 10)); vram_put('0' + (stage_num / 10)); vram_put('0' + (stage_num % 10));
  vram_adr(NTADR_A(24, 12)); vram_write("SKULLS", 6);
  vram_adr(NTADR_A(24, 13)); vram_put('0' + (virus_count / 10)); vram_put('0' + (virus_count % 10));
  vram_adr(NTADR_A(24, 15)); vram_write("SCORE", 5);
  vram_adr(NTADR_A(24, 16)); vram_write("000000", 6);
  vram_adr(NTADR_A(24, 18)); vram_write("SOUL", 4);
  vram_adr(NTADR_A(24, 19)); vram_write("0/4", 3);

  for (y = 0; y < BOARD_H; ++y) {
    for (x = 0; x < BOARD_W; ++x) {
      if (board[y * BOARD_W + x] != CELL_EMPTY) write_cell_vram_now(x, y);
    }
  }
  vram_buf_reset(); set_vram_update(vram_buf); ppu_on_all(); spawn_capsule();
}

uint8_t draw_meta_spr(uint8_t px, uint8_t py, uint8_t base, uint8_t pal, uint8_t sprid) {
  sprid = oam_spr(px,     py,     base,     pal, sprid);
  sprid = oam_spr(px + 8, py,     base + 1, pal, sprid);
  sprid = oam_spr(px,     py + 8, base + 2, pal, sprid);
  return  oam_spr(px + 8, py + 8, base + 3, pal, sprid);
}

void draw_active_capsule(void) {
  int8_t dx, dy; uint8_t sx1, sy1, sx2, sy2, sprid = 0, flm;
  get_second_offset(cap.rot, &dx, &dy);
  oam_clear();
  flm = (frame_cnt & 0x08) ? TILE_FLAME_A : TILE_FLAME_B;
  if (next_c1 == COLOR_FLAME) sprid = oam_spr(196, 51, flm, 3, sprid);
  else sprid = draw_meta_spr(192, 47, 0x18, next_c1, sprid);
  sprid = draw_meta_spr(208, 47, 0x18, next_c2, sprid);
  if (hand_anim > 0) {
    sprid = draw_meta_spr((BOARD_ORIGIN_X + (hand_col << 1)) * 8, 200 - (hand_anim >> 1), 0x1C, 0, sprid);
  } else if (hand_sec <= 3) {
    sprid = draw_meta_spr((BOARD_ORIGIN_X + (hand_col << 1)) * 8, 212 + (frame_cnt & 2), 0x1C, 0, sprid);
  }
  if (play_phase != PHASE_FALLING) return;

  sx1 = (BOARD_ORIGIN_X + (cap.x << 1)) * 8;
  sy1 = (BOARD_ORIGIN_Y + (cap.y << 1)) * 8 - 1;
  if (cap.color1 == COLOR_FLAME) sprid = oam_spr(sx1 + 4, sy1 + 4, flm, 3, sprid);
  else sprid = draw_meta_spr(sx1, sy1, 0x18, cap.color1, sprid);

  if ((int8_t)cap.y + dy >= 0) {
    sx2 = (BOARD_ORIGIN_X + ((cap.x + dx) << 1)) * 8;
    sy2 = (BOARD_ORIGIN_Y + ((cap.y + dy) << 1)) * 8 - 1;
    sprid = draw_meta_spr(sx2, sy2, 0x18, cap.color2, sprid);
  }
}

void lock_capsule(void) {
  int8_t dx, dy; uint8_t i1, i2;
  get_second_offset(cap.rot, &dx, &dy);
  i1 = cap.y * BOARD_W + cap.x; i2 = (cap.y + dy) * BOARD_W + (cap.x + dx);
  if (cap.rot == 0)      { board[i1] = TYPE_PILL_L | cap.color1; board[i2] = TYPE_PILL_R | cap.color2; }
  else if (cap.rot == 2) { board[i1] = TYPE_PILL_R | cap.color1; board[i2] = TYPE_PILL_L | cap.color2; }
  else if (cap.rot == 1) { board[i1] = TYPE_PILL_B | cap.color1; if ((int8_t)cap.y - 1 >= 0) board[i2] = TYPE_PILL_T | cap.color2; }
  else                   { board[i1] = TYPE_PILL_T | cap.color1; board[i2] = TYPE_PILL_B | cap.color2; }
  dirty_mask[i1] = 1;
  if ((int8_t)cap.y + dy >= 0) dirty_mask[i2] = 1;
  if (cap.color1 == COLOR_FLAME) {
    uint8_t m = find_matches();
    if (!m) { uint8_t k; for (k = 0; k < BOARD_W * BOARD_H; ++k) clear_mask[k] = 0; }
    clear_mask[i1] = 1;
    if (cap.x > 0) clear_mask[i1 - 1] = 1;
    if (cap.x < 7) clear_mask[i1 + 1] = 1;
    if (cap.y > 0) clear_mask[i1 - 8] = 1;
    if (cap.y < 11) clear_mask[i1 + 8] = 1;
    play_sfx(SFX_CLEAR); play_phase = PHASE_CLEAR; state_timer = 14;
  } else if (find_matches()) {
    play_sfx(SFX_CLEAR); play_phase = PHASE_CLEAR; state_timer = 14;
  } else {
    hand_msg = "CRYPT PUSH! "; play_sfx(SFX_LOCK); spawn_capsule();
  }
}

void update_skull_anim(void) {
  uint8_t i, ntx, nty, tile;
  if ((frame_cnt & 0x0F) != 0) return;
  tile = (frame_cnt & 0x10) ? 0x16 : 0x12; // Toggle only the bottom jaw tiles of each skull!
  for (i = 0; i < BOARD_W * BOARD_H; ++i) {
    if ((board[i] & TYPE_MASK) == TYPE_VIRUS) {
      ntx = BOARD_ORIGIN_X + ((i & 7) << 1);
      nty = BOARD_ORIGIN_Y + ((i >> 3) << 1) + 1;
      vram_buf_put(NTADR_A(ntx, nty), tile);
      vram_buf_put(NTADR_A(ntx + 1, nty), tile + 1);
    }
  }
}

void trigger_skeleton_hand(void) {
  uint8_t act = my_rand8() & 3;
  uint8_t r, idx, col;
  hand_anim = 28; hand_msg_timer = 120;

  if (act == 0) {
    // HARMFUL 1: Push target column up 1 row & plant a new skull at the bottom!
    if (board[hand_col] == CELL_EMPTY) {
      for (r = 0; r < BOARD_H - 1; ++r) {
        idx = r * BOARD_W + hand_col;
        board[idx] = board[idx + 8];
        if ((board[idx] & TYPE_MASK) == TYPE_PILL_L || (board[idx] & TYPE_MASK) == TYPE_PILL_R)
          board[idx] = TYPE_SINGLE | (board[idx] & COLOR_MASK);
        dirty_mask[idx] = 1;
      }
      col = (my_rand8() % 3) + 1;
      board[11 * BOARD_W + hand_col] = TYPE_VIRUS | col;
      dirty_mask[11 * BOARD_W + hand_col] = 1;
      virus_count++;
      queue_hud_vram();
    }
    hand_msg = "CRYPT PUSH! "; play_sfx(SFX_LOCK);
  } else if (act == 1) {
    // HARMFUL 2: Curse-scramble colors in that column
    for (r = 4; r < BOARD_H; ++r) {
      idx = r * BOARD_W + hand_col;
      if (board[idx] != CELL_EMPTY) {
        col = (my_rand8() % 3) + 1;
        board[idx] = (board[idx] & TYPE_MASK) | col;
        dirty_mask[idx] = 1;
      }
    }
    hand_msg = "HEX SHIFT!  "; play_sfx(SFX_GAMEOVER);
  } else if (act == 2) {
    // HELPFUL 1: Bone Snatch! Crush bottom 3 cells of the column & trigger cascade
    for (r = 0; r < BOARD_W * BOARD_H; ++r) clear_mask[r] = 0;
    for (r = 9; r < BOARD_H; ++r) {
      idx = r * BOARD_W + hand_col;
      if (board[idx] != CELL_EMPTY) clear_mask[idx] = 1;
    }
    hand_msg = "BONE SNATCH!"; execute_clear();
    queue_hud_vram();
    play_sfx(SFX_CLEAR);
    if (virus_count == 0) { set_vram_update(NULL); play_sfx(SFX_STAGE); game_state = (stage_num >= 6) ? STATE_VICTORY : STATE_STAGE_CLEAR; return; }
    play_phase = PHASE_CASCADE;
    state_timer = 6;
  } else {
    // HELPFUL 2: Arcane Gift (+2 Soul Charge!)
    hand_msg = "SOUL GIFT!  "; soul_charge += 2;
    if (soul_charge > 4) soul_charge = 4;
    queue_hud_vram();
    play_sfx(SFX_CLEAR);
  }
  hand_sec = 60;
  hand_col = my_rand8() & 7;
}

void update_game_screen(void) {
  vram_buf_reset();
  if (pad_trig & PAD_START) {
    uint8_t k, s = get_song();
    const char *p1 = paused ? " BONIFEX D  " : " - PAUSED - ";
    const char *p2 = paused ? "            " : ((s == 0) ? "BGM: DANSE  " : (s == 1) ? "BGM: TEARS  " : "BGM: 100YRS ");
    paused ^= 1;
    for (k = 0; k < 12; ++k) {
      vram_buf_put(NTADR_A(8 + k, 1), p1[k]);
      vram_buf_put(NTADR_A(8 + k, 2), p2[k]);
    }
    if (paused) {
      oam_clear();
      (*(volatile uint8_t*)0x4015) = 0x00;
    } else {
      (*(volatile uint8_t*)0x4015) = 0x0F;
      play_sfx(SFX_ROTATE);
    }
    return;
  }
  if (paused) {
    if (pad_trig & (PAD_LEFT | PAD_RIGHT | PAD_A | PAD_SELECT)) {
      uint8_t k, ns = (get_song() + ((pad_trig & PAD_LEFT) ? 2 : 1)) % 3;
      const char *p2 = (ns == 0) ? "BGM: DANSE  " : (ns == 1) ? "BGM: TEARS  " : "BGM: 100YRS ";
      select_song(ns);
      (*(volatile uint8_t*)0x4015) = 0x0F;
      play_sfx(SFX_ROTATE);
      for (k = 0; k < 12; ++k) vram_buf_put(NTADR_A(8 + k, 2), p2[k]);
    }
    return;
  }
  if (flush_dirty_vram()) { draw_active_capsule(); return; }
  update_skull_anim();

  if (hand_anim > 0) hand_anim--;
  if (hand_msg_timer > 0) {
    uint8_t m;
    hand_msg_timer--;
    for (m = 0; m < 12; ++m) vram_buf_put(NTADR_A(8 + m, 2), hand_msg_timer ? hand_msg[m] : ' ');
  }
  if (play_phase == PHASE_FALLING) {
    if (--hand_ticks == 0) {
      hand_ticks = 60;
      if (hand_sec > 0) hand_sec--;
      if (hand_sec == 0) { trigger_skeleton_hand(); draw_active_capsule(); return; }
    }
    if (pad_trig & PAD_LEFT) {
      if (can_place_capsule(cap.x - 1, cap.y, cap.rot)) cap.x--;
      das_timer = 14;
    } else if (pad_trig & PAD_RIGHT) {
      if (can_place_capsule(cap.x + 1, cap.y, cap.rot)) cap.x++;
      das_timer = 14;
    } else if (pad_curr & (PAD_LEFT | PAD_RIGHT)) {
      if (das_timer > 0) das_timer--;
      else {
        if ((pad_curr & PAD_LEFT) && can_place_capsule(cap.x - 1, cap.y, cap.rot)) cap.x--;
        if ((pad_curr & PAD_RIGHT) && can_place_capsule(cap.x + 1, cap.y, cap.rot)) cap.x++;
        das_timer = 4;
      }
    } else {
      das_timer = 0;
    }
    if (pad_trig & (PAD_A | PAD_B)) play_sfx(SFX_ROTATE);
    if (pad_trig & PAD_A) {
      uint8_t next_rot = (cap.rot + 1) & 3;
      if (can_place_capsule(cap.x, cap.y, next_rot)) cap.rot = next_rot;
      else if (can_place_capsule(cap.x - 1, cap.y, next_rot)) { cap.x--; cap.rot = next_rot; }
    }
    if (pad_trig & PAD_B) {
      uint8_t next_rot = (cap.rot + 3) & 3;
      if (can_place_capsule(cap.x, cap.y, next_rot)) cap.rot = next_rot;
      else if (can_place_capsule(cap.x - 1, cap.y, next_rot)) { cap.x--; cap.rot = next_rot; }
    }
    cap.drop_timer++;
    if (cap.drop_timer >= ((pad_curr & PAD_DOWN) ? 3 : (speed_delays[game_speed] - stage_num))) {
      cap.drop_timer = 0;
      if (can_place_capsule(cap.x, cap.y + 1, cap.rot)) cap.y++;
      else lock_capsule();
    }
  } else if (play_phase == PHASE_CLEAR) {
    if (state_timer > 0) state_timer--;
    else {
      execute_clear(); queue_hud_vram();
      if (virus_count == 0) {
        set_vram_update(NULL);
        play_sfx(SFX_STAGE);
        game_state = (stage_num >= 6) ? STATE_VICTORY : STATE_STAGE_CLEAR;
        return;
      }
      play_phase = PHASE_CASCADE; state_timer = 6;
    }
  } else if (play_phase == PHASE_CASCADE) {
    if (state_timer > 0) state_timer--;
    else if (apply_cascade_step()) state_timer = 6;
    else if (find_matches()) { if (combo_mult < 8) combo_mult <<= 1; play_sfx(SFX_CLEAR); play_phase = PHASE_CLEAR; state_timer = 14; }
    else spawn_capsule();
  }
  draw_active_capsule();
}

void init_gameover_screen(void) {
  ppu_off(); oam_clear();
  vram_adr(NTADR_A(0, 0)); vram_fill(TILE_EMPTY, 1024);
  vram_adr(NTADR_A(8, 11));  vram_write("YOU DONE GOOFED", 15);
  draw_score_at(10, 14);
  draw_hiscore_at(11, 16);
  vram_adr(NTADR_A(10, 19)); vram_write("PRESS START", 11);
  game_state = STATE_GAMEOVER; ppu_on_all();
}

void update_gameover_screen(void) {
  if (pad_trig & (PAD_START | PAD_A)) { stage_num = 1; score = 0; soul_charge = 0; game_state = STATE_GAME; }
}

void init_stageclear_screen(void) {
  uint8_t x, y;
  ppu_off(); oam_clear();
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
  }
  for (y = 8; y <= 19; ++y) {
    vram_adr(NTADR_A(6, y));
    for (x = 0; x < 20; ++x) vram_put(TILE_EMPTY);
  }
  vram_adr(NTADR_A(9, 10));  vram_write("STAGE 0", 7); vram_put('0' + stage_num); vram_write(" CLEAR!", 7);
  vram_adr(NTADR_A(10, 17)); vram_write("GET READY...", 12);
  vram_adr(NTADR_A(15, 13)); vram_put(0x10); vram_put(0x11);
  vram_adr(NTADR_A(15, 14)); vram_put(0x12); vram_put(0x13);
  state_timer = 180; game_state = STATE_STAGE_CLEAR; ppu_on_all();
}

void update_stageclear_screen(void) {
  uint8_t sprid = 0, flame = (frame_cnt & 0x08) ? TILE_FLAME_A : TILE_FLAME_B;
  oam_clear();
  sprid = oam_spr(96, 95, flame, 0, sprid); sprid = oam_spr(96, 103, TILE_CANDLE, 0, sprid);
  sprid = oam_spr(152, 95, flame, 0, sprid); sprid = oam_spr(152, 103, TILE_CANDLE, 0, sprid);
  if (state_timer > 0) state_timer--;
  if (state_timer == 0 || (pad_trig & (PAD_START | PAD_A))) { stage_num++; game_state = STATE_GAME; }
}

void init_victory_screen(void) {
  uint8_t x, y;
  ppu_off(); oam_clear();
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
  }
  for (y = 8; y <= 19; ++y) {
    vram_adr(NTADR_A(5, y));
    for (x = 0; x < 22; ++x) vram_put(TILE_EMPTY);
  }
  vram_adr(NTADR_A(8, 10));  vram_write("CONGRAGULATIONS", 15);
  vram_adr(NTADR_A(8, 12));  vram_write("YOU HAVE ESCAPED", 16);
  vram_adr(NTADR_A(8, 14));  vram_write("BONIFEX DUNGEON", 16);
  draw_score_at(10, 16);
  vram_adr(NTADR_A(10, 18)); vram_write("PRESS START", 11);
  game_state = STATE_VICTORY; ppu_on_all();
}

void update_victory_screen(void) {
  uint8_t i, idx_x, idx_y, sprid = 0, cx, cy, flame = (frame_cnt & 0x08) ? TILE_FLAME_A : TILE_FLAME_B;
  oam_clear();
  for (i = 0; i < 6; ++i) {
    idx_y = ((frame_cnt >> 1) + (i * 5)) & 31; idx_x = (idx_y + 8) & 31;
    cx = 124 + sin_tbl[idx_x] + (sin_tbl[idx_x] >> 1); cy = 108 + sin_tbl[idx_y];
    sprid = oam_spr(cx, cy - 8, flame, 0, sprid); sprid = oam_spr(cx, cy, TILE_CANDLE, 0, sprid);
  }
  if (pad_trig & (PAD_START | PAD_A)) game_state = STATE_TITLE;
}

void init_music(void);
void update_music(void);

void main(void) {
  pal_all(palette); pal_bright(4); bank_spr(1); bank_bg(1);
  init_music();
  (*(uint8_t*)0x07F0)++;
  my_srand((*(uint8_t*)0x07F0) * 73 + 19);
  init_title_screen();
  while (1) {
    ppu_wait_nmi(); frame_cnt++; if (!paused || (*(volatile uint8_t*)0x4015) != 0) { update_music(); update_sfx(); }
    pad_prev = pad_curr; pad_curr = pad_poll(0); pad_trig = pad_curr & ~pad_prev;
    if (game_state == STATE_TITLE) { update_title_screen(); if (game_state == STATE_CREDITS) init_credits_screen(); }
    else if (game_state == STATE_CREDITS) { update_credits_screen(); if (game_state == STATE_GAME) init_game_screen(); }
    else if (game_state == STATE_GAME) {
      update_game_screen();
      if (game_state == STATE_GAMEOVER) init_gameover_screen();
      else if (game_state == STATE_STAGE_CLEAR) init_stageclear_screen();
      else if (game_state == STATE_VICTORY) init_victory_screen();
    } else if (game_state == STATE_STAGE_CLEAR) { update_stageclear_screen(); if (game_state == STATE_GAME) init_game_screen(); }
    else if (game_state == STATE_VICTORY) { update_victory_screen(); if (game_state == STATE_TITLE) init_music();
  ppu_wait_nmi();
  my_srand((*(volatile uint8_t*)0x2002) ^ (*(volatile uint8_t*)0x00));
  init_title_screen(); }
    else { update_gameover_screen(); if (game_state == STATE_GAME) init_game_screen(); }
  }
}
