#include "neslib.h"
#include <stdint.h>
#include <stdlib.h>

//#link "chr_generic.s"

#define STATE_TITLE   0
#define STATE_CREDITS 1
#define STATE_GAME     2
#define STATE_GAMEOVER 3

#define PHASE_FALLING 0
#define PHASE_CLEAR   1
#define PHASE_CASCADE 2

#define BOARD_W 8
#define BOARD_H 16
#define BOARD_ORIGIN_X 12
#define BOARD_ORIGIN_Y 7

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
#define TILE_PILL    0x08
#define TILE_VIRUS   0x09
#define TILE_VIRUS_B 0x0A
#define TILE_CANDLE  0x0B
#define TILE_FLAME_A 0x0C
#define TILE_FLAME_B 0x0D

uint8_t game_state, play_phase, frame_cnt, state_timer;
uint8_t stage_num, virus_count;
uint8_t next_c1, next_c2;
uint8_t pad_curr, pad_prev, pad_trig;

uint8_t board[BOARD_W * BOARD_H];
uint8_t clear_mask[BOARD_W * BOARD_H];
uint8_t dirty_mask[BOARD_W * BOARD_H];
uint8_t attr_shadow[64];
uint8_t vram_buf[48];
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

uint8_t get_cell_tile(uint8_t cell) {
  uint8_t t = cell & TYPE_MASK;
  if (cell == CELL_EMPTY) return TILE_EMPTY;
  if (t == TYPE_VIRUS)  return TILE_VIRUS;
  if (t == TYPE_PILL_L) return 0x04;
  if (t == TYPE_PILL_R) return 0x05;
  if (t == TYPE_PILL_T) return 0x06;
  if (t == TYPE_PILL_B) return 0x07;
  return 0x08;
}

uint8_t get_quadrant_color(uint8_t ntx, uint8_t nty) {
  uint8_t bx = (ntx & ~1) - BOARD_ORIGIN_X;
  uint8_t by = (nty & ~1) - BOARD_ORIGIN_Y;
  uint8_t dx, dy, gx, gy, c;
  for (dy = 0; dy < 2; ++dy) {
    for (dx = 0; dx < 2; ++dx) {
      gx = bx + dx; gy = by + dy;
      if (gx < BOARD_W && gy < BOARD_H) {
        c = board[gy * BOARD_W + gx] & COLOR_MASK;
        if (c != 0) return c;
      }
    }
  }
  return 0;
}

void write_cell_vram_now(uint8_t gx, uint8_t gy) {
  uint8_t cell = board[gy * BOARD_W + gx];
  uint8_t ntx = BOARD_ORIGIN_X + gx;
  uint8_t nty = BOARD_ORIGIN_Y + gy;
  uint8_t attr_i = ((nty >> 2) << 3) + (ntx >> 2);
  uint8_t shift  = ((nty & 2) << 1) + (ntx & 2);
  uint8_t tile   = (cell == CELL_EMPTY) ? TILE_EMPTY :
                   get_cell_tile(cell);

  attr_shadow[attr_i] = (attr_shadow[attr_i] & ~(0x03 << shift)) | (get_quadrant_color(ntx, nty) << shift);
  vram_adr(NTADR_A(ntx, nty));
  vram_put(tile);
  vram_adr(0x23C0 + attr_i);
  vram_put(attr_shadow[attr_i]);
}
uint8_t flush_dirty_vram(void) {
  uint8_t i, gx, gy, cell, ntx, nty, attr_i, shift, tile, sent = 0;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) {
    if (dirty_mask[i]) {
      if (sent >= 7) return 1;
      dirty_mask[i] = 0;
      gx = i & 7;
      gy = i >> 3;
      cell = board[i];
      ntx = BOARD_ORIGIN_X + gx;
      nty = BOARD_ORIGIN_Y + gy;
      attr_i = ((nty >> 2) << 3) + (ntx >> 2);
      shift  = ((nty & 2) << 1) + (ntx & 2);
      tile   = (cell == CELL_EMPTY) ? TILE_EMPTY :
               get_cell_tile(cell);

      attr_shadow[attr_i] = (attr_shadow[attr_i] & ~(0x03 << shift)) | (get_quadrant_color(ntx, nty) << shift);
      vram_buf_put(NTADR_A(ntx, nty), tile);
      vram_buf_put(0x23C0 + attr_i, attr_shadow[attr_i]);
      sent++;
    }
  }
  return 0;
}

