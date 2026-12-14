/*
 * Bonifex D - Homebrew NES Puzzle Game
 * Target: NES (NROM / Mapper 0) via 8bitworkshop (cc65 + neslib)
 */

#include "neslib.h"
#include <stdint.h>
#include <stdlib.h>

//#link "chr_generic.s"

// Game states
#define STATE_TITLE   0
#define STATE_CREDITS 1
#define STATE_GAME    2

// Board dimensions (Standard Dr. Mario bottle: 8 wide x 16 tall)
#define BOARD_W 8
#define BOARD_H 16
#define BOARD_ORIGIN_X 12
#define BOARD_ORIGIN_Y 7

// Cell encoding: bits 0-1 = color (1=Red, 2=Yellow, 3=Blue), bits 2-4 = type
#define CELL_EMPTY   0x00
#define TYPE_VIRUS   0x04
#define TYPE_SINGLE  0x18

// ASCII tile IDs from chr_generic.s (replace with custom CHR tiles later)
#define TILE_EMPTY   0x00
#define TILE_BRICK_A 0x23  // '#'
#define TILE_BRICK_B 0x3D  // '='
#define TILE_WALL    0x23  // '#'
#define TILE_PILL    0x4F  // 'O'
#define TILE_CANDLE  0x49  // 'I' (candle body)
#define TILE_FLAME_A 0x2A  // '*' (flame frame 1)
#define TILE_FLAME_B 0x5E  // '^' (flame frame 2)

// Game state variables
uint8_t game_state;
uint8_t frame_cnt;
uint8_t state_timer;
uint8_t board[BOARD_W * BOARD_H];
uint8_t attr_shadow[64];
uint8_t vram_buf[32];
uint8_t vram_idx;

// VRAM update buffer for flashing "PRESS START" text during VBlank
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

void queue_cell_vram(uint8_t gx, uint8_t gy) {
  uint8_t cell = board[gy * BOARD_W + gx];
  uint8_t ntx = BOARD_ORIGIN_X + gx;
  uint8_t nty = BOARD_ORIGIN_Y + gy;
  uint8_t attr_i = ((nty >> 2) << 3) + (ntx >> 2);
  uint8_t shift  = ((nty & 2) << 1) + (ntx & 2);
  uint8_t tile   = (cell == CELL_EMPTY) ? TILE_EMPTY : TILE_PILL;

  attr_shadow[attr_i] = (attr_shadow[attr_i] & ~(0x03 << shift)) | ((cell & 0x03) << shift);
  vram_buf_put(NTADR_A(ntx, nty), tile);
  vram_buf_put(0x23C0 + attr_i, attr_shadow[attr_i]);
}

// 32-step sine table (radius ~48 pixels, signed offsets) for orbiting candles
const int8_t sin_tbl[32] = {
   0,  9, 18, 27, 34, 40, 44, 47,
  48, 47, 44, 40, 34, 27, 18,  9,
   0, -9,-18,-27,-34,-40,-44,-47,
 -48,-47,-44,-40,-34,-27,-18, -9
};

// Active falling capsule
struct Capsule {
  uint8_t x;
  uint8_t y;
  uint8_t color1;
  uint8_t color2;
  uint8_t rot;
  uint8_t drop_timer;
} cap;

uint8_t pad_curr, pad_prev, pad_trig;

// Palette: Dark gothic brick BG + Red, Yellow, and Blue flame accents
const uint8_t palette[32] = {
  // Background palettes
  0x0F, 0x00, 0x10, 0x30,  // Palette 0: Black, Dark Gray, Light Gray, White (Bricks & Text)
  0x0F, 0x06, 0x16, 0x26,  // Palette 1: Red
  0x0F, 0x08, 0x18, 0x28,  // Palette 2: Yellow/Gold
  0x0F, 0x02, 0x12, 0x22,  // Palette 3: Blue
  // Sprite palettes
  0x0F, 0x00, 0x10, 0x30,  // Sprite Pal 0: White/Gray (Candle wax)
  0x0F, 0x06, 0x16, 0x26,  // Sprite Pal 1: Red pill
  0x0F, 0x08, 0x18, 0x28,  // Sprite Pal 2: Yellow pill
  0x0F, 0x01, 0x11, 0x31   // Sprite Pal 3: Deep Blue -> Cyan-Blue (Blue candle flame!)
};

// ============================================================================
// TITLE SCREEN LOGIC
// ============================================================================

void init_title_screen(void) {
  uint8_t x, y;
  ppu_off();
  oam_clear();

  // Fill 32x30 nametable with staggered dark brick pattern
  for (y = 0; y < 30; ++y) {
    vram_adr(NTADR_A(0, y));
    for (x = 0; x < 32; ++x) {
      if ((x + y) & 1) {
        vram_put(TILE_BRICK_A);
      } else {
        vram_put(TILE_BRICK_B);
      }
    }
  }

  // Clear a dark banner box in the center for the title logo
  for (y = 9; y <= 13; ++y) {
    vram_adr(NTADR_A(8, y));
    for (x = 0; x < 16; ++x) {
      vram_put(TILE_EMPTY);
    }
  }

  vram_adr(NTADR_A(11, 11));
  vram_write("BONIFEX D", 9);

  // Set up horizontal VRAM update packet for "PRESS START" at (10, 18)
  vram_buf[0] = MSB(NTADR_A(10, 18)) | NT_UPD_HORZ;
  vram_buf[1] = LSB(NTADR_A(10, 18));
  vram_buf[2] = 11; // Length of "PRESS START"
  vram_buf[14] = NT_UPD_EOF;
  set_vram_update(vram_buf);

  game_state = STATE_TITLE;
  ppu_on_all();
}

