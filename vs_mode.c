#include "neslib.h"
#include <stdint.h>
#include <stdlib.h>

#define VS_W 8
#define VS_H 16
#define VS_Y 6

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

#define VS_FALLING 0
#define VS_CLEAR   1
#define VS_CASCADE 2

extern uint8_t frame_cnt, game_speed, game_state;
extern const uint8_t speed_delays[3];
extern uint8_t vram_buf[64];
extern uint8_t vram_idx;
void vram_buf_reset(void);
void vram_buf_put(uint16_t addr, uint8_t val);
void play_sfx(uint8_t id);
void select_song(uint8_t id);
uint8_t get_song(void);

struct VsPlayer {
  uint8_t board[VS_W * VS_H];
  uint8_t clear_m[VS_W * VS_H];
  uint8_t dirty_m[VS_W * VS_H];
  uint8_t orig_x, pad_c, pad_p, pad_t, das_t;
  uint8_t phase, timer, viruses, soul, combo, wins;
  uint8_t cx, cy, c1, c2, rot, drop_t, nc1, nc2;
};

struct VsPlayer vp[2];
uint8_t vs_attr[64];
uint8_t vs_winner, vs_paused;

uint8_t vs_cell_tile(uint8_t c) {
  uint8_t t = c & TYPE_MASK;
  if (c == CELL_EMPTY) return 0x00;
  if (t == TYPE_VIRUS) return (frame_cnt & 0x10) ? 0x0A : 0x09;
  if (t == TYPE_PILL_L) return 0x04;
  if (t == TYPE_PILL_R) return 0x05;
  if (t == TYPE_PILL_T) return 0x06;
  if (t == TYPE_PILL_B) return 0x07;
  return 0x08;
}

uint8_t vs_quad_col(uint8_t ntx, uint8_t nty) {
  uint8_t bx = (ntx & ~1), by = (nty & ~1) - VS_Y, dx, dy, gx, gy, c, p;
  for (p = 0; p < 2; ++p) {
    if (bx >= vp[p].orig_x && bx < vp[p].orig_x + VS_W) {
      for (dy = 0; dy < 2; ++dy) {
        for (dx = 0; dx < 2; ++dx) {
          gx = (bx - vp[p].orig_x) + dx; gy = by + dy;
          if (gx < VS_W && gy < VS_H) {
            c = vp[p].board[gy * VS_W + gx] & COLOR_MASK;
            if (c) return c;
          }
        }
      }
    }
  }
  return 0;
}

void vs_write_now(uint8_t p, uint8_t gx, uint8_t gy) {
  uint8_t c = vp[p].board[gy * VS_W + gx];
  uint8_t ntx = vp[p].orig_x + gx, nty = VS_Y + gy;
  uint8_t ai = ((nty >> 2) << 3) + (ntx >> 2), sh = ((nty & 2) << 1) + (ntx & 2);
  vs_attr[ai] = (vs_attr[ai] & ~(0x03 << sh)) | (vs_quad_col(ntx, nty) << sh);
  vram_adr(NTADR_A(ntx, nty)); vram_put(vs_cell_tile(c));
  vram_adr(0x23C0 + ai); vram_put(vs_attr[ai]);
}

uint8_t vs_flush_dirty(void) {
  uint8_t p, i, gx, gy, ntx, nty, ai, sh, sent = 0;
  for (p = 0; p < 2; ++p) {
    for (i = 0; i < VS_W * VS_H; ++i) {
      if (vp[p].dirty_m[i]) {
        if (sent >= 6) return 1;
        vp[p].dirty_m[i] = 0;
        gx = i & 7; gy = i >> 3;
        ntx = vp[p].orig_x + gx; nty = VS_Y + gy;
        ai = ((nty >> 2) << 3) + (ntx >> 2); sh = ((nty & 2) << 1) + (ntx & 2);
        vs_attr[ai] = (vs_attr[ai] & ~(0x03 << sh)) | (vs_quad_col(ntx, nty) << sh);
        vram_buf_put(NTADR_A(ntx, nty), vs_cell_tile(vp[p].board[i]));
        vram_buf_put(0x23C0 + ai, vs_attr[ai]);
        sent++;
      }
    }
  }
  return 0;
}
void vs_offset(uint8_t rot, int8_t *dx, int8_t *dy) {
  if (rot == 0)      { *dx = 1;  *dy = 0;  }
  else if (rot == 1) { *dx = 0;  *dy = -1; }
  else if (rot == 2) { *dx = -1; *dy = 0;  }
  else               { *dx = 0;  *dy = 1;  }
}