void init_title_screen(void) {
  uint8_t x, y;
  ppu_off();
  oam_clear();
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
  }
  for (y = 9; y <= 13; ++y) {
    vram_adr(NTADR_A(8, y));
    for (x = 0; x < 16; ++x) vram_put(TILE_EMPTY);
  }
  vram_adr(NTADR_A(11, 11));
  vram_write("BONIFEX D", 9);

  vram_buf[0] = MSB(NTADR_A(10, 18)) | NT_UPD_HORZ;
  vram_buf[1] = LSB(NTADR_A(10, 18));
  vram_buf[2] = 11;
  vram_buf[14] = NT_UPD_EOF;
  set_vram_update(vram_buf);
  game_state = STATE_TITLE;
  ppu_on_all();
}

void update_title_screen(void) {
  uint8_t i, idx_x, idx_y, sprid, cx, cy, flame_tile;
  const char *msg = (frame_cnt & 0x20) ? "PRESS START" : "           ";
  for (i = 0; i < 11; ++i) vram_buf[3 + i] = msg[i];

  oam_clear();
  sprid = 0;
  flame_tile = (frame_cnt & 0x08) ? TILE_FLAME_A : TILE_FLAME_B;
  for (i = 0; i < 4; ++i) {
    idx_y = ((frame_cnt >> 2) + (i * 8)) & 31;
    idx_x = (idx_y + 8) & 31;
    cx = 124 + sin_tbl[idx_x] + (sin_tbl[idx_x] >> 1);
    cy = 112 + sin_tbl[idx_y];
    sprid = oam_spr(cx, cy - 8, flame_tile, 3, sprid);
    sprid = oam_spr(cx, cy, TILE_CANDLE, 0, sprid);
  }

  if (pad_trig & PAD_START) {
    set_vram_update(NULL);
    srand(frame_cnt);
    stage_num = 1;
    game_state = STATE_CREDITS;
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
  int8_t dx, dy;
  get_second_offset(nrot, &dx, &dy);
  return is_cell_free(nx, ny) && is_cell_free(nx + dx, ny + dy);
}

void spawn_viruses(uint8_t target) {
  uint8_t placed = 0, tries = 0, gx, gy, col, idx;
  virus_count = 0;
  while (placed < target && tries < 250) {
    tries++;
    gx = rand8() & 7;
    gy = 6 + (rand8() % 10);
    idx = gy * BOARD_W + gx;
    if (board[idx] != CELL_EMPTY) continue;

    col = (rand8() % 3) + 1;
    if (gx >= 2 && (board[idx - 1] & COLOR_MASK) == col && (board[idx - 2] & COLOR_MASK) == col) continue;
    if (gy <= 13 && (board[idx + 8] & COLOR_MASK) == col && (board[idx + 16] & COLOR_MASK) == col) continue;

    board[idx] = TYPE_VIRUS | col;
    placed++;
    virus_count++;
  }
}

uint8_t find_matches(void) {
  uint8_t x, y, i, col, run, found = 0;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) clear_mask[i] = 0;

  for (y = 0; y < BOARD_H; ++y) {
    run = 1;
    for (x = 1; x <= BOARD_W; ++x) {
      col = (x < BOARD_W) ? (board[y * BOARD_W + x] & COLOR_MASK) : 0;
      if (col != 0 && col == (board[y * BOARD_W + x - 1] & COLOR_MASK)) {
        run++;
      } else {
        if (run >= 4) {
          for (i = x - run; i < x; ++i) clear_mask[y * BOARD_W + i] = 1;
          found = 1;
        }
        run = 1;
      }
    }
  }

  for (x = 0; x < BOARD_W; ++x) {
    run = 1;
    for (y = 1; y <= BOARD_H; ++y) {
      col = (y < BOARD_H) ? (board[y * BOARD_W + x] & COLOR_MASK) : 0;
      if (col != 0 && col == (board[(y - 1) * BOARD_W + x] & COLOR_MASK)) {
        run++;
      } else {
        if (run >= 4) {
          for (i = y - run; i < y; ++i) clear_mask[i * BOARD_W + x] = 1;
          found = 1;
        }
        run = 1;
      }
    }
  }
  return found;
}

void execute_clear(void) {
  uint8_t i, type;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) {
    if (clear_mask[i]) {
      type = board[i] & TYPE_MASK;
      if (type == TYPE_VIRUS && virus_count > 0) virus_count--;
      if (type == TYPE_PILL_L && (i & 7) < 7 && !clear_mask[i + 1]) board[i + 1] = TYPE_SINGLE | (board[i + 1] & COLOR_MASK);
      else if (type == TYPE_PILL_R && (i & 7) > 0 && !clear_mask[i - 1]) board[i - 1] = TYPE_SINGLE | (board[i - 1] & COLOR_MASK);
      else if (type == TYPE_PILL_T && i < 120 && !clear_mask[i + 8]) board[i + 8] = TYPE_SINGLE | (board[i + 8] & COLOR_MASK);
      else if (type == TYPE_PILL_B && i >= 8 && !clear_mask[i - 8]) board[i - 8] = TYPE_SINGLE | (board[i - 8] & COLOR_MASK);
      board[i] = CELL_EMPTY;
      dirty_mask[i] = 1;
    }
  }
}