void update_title_screen(void) {
  uint8_t i, idx_x, idx_y, sprid;
  uint8_t cx, cy, flame_tile;
  const char *msg = (frame_cnt & 0x20) ? "PRESS START" : "           ";

  // Queue flashing text into VRAM buffer
  for (i = 0; i < 11; ++i) {
    vram_buf[3 + i] = msg[i];
  }

  // Render 4 candles gently orbiting around screen center (124, 112)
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

  // Advance to Credits screen when Start button is pressed
  if (pad_trig & PAD_START) {
    set_vram_update(NULL);
    srand(frame_cnt);
    game_state = STATE_CREDITS;
  }
}

// ============================================================================
// CREDITS SCREEN LOGIC
// ============================================================================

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
  vram_write("(folgers voice)", 16);

  vram_adr(NTADR_A(2, 13));
  vram_write("YOU'RE MY PRESENT THIS YEAR", 28);

  state_timer = 720; // Auto-advance after 12 seconds (180 frames at 60Hz)
  game_state = STATE_CREDITS;
  ppu_on_all();
}

void update_credits_screen(void) {
  if (state_timer > 0) {
    state_timer--;
  }

  // Advance to gameplay when timer runs out or Start/A is pressed
  if (state_timer == 0 || (pad_trig & (PAD_START | PAD_A))) {
    game_state = STATE_GAME;
  }
}

// ============================================================================
// PUZZLE GAMEPLAY LOGIC
// ============================================================================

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
}

void init_game_screen(void) {
  uint8_t x, y;
  uint16_t i;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) board[i] = CELL_EMPTY;

  ppu_off();
  oam_clear();

  // Clear entire nametable to black
  vram_adr(NTADR_A(0, 0));
  vram_fill(TILE_EMPTY, 960);

  for (y = 0; y < BOARD_H; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
    vram_adr(NTADR_A(BOARD_ORIGIN_X + BOARD_W, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
  }
  vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + BOARD_H));
  for (x = 0; x < BOARD_W + 2; ++x) {
    vram_put(TILE_WALL);
  }
  //
  for (i = 0; i < 64; ++i) attr_shadow[i] = 0x00;
  vram_buf_reset();
  set_vram_update(vram_buf);
  //
  ppu_on_all();
  spawn_capsule();
}

void draw_active_capsule(void) {
  int8_t dx, dy;
  uint8_t sx1, sy1, sx2, sy2;
  uint8_t sprid = 0;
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

  board[cap.y * BOARD_W + cap.x] = TYPE_SINGLE | cap.color1;
  if ((int8_t)cap.y + dy >= 0) {
    board[(cap.y + dy) * BOARD_W + (cap.x + dx)] = TYPE_SINGLE | cap.color2;
  }
    queue_cell_vram(cap.x, cap.y);
  if ((int8_t)cap.y + dy >= 0) {
    queue_cell_vram(cap.x + dx, cap.y + dy);
  }
  spawn_capsule();
}

void update_game_screen(void) {
  vram_buf_reset();
  if ((pad_trig & PAD_LEFT) && can_place_capsule(cap.x - 1, cap.y, cap.rot)) {
    cap.x--;
  }
  if ((pad_trig & PAD_RIGHT) && can_place_capsule(cap.x + 1, cap.y, cap.rot)) {
    cap.x++;
  }

  if (pad_trig & PAD_A) {
    uint8_t next_rot = (cap.rot + 1) & 3;
    if (can_place_capsule(cap.x, cap.y, next_rot)) {
      cap.rot = next_rot;
    } else if (can_place_capsule(cap.x - 1, cap.y, next_rot)) {
      cap.x--;
      cap.rot = next_rot;
    }
  }
  if (pad_trig & PAD_B) {
    uint8_t next_rot = (cap.rot + 3) & 3;
    if (can_place_capsule(cap.x, cap.y, next_rot)) {
      cap.rot = next_rot;
    } else if (can_place_capsule(cap.x - 1, cap.y, next_rot)) {
      cap.x--;
      cap.rot = next_rot;
    }
  }

  cap.drop_timer++;
  if (cap.drop_timer >= ((pad_curr & PAD_DOWN) ? 3 : 30)) {
    cap.drop_timer = 0;
    if (can_place_capsule(cap.x, cap.y + 1, cap.rot)) {
      cap.y++;
    } else {
      lock_capsule();
    }
  }

  draw_active_capsule();
}

// ============================================================================
// MAIN ENTRY POINT
// ============================================================================

void main(void) {
  pal_all(palette);
  pal_bright(4);

  init_title_screen();

  while (1) {
    ppu_wait_nmi();
    frame_cnt++;

    pad_prev = pad_curr;
    pad_curr = pad_poll(0);
    pad_trig = pad_curr & ~pad_prev;

    if (game_state == STATE_TITLE) {
      update_title_screen();
      if (game_state == STATE_CREDITS) {
        init_credits_screen();
      }
    } else if (game_state == STATE_CREDITS) {
      update_credits_screen();
      if (game_state == STATE_GAME) {
        init_game_screen();
      }
    } else {
      update_game_screen();
    }
  }
}