uint8_t vs_free(uint8_t p, int8_t gx, int8_t gy) {
  if (gx < 0 || gx >= VS_W || gy >= VS_H) return 0;
  if (gy < 0) return 1;
  return vp[p].board[gy * VS_W + gx] == CELL_EMPTY;
}

uint8_t vs_can_place(uint8_t p, int8_t nx, int8_t ny, uint8_t r) {
  int8_t dx, dy; vs_offset(r, &dx, &dy);
  return vs_free(p, nx, ny) && vs_free(p, nx + dx, ny + dy);
}

void vs_hud_update(void) {
  vram_buf_put(NTADR_A(14, 13), '0' + (vp[0].viruses / 10));
  vram_buf_put(NTADR_A(15, 13), '0' + (vp[0].viruses % 10));
  vram_buf_put(NTADR_A(17, 13), '0' + (vp[1].viruses / 10));
  vram_buf_put(NTADR_A(18, 13), '0' + (vp[1].viruses % 10));
}

void vs_send_garbage(uint8_t target, uint8_t count) {
  uint8_t k, col, gx;
  for (k = 0; k < count; ++k) {
    gx = rand8() & 7;
    if (vp[target].board[gx] == CELL_EMPTY) {
      col = (rand8() % 3) + 1;
      vp[target].board[gx] = TYPE_SINGLE | col;
      vp[target].dirty_m[gx] = 1;
    }
  }
}

void vs_spawn_cap(uint8_t p) {
  vp[p].cx = 3; vp[p].cy = 0; vp[p].rot = 0;
  vp[p].c1 = vp[p].nc1; vp[p].c2 = vp[p].nc2;
  if (vp[p].soul >= 4) { vp[p].nc1 = COLOR_FLAME; vp[p].soul = 0; }
  else vp[p].nc1 = (rand8() % 3) + 1;
  vp[p].nc2 = (rand8() % 3) + 1;
  vp[p].drop_t = 0; vp[p].phase = VS_FALLING; vp[p].combo = 1;
  if (!vs_can_place(p, vp[p].cx, vp[p].cy, 0)) {
    vs_winner = (p ^ 1) + 1;
    vp[p ^ 1].wins++;
    play_sfx(4);
  }
}

uint8_t vs_find_matches(uint8_t p) {
  uint8_t x, y, i, col, run, found = 0;
  for (i = 0; i < VS_W * VS_H; ++i) vp[p].clear_m[i] = 0;
  for (y = 0; y < VS_H; ++y) {
    run = 1;
    for (x = 1; x <= VS_W; ++x) {
      col = (x < VS_W) ? (vp[p].board[y * VS_W + x] & COLOR_MASK) : 0;
      if (col != 0 && col == (vp[p].board[y * VS_W + x - 1] & COLOR_MASK)) run++;
      else { if (run >= 4) { for (i = x - run; i < x; ++i) vp[p].clear_m[y * VS_W + i] = 1; found = 1; } run = 1; }
    }
  }
  for (x = 0; x < VS_W; ++x) {
    run = 1;
    for (y = 1; y <= VS_H; ++y) {
      col = (y < VS_H) ? (vp[p].board[y * VS_W + x] & COLOR_MASK) : 0;
      if (col != 0 && col == (vp[p].board[(y - 1) * VS_W + x] & COLOR_MASK)) run++;
      else { if (run >= 4) { for (i = y - run; i < y; ++i) vp[p].clear_m[i * VS_W + x] = 1; found = 1; } run = 1; }
    }
  }
  return found;
}