uint8_t apply_cascade_step(void) {
  int8_t y, x;
  uint8_t idx, type, moved = 0;
  for (y = BOARD_H - 2; y >= 0; --y) {
    for (x = 0; x < BOARD_W; ++x) {
      idx = y * BOARD_W + x;
      type = board[idx] & TYPE_MASK;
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
        dirty_mask[idx] = dirty_mask[idx + 8] = 1;
        moved = 1;
      }
    }
  }
  return moved;
}
void queue_hud_vram(void) {
  vram_buf_put(NTADR_A(22, 12), '0' + (virus_count / 10));
  vram_buf_put(NTADR_A(23, 12), '0' + (virus_count % 10));
}

void init_game_screen(void);

void spawn_capsule(void) {
  cap.x = 3; cap.y = 0; cap.rot = 0;
  cap.color1 = next_c1;
  cap.color2 = next_c2;
  next_c1 = (rand8() % 3) + 1;
  next_c2 = (rand8() % 3) + 1;
  cap.drop_timer = 0;
  play_phase = PHASE_FALLING;

  if (!can_place_capsule(cap.x, cap.y, cap.rot)) {
    set_vram_update(NULL);
    game_state = STATE_GAMEOVER;
  }
}

void init_game_screen(void) {
  uint8_t x, y;
  uint16_t i;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) { board[i] = CELL_EMPTY; dirty_mask[i] = 0; }
  for (i = 0; i < 64; ++i) attr_shadow[i] = 0x00;

  spawn_viruses(4 + (stage_num << 1));

  ppu_off();
  oam_clear();
  vram_adr(NTADR_A(0, 0));
  vram_fill(TILE_EMPTY, 1024);
  vram_adr(NTADR_A(11, 3));

  for (y = 0; y < BOARD_H; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
    vram_adr(NTADR_A(BOARD_ORIGIN_X + BOARD_W, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
  }
  vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + BOARD_H));
  for (x = 0; x < BOARD_W + 2; ++x) vram_put(TILE_WALL);

  next_c1 = (rand8() % 3) + 1;
  next_c2 = (rand8() % 3) + 1;
  vram_adr(NTADR_A(22, 4));
  vram_write("NEXT", 4);
  vram_adr(NTADR_A(22, 8));
  vram_write("STAGE", 5);
  vram_adr(NTADR_A(22, 9));
  vram_put('0' + (stage_num / 10));
  vram_put('0' + (stage_num % 10));

  vram_adr(NTADR_A(22, 11));
  vram_write("SKULLS", 6);
  vram_adr(NTADR_A(22, 12));
  vram_put('0' + (virus_count / 10));
  vram_put('0' + (virus_count % 10));

  for (y = 0; y < BOARD_H; ++y) {
    for (x = 0; x < BOARD_W; ++x) {
      if (board[y * BOARD_W + x] != CELL_EMPTY) write_cell_vram_now(x, y);
    }
  }

  vram_buf_reset();
  set_vram_update(vram_buf);
  ppu_on_all();
  spawn_capsule();
}

void draw_active_capsule(void) {
  int8_t dx, dy;
  uint8_t sx1, sy1, sx2, sy2, sprid = 0;
  get_second_offset(cap.rot, &dx, &dy);

  oam_clear();
  sprid = oam_spr(176, 39, 0x04, next_c1, sprid);
  sprid = oam_spr(184, 39, 0x05, next_c2, sprid);
  if (play_phase != PHASE_FALLING) return;

  sx1 = (BOARD_ORIGIN_X + cap.x) * 8;
  sy1 = (BOARD_ORIGIN_Y + cap.y) * 8 - 1;
  sprid = oam_spr(sx1, sy1, TILE_PILL, cap.color1, sprid);

  if ((int8_t)cap.y + dy >= 0) {
    sx2 = (BOARD_ORIGIN_X + cap.x + dx) * 8;
    sy2 = (BOARD_ORIGIN_Y + cap.y + dy) * 8 - 1;
    sprid = oam_spr(sx2, sy2, TILE_PILL, cap.color2, sprid);
  }
}

