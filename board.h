
#ifndef BOARD_H
#define BOARD_H

#include "config.h"

struct Capsule {
  uint8_t x, y, color1, color2, rot, drop_timer;
} cap;

void init_game_screen(void);

void queue_cell_vram(uint8_t gx, uint8_t gy) {
  uint8_t cell = board[gy * BOARD_W + gx];
  uint8_t ntx = BOARD_ORIGIN_X + gx;
  uint8_t nty = BOARD_ORIGIN_Y + gy;
  uint8_t attr_i = ((nty >> 2) << 3) + (ntx >> 2);
  uint8_t shift  = ((nty & 2) << 1) + (ntx & 2);
  uint8_t tile   = (cell == CELL_EMPTY) ? TILE_EMPTY :
                   ((cell & TYPE_MASK) == TYPE_VIRUS) ? TILE_VIRUS : TILE_PILL;

  attr_shadow[attr_i] = (attr_shadow[attr_i] & ~(0x03 << shift)) | ((cell & COLOR_MASK) << shift);
  vram_buf_put(NTADR_A(ntx, nty), tile);
  vram_buf_put(0x23C0 + attr_i, attr_shadow[attr_i]);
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

void spawn_capsule(void) {
  cap.x = 3;
  cap.y = 0;
  cap.rot = 0;
  cap.color1 = (rand8() % 3) + 1;
  cap.color2 = (rand8() % 3) + 1;
  cap.drop_timer = 0;

  if (!can_place_capsule(cap.x, cap.y, cap.rot)) {
    set_vram_update(NULL);
    init_game_screen();
  }
}

void init_game_screen(void) {
  uint8_t x, y;
  uint16_t i;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) board[i] = CELL_EMPTY;
  for (i = 0; i < 64; ++i) attr_shadow[i] = 0x00;

  ppu_off();
  oam_clear();

  vram_adr(NTADR_A(0, 0));
  vram_fill(TILE_EMPTY, 1024);

  vram_adr(NTADR_A(11, 3));
  vram_write("BONIFEX D", 9);

  for (y = 0; y < BOARD_H; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
    vram_adr(NTADR_A(BOARD_ORIGIN_X + BOARD_W, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
  }
  vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + BOARD_H));
  for (x = 0; x < BOARD_W + 2; ++x) vram_put(TILE_WALL);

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
  get_second_offset(cap.rot, &dx, &dy);

  if (cap.rot == 0) {
    board[cap.y * BOARD_W + cap.x]       = TYPE_PILL_L | cap.color1;
    board[cap.y * BOARD_W + (cap.x + 1)] = TYPE_PILL_R | cap.color2;
  } else if (cap.rot == 2) {
    board[cap.y * BOARD_W + cap.x]       = TYPE_PILL_R | cap.color1;
    board[cap.y * BOARD_W + (cap.x - 1)] = TYPE_PILL_L | cap.color2;
  } else if (cap.rot == 1) {
    board[cap.y * BOARD_W + cap.x] = TYPE_PILL_B | cap.color1;
    if ((int8_t)cap.y - 1 >= 0) board[(cap.y - 1) * BOARD_W + cap.x] = TYPE_PILL_T | cap.color2;
  } else {
    board[cap.y * BOARD_W + cap.x]       = TYPE_PILL_T | cap.color1;
    board[(cap.y + 1) * BOARD_W + cap.x] = TYPE_PILL_B | cap.color2;
  }

  queue_cell_vram(cap.x, cap.y);
  if ((int8_t)cap.y + dy >= 0) queue_cell_vram(cap.x + dx, cap.y + dy);

  spawn_capsule();
}

void update_game_screen(void) {
  vram_buf_reset();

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

  draw_active_capsule();
}

#endif
