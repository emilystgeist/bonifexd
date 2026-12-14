
#ifndef TITLE_H
#define TITLE_H

#include "config.h"

const int8_t sin_tbl[32] = {
   0,  9, 18, 27, 34, 40, 44, 47,
  48, 47, 44, 40, 34, 27, 18,  9,
   0, -9,-18,-27,-34,-40,-44,-47,
 -48,-47,-44,-40,-34,-27,-18, -9
};

void init_title_screen(void) {
  uint8_t x, y;
  ppu_off();
  oam_clear();

  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) {
      vram_put(((x + y) & 1) ? TILE_BRICK_A : TILE_BRICK_B);
    }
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
    game_state = STATE_CREDITS;
  }
}

void init_credits_screen(void) {
  ppu_off();
  oam_clear();

  vram_adr(NTADR_A(0, 0));
  vram_fill(TILE_EMPTY, 960);

  vram_adr(NTADR_A(11, 10));
  vram_write("BONIFEX D", 9);
  vram_adr(NTADR_A(9, 13));
  vram_write("CREATED BY", 10);
  vram_adr(NTADR_A(10, 15));
  vram_write("EMILY 2026", 10);

  state_timer = 180;
  game_state = STATE_CREDITS;
  ppu_on_all();
}

void update_credits_screen(void) {
  if (state_timer > 0) state_timer--;
  if (state_timer == 0 || (pad_trig & (PAD_START | PAD_A))) {
    game_state = STATE_GAME;
  }
}

#endif