void lock_capsule(void) {
  int8_t dx, dy;
  uint8_t i1, i2;
  get_second_offset(cap.rot, &dx, &dy);
  i1 = cap.y * BOARD_W + cap.x;
  i2 = (cap.y + dy) * BOARD_W + (cap.x + dx);

  if (cap.rot == 0)      { board[i1] = TYPE_PILL_L | cap.color1; board[i2] = TYPE_PILL_R | cap.color2; }
  else if (cap.rot == 2) { board[i1] = TYPE_PILL_R | cap.color1; board[i2] = TYPE_PILL_L | cap.color2; }
  else if (cap.rot == 1) { board[i1] = TYPE_PILL_B | cap.color1; if ((int8_t)cap.y - 1 >= 0) board[i2] = TYPE_PILL_T | cap.color2; }
  else                   { board[i1] = TYPE_PILL_T | cap.color1; board[i2] = TYPE_PILL_B | cap.color2; }

  dirty_mask[i1] = 1;
  if ((int8_t)cap.y + dy >= 0) dirty_mask[i2] = 1;

  if (find_matches()) { play_phase = PHASE_CLEAR; state_timer = 14; }
  else spawn_capsule();
}
void update_skull_anim(void) {
  uint8_t i, gx, gy, tile;
  if ((frame_cnt & 0x0F) != 0) return; // Flip jaw every 16 frames (~3.75x/sec)
  tile = (frame_cnt & 0x10) ? TILE_VIRUS_B : TILE_VIRUS;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) {
    if ((board[i] & TYPE_MASK) == TYPE_VIRUS) {
      gx = BOARD_ORIGIN_X + (i & 7);
      gy = BOARD_ORIGIN_Y + (i >> 3);
      vram_buf_put(NTADR_A(gx, gy), tile);
    }
  }
}

void update_game_screen(void) {
  vram_buf_reset();
  if (flush_dirty_vram()) { draw_active_capsule(); return; }
  update_skull_anim();

  if (play_phase == PHASE_FALLING) {
    if ((pad_trig & PAD_LEFT) && can_place_capsule(cap.x - 1, cap.y, cap.rot)) cap.x--;
    if ((pad_trig & PAD_RIGHT) && can_place_capsule(cap.x + 1, cap.y, cap.rot)) cap.x++;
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
    if (cap.drop_timer >= ((pad_curr & PAD_DOWN) ? 3 : 30)) {
      cap.drop_timer = 0;
      if (can_place_capsule(cap.x, cap.y + 1, cap.rot)) cap.y++;
      else lock_capsule();
    }
  } else if (play_phase == PHASE_CLEAR) {
    if (state_timer > 0) state_timer--;
    else {
      execute_clear();
      queue_hud_vram();
      if (virus_count == 0) { set_vram_update(NULL); stage_num++; init_game_screen(); return; }
      play_phase = PHASE_CASCADE;
      state_timer = 6;
    }
  } else if (play_phase == PHASE_CASCADE) {
    if (state_timer > 0) state_timer--;
    else if (apply_cascade_step()) state_timer = 6;
    else if (find_matches()) { play_phase = PHASE_CLEAR; state_timer = 14; }
    else spawn_capsule();
  }
  draw_active_capsule();
}

void init_gameover_screen(void) {
  ppu_off();
  oam_clear();
  vram_adr(NTADR_A(0, 0));
  vram_fill(TILE_EMPTY, 1024);
  vram_adr(NTADR_A(8, 12));
  vram_write("YOU DONE GOOFED", 15);
  vram_adr(NTADR_A(10, 16));
  vram_write("PRESS START", 11);
  game_state = STATE_GAMEOVER;
  ppu_on_all();
}

void update_gameover_screen(void) {
  if (pad_trig & (PAD_START | PAD_A)) {
    stage_num = 1;
    game_state = STATE_GAME;
  }
}

void main(void) {
  pal_all(palette);
  pal_bright(4);
  bank_spr(1);
  bank_bg(1);
  init_title_screen();

  while (1) {
    ppu_wait_nmi();
    frame_cnt++;
    pad_prev = pad_curr;
    pad_curr = pad_poll(0);
    pad_trig = pad_curr & ~pad_prev;

    if (game_state == STATE_TITLE) {
      update_title_screen();
      if (game_state == STATE_CREDITS) init_credits_screen();
    } else if (game_state == STATE_CREDITS) {
      update_credits_screen();
      if (game_state == STATE_GAME) init_game_screen();
    } else if (game_state == STATE_GAME) {
      update_game_screen();
      if (game_state == STATE_GAMEOVER) init_gameover_screen();
    } else {
      update_gameover_screen();
      if (game_state == STATE_GAME) init_game_screen();
    }
  }
}