void vs_exec_clear(uint8_t p) {
  uint8_t i, t;
  for (i = 0; i < VS_W * VS_H; ++i) {
    if (vp[p].clear_m[i]) {
      t = vp[p].board[i] & TYPE_MASK;
      if (t == TYPE_VIRUS) { if (vp[p].viruses > 0) vp[p].viruses--; if (vp[p].soul < 4) vp[p].soul++; }
      if (t == TYPE_PILL_L && (i & 7) < 7 && !vp[p].clear_m[i + 1]) vp[p].board[i + 1] = TYPE_SINGLE | (vp[p].board[i + 1] & COLOR_MASK);
      else if (t == TYPE_PILL_R && (i & 7) > 0 && !vp[p].clear_m[i - 1]) vp[p].board[i - 1] = TYPE_SINGLE | (vp[p].board[i - 1] & COLOR_MASK);
      else if (t == TYPE_PILL_T && i < 120 && !vp[p].clear_m[i + 8]) vp[p].board[i + 8] = TYPE_SINGLE | (vp[p].board[i + 8] & COLOR_MASK);
      else if (t == TYPE_PILL_B && i >= 8 && !vp[p].clear_m[i - 8]) vp[p].board[i - 8] = TYPE_SINGLE | (vp[p].board[i - 8] & COLOR_MASK);
      vp[p].board[i] = CELL_EMPTY; vp[p].dirty_m[i] = 1;
    }
  }
}

uint8_t vs_cascade(uint8_t p) {
  int8_t y, x; uint8_t idx, t, moved = 0;
  for (y = VS_H - 2; y >= 0; --y) {
    for (x = 0; x < VS_W; ++x) {
      idx = y * VS_W + x; t = vp[p].board[idx] & TYPE_MASK;
      if (vp[p].board[idx] == CELL_EMPTY || t == TYPE_VIRUS) continue;
      if (t == TYPE_PILL_L) {
        if (x < 7 && vp[p].board[idx + 8] == CELL_EMPTY && vp[p].board[idx + 9] == CELL_EMPTY) {
          vp[p].board[idx + 8] = vp[p].board[idx]; vp[p].board[idx + 9] = vp[p].board[idx + 1];
          vp[p].board[idx] = vp[p].board[idx + 1] = CELL_EMPTY;
          vp[p].dirty_m[idx] = vp[p].dirty_m[idx + 1] = vp[p].dirty_m[idx + 8] = vp[p].dirty_m[idx + 9] = 1;
          moved = 1;
        }
      } else if (t != TYPE_PILL_R && vp[p].board[idx + 8] == CELL_EMPTY) {
        vp[p].board[idx + 8] = vp[p].board[idx]; vp[p].board[idx] = CELL_EMPTY;
        vp[p].dirty_m[idx] = vp[p].dirty_m[idx + 8] = 1; moved = 1;
      }
    }
  }
  return moved;
}
void init_vs_screen(void) {
  uint8_t p, x, y, gx, gy, col, idx, placed, tries;
  uint16_t i;
  vs_winner = 0; vs_paused = 0;
  vp[0].orig_x = 3; vp[1].orig_x = 21;
  for (i = 0; i < 64; ++i) vs_attr[i] = 0x00;

  for (p = 0; p < 2; ++p) {
    for (i = 0; i < VS_W * VS_H; ++i) { vp[p].board[i] = CELL_EMPTY; vp[p].dirty_m[i] = 0; }
    vp[p].viruses = 0; vp[p].soul = 0; placed = 0; tries = 0;
    while (placed < 8 && tries < 200) {
      tries++; gx = rand8() & 7; gy = 7 + (rand8() % 9); idx = gy * VS_W + gx;
      if (vp[p].board[idx] != CELL_EMPTY) continue;
      col = (rand8() % 3) + 1;
      if (gx >= 2 && (vp[p].board[idx - 1] & COLOR_MASK) == col && (vp[p].board[idx - 2] & COLOR_MASK) == col) continue;
      if (gy <= 13 && (vp[p].board[idx + 8] & COLOR_MASK) == col && (vp[p].board[idx + 16] & COLOR_MASK) == col) continue;
      vp[p].board[idx] = TYPE_VIRUS | col; placed++; vp[p].viruses++;
    }
    vp[p].nc1 = (rand8() % 3) + 1; vp[p].nc2 = (rand8() % 3) + 1;
  }

  ppu_off(); oam_clear();
  vram_adr(NTADR_A(0, 0)); vram_fill(0x00, 1024);
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) vram_put(((x + y) & 1) ? 0x01 : 0x02);
  }
  for (p = 0; p < 2; ++p) {
    for (y = 0; y < 23; ++y) {
      vram_adr(NTADR_A(vp[p].orig_x - 1, y));
      for (x = 0; x < 10; ++x) vram_put(0x00);
    }
    for (y = 0; y < VS_H; ++y) {
      vram_adr(NTADR_A(vp[p].orig_x - 1, VS_Y + y)); vram_put(0x03);
      vram_adr(NTADR_A(vp[p].orig_x + 8, VS_Y + y)); vram_put(0x03);
    }
    vram_adr(NTADR_A(vp[p].orig_x - 1, VS_Y + VS_H));
    for (x = 0; x < 10; ++x) vram_put(0x03);
    for (y = 0; y < VS_H; ++y) for (x = 0; x < VS_W; ++x) if (vp[p].board[y * VS_W + x]) vs_write_now(p, x, y);
  }
  for (y = 6; y <= 18; ++y) { vram_adr(NTADR_A(13, y)); for (x = 0; x < 6; ++x) vram_put(0x00); }
  vram_adr(NTADR_A(14, 7));  vram_write("1P  2P", 6);
  vram_adr(NTADR_A(14, 8));  vram_put('0' + vp[0].wins); vram_write("    ", 4); vram_put('0' + vp[1].wins);
  vram_adr(NTADR_A(14, 10)); vram_write("NEXT", 4);
  vram_adr(NTADR_A(14, 12)); vram_write("SKULLS", 6);
  vram_adr(NTADR_A(14, 13)); vram_write("08  08", 6);

  vram_buf_reset(); set_vram_update(vram_buf); ppu_on_all();
  vs_spawn_cap(0); vs_spawn_cap(1);
}

void vs_lock_cap(uint8_t p) {
  int8_t dx, dy; uint8_t i1, i2;
  vs_offset(vp[p].rot, &dx, &dy);
  i1 = vp[p].cy * VS_W + vp[p].cx; i2 = (vp[p].cy + dy) * VS_W + (vp[p].cx + dx);
  if (vp[p].rot == 0)      { vp[p].board[i1] = TYPE_PILL_L | vp[p].c1; vp[p].board[i2] = TYPE_PILL_R | vp[p].c2; }
  else if (vp[p].rot == 2) { vp[p].board[i1] = TYPE_PILL_R | vp[p].c1; vp[p].board[i2] = TYPE_PILL_L | vp[p].c2; }
  else if (vp[p].rot == 1) { vp[p].board[i1] = TYPE_PILL_B | vp[p].c1; if ((int8_t)vp[p].cy - 1 >= 0) vp[p].board[i2] = TYPE_PILL_T | vp[p].c2; }
  else                     { vp[p].board[i1] = TYPE_PILL_T | vp[p].c1; vp[p].board[i2] = TYPE_PILL_B | vp[p].c2; }
  vp[p].dirty_m[i1] = 1; if ((int8_t)vp[p].cy + dy >= 0) vp[p].dirty_m[i2] = 1;

  if (vp[p].c1 == COLOR_FLAME) {
    uint8_t m = vs_find_matches(p), k;
    if (!m) for (k = 0; k < VS_W * VS_H; ++k) vp[p].clear_m[k] = 0;
    vp[p].clear_m[i1] = 1;
    if (vp[p].cx > 0) vp[p].clear_m[i1 - 1] = 1;
    if (vp[p].cx < 7) vp[p].clear_m[i1 + 1] = 1;
    if (vp[p].cy > 0) vp[p].clear_m[i1 - 8] = 1;
    if (vp[p].cy < 15) vp[p].clear_m[i1 + 8] = 1;
    play_sfx(3); vp[p].phase = VS_CLEAR; vp[p].timer = 12;
  } else if (vs_find_matches(p)) {
    play_sfx(3); vp[p].phase = VS_CLEAR; vp[p].timer = 12;
  } else {
    play_sfx(2); vs_spawn_cap(p);
  }
}

void update_vs_screen(void) {
  uint8_t p, spr = 0, flm = (frame_cnt & 0x08) ? 0x0C : 0x0D;
  int8_t dx, dy;
  vram_buf_reset();

  for (p = 0; p < 2; ++p) {
    vp[p].pad_p = vp[p].pad_c;
    vp[p].pad_c = pad_poll(p);
    vp[p].pad_t = vp[p].pad_c & ~vp[p].pad_p;
  }

  if (vs_winner) {
    oam_clear();
    if (vp[0].pad_t & (PAD_START | PAD_A)) init_vs_screen();
    else if (vp[0].pad_t & PAD_SELECT) { vp[0].wins = vp[1].wins = 0; game_state = 0; }
    return;
  }

  if (vs_flush_dirty()) return;

  for (p = 0; p < 2; ++p) {
    if (vp[p].phase == VS_FALLING) {
      if (vp[p].pad_t & PAD_LEFT) { if (vs_can_place(p, vp[p].cx - 1, vp[p].cy, vp[p].rot)) vp[p].cx--; vp[p].das_t = 14; }
      else if (vp[p].pad_t & PAD_RIGHT) { if (vs_can_place(p, vp[p].cx + 1, vp[p].cy, vp[p].rot)) vp[p].cx++; vp[p].das_t = 14; }
      else if (vp[p].pad_c & (PAD_LEFT | PAD_RIGHT)) {
        if (vp[p].das_t > 0) vp[p].das_t--;
        else {
          if ((vp[p].pad_c & PAD_LEFT) && vs_can_place(p, vp[p].cx - 1, vp[p].cy, vp[p].rot)) vp[p].cx--;
          if ((vp[p].pad_c & PAD_RIGHT) && vs_can_place(p, vp[p].cx + 1, vp[p].cy, vp[p].rot)) vp[p].cx++;
          vp[p].das_t = 4;
        }
      }
      if (vp[p].pad_t & (PAD_A | PAD_B)) {
        uint8_t nr = (vp[p].rot + ((vp[p].pad_t & PAD_A) ? 1 : 3)) & 3;
        play_sfx(1);
        if (vs_can_place(p, vp[p].cx, vp[p].cy, nr)) vp[p].rot = nr;
        else if (vs_can_place(p, vp[p].cx - 1, vp[p].cy, nr)) { vp[p].cx--; vp[p].rot = nr; }
      }
      vp[p].drop_t++;
      if (vp[p].drop_t >= ((vp[p].pad_c & PAD_DOWN) ? 3 : speed_delays[game_speed])) {
        vp[p].drop_t = 0;
        if (vs_can_place(p, vp[p].cx, vp[p].cy + 1, vp[p].rot)) vp[p].cy++;
        else vs_lock_cap(p);
      }
    } else if (vp[p].phase == VS_CLEAR) {
      if (vp[p].timer > 0) vp[p].timer--;
      else {
        vs_exec_clear(p); vs_hud_update();
        if (vp[p].viruses == 0) {
          uint8_t k; const char *wmsg = (p == 0) ? "PLAYER 1 WINS!" : "PLAYER 2 WINS!";
          vs_winner = p + 1; vp[p].wins++; play_sfx(4);
          for (k = 0; k < 14; ++k) vram_buf_put(NTADR_A(9 + k, 3), wmsg[k]);
          return;
        }
        vp[p].phase = VS_CASCADE; vp[p].timer = 5;
      }
    } else if (vp[p].phase == VS_CASCADE) {
      if (vp[p].timer > 0) vp[p].timer--;
      else if (vs_cascade(p)) vp[p].timer = 5;
      else if (vs_find_matches(p)) {
        if (vp[p].combo < 8) vp[p].combo <<= 1;
        vs_send_garbage(p ^ 1, vp[p].combo);
        play_sfx(3); vp[p].phase = VS_CLEAR; vp[p].timer = 12;
      } else vs_spawn_cap(p);
    }
  }

  oam_clear();
  for (p = 0; p < 2; ++p) {
    uint8_t nx = (p == 0) ? 104 : 136;
    spr = oam_spr(nx, 87, (vp[p].nc1 == COLOR_FLAME) ? flm : 0x04, (vp[p].nc1 == COLOR_FLAME) ? 0 : vp[p].nc1, spr);
    spr = oam_spr(nx + 8, 87, 0x05, vp[p].nc2, spr);
    if (vp[p].phase == VS_FALLING) {
      vs_offset(vp[p].rot, &dx, &dy);
      spr = oam_spr((vp[p].orig_x + vp[p].cx) * 8, (VS_Y + vp[p].cy) * 8 - 1, (vp[p].c1 == COLOR_FLAME) ? flm : 0x08, (vp[p].c1 == COLOR_FLAME) ? 0 : vp[p].c1, spr);
      if ((int8_t)vp[p].cy + dy >= 0)
        spr = oam_spr((vp[p].orig_x + vp[p].cx + dx) * 8, (VS_Y + vp[p].cy + dy) * 8 - 1, 0x08, vp[p].c2, spr);
    }
  }
}
