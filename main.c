/*
 * Bonifex D - Homebrew NES Puzzle Game
 * Target: NES (NROM / Mapper 0) via 8bitworkshop (cc65 + neslib)
 */

#include "neslib.h"
#include <stdint.h>
#include <stdlib.h>

// Link default 8bitworkshop NES CHR tileset (contains ASCII + basic shapes)
//#resource "nesbanked.chr"
#define NES_CHR_FILE "nesbanked.chr"

// Board dimensions (Standard Dr. Mario bottle: 8 wide x 16 tall)
#define BOARD_W 8
#define BOARD_H 16
#define BOARD_ORIGIN_X 12  // Nametable tile X offset (centered on 32-tile screen)
#define BOARD_ORIGIN_Y 7   // Nametable tile Y offset

// Cell encoding: bits 0-1 = color (1=Red, 2=Yellow, 3=Blue), bits 2-4 = type
#define CELL_EMPTY   0x00
#define TYPE_VIRUS   0x04
#define TYPE_PILL_L  0x08
#define TYPE_PILL_R  0x0C
#define TYPE_PILL_T  0x10
#define TYPE_PILL_B  0x14
#define TYPE_SINGLE  0x18

#define COLOR_MASK   0x03
#define TYPE_MASK    0x1C

// Tile IDs from default nesbanked.chr (update once custom tiles are drawn)
#define TILE_EMPTY   0x00
#define TILE_WALL    0x01
#define TILE_VIRUS   0x02
#define TILE_PILL    0x04

// Game state
uint8_t board[BOARD_W * BOARD_H];

// Active falling capsule
struct Capsule {
  uint8_t x;        // Grid X (0..7) of pivot half
  uint8_t y;        // Grid Y (0..15) of pivot half
  uint8_t color1;   // Pivot color (1..3)
  uint8_t color2;   // Secondary color (1..3)
  uint8_t rot;      // 0=Horiz (2 right), 1=Vert (2 up), 2=Horiz (2 left), 3=Vert (2 down)
  uint8_t drop_timer;
} cap;

uint8_t pad_curr, pad_prev, pad_trig;

// Palette: 1 universal BG + 3 color sets for Red, Yellow, Blue
const uint8_t palette[32] = {
  // Background palettes
  0x0F, 0x00, 0x10, 0x30,  // Palette 0: Black, Dark Gray, Light Gray, White (UI/Walls)
  0x0F, 0x06, 0x16, 0x26,  // Palette 1: Red shades
  0x0F, 0x08, 0x18, 0x28,  // Palette 2: Yellow/Gold shades
  0x0F, 0x02, 0x12, 0x22,  // Palette 3: Blue shades
  // Sprite palettes (mirror BG colors 1-3 for falling capsules)
  0x0F, 0x00, 0x10, 0x30,
  0x0F, 0x06, 0x16, 0x26,
  0x0F, 0x08, 0x18, 0x28,
  0x0F, 0x02, 0x12, 0x22
};

// Helper: get secondary half offset from rotation state
void get_second_offset(uint8_t rot, int8_t *dx, int8_t *dy) {
  if (rot == 0)      { *dx = 1;  *dy = 0;  }
  else if (rot == 1) { *dx = 0;  *dy = -1; }
  else if (rot == 2) { *dx = -1; *dy = 0;  }
  else               { *dx = 0;  *dy = 1;  }
}

// Check if a single grid coordinate is valid and unoccupied
uint8_t is_cell_free(int8_t gx, int8_t gy) {
  if (gx < 0 || gx >= BOARD_W || gy >= BOARD_H) return 0;
  if (gy < 0) return 1; // Allow rotation above top row during spawn
  return board[gy * BOARD_W + gx] == CELL_EMPTY;
}

// Check if the full capsule fits at (nx, ny) with rotation nrot
uint8_t can_place_capsule(int8_t nx, int8_t ny, uint8_t nrot) {
  int8_t dx, dy;
  get_second_offset(nrot, &dx, &dy);
  return is_cell_free(nx, ny) && is_cell_free(nx + dx, ny + dy);
}

// Spawn a new capsule at the top-center of the bottle
void spawn_capsule(void) {
  cap.x = 3;
  cap.y = 0;
  cap.rot = 0;
  cap.color1 = (rand8() % 3) + 1;
  cap.color2 = (rand8() % 3) + 1;
  cap.drop_timer = 0;
}

// Draw static bottle border & title while PPU rendering is off
void draw_static_screen(void) {
  uint8_t x, y;
  vram_adr(NTADR_A(11, 3));
  vram_write("BONIFEX D", 9);

  // Left and right bottle walls
  for (y = 0; y < BOARD_H; ++y) {
    vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
    vram_adr(NTADR_A(BOARD_ORIGIN_X + BOARD_W, BOARD_ORIGIN_Y + y));
    vram_put(TILE_WALL);
  }
  // Bottle floor
  vram_adr(NTADR_A(BOARD_ORIGIN_X - 1, BOARD_ORIGIN_Y + BOARD_H));
  for (x = 0; x < BOARD_W + 2; ++x) {
    vram_put(TILE_WALL);
  }
}

// Render falling capsule using 2 hardware OAM sprites
// Render falling capsule using 2 hardware OAM sprites
void draw_active_capsule(void) {
  int8_t dx, dy;
  uint8_t sx1, sy1, sx2, sy2;
  uint8_t sprid = 0; // OAM buffer offset in bytes (4 bytes per sprite)
  get_second_offset(cap.rot, &dx, &dy);

  oam_clear();
  sx1 = (BOARD_ORIGIN_X + cap.x) * 8;
  sy1 = (BOARD_ORIGIN_Y + cap.y) * 8 - 1; // NES sprites render 1 scanline lower
  sprid = oam_spr(sx1, sy1, TILE_PILL, cap.color1, sprid);

  if ((int8_t)cap.y + dy >= 0) {
    sx2 = (BOARD_ORIGIN_X + cap.x + dx) * 8;
    sy2 = (BOARD_ORIGIN_Y + cap.y + dy) * 8 - 1;
    sprid = oam_spr(sx2, sy2, TILE_PILL, cap.color2, sprid);
  }
}


// Lock capsule into RAM board array and spawn next
void lock_capsule(void) {
  int8_t dx, dy;
  get_second_offset(cap.rot, &dx, &dy);

  board[cap.y * BOARD_W + cap.x] = TYPE_SINGLE | cap.color1;
  if ((int8_t)cap.y + dy >= 0) {
    board[(cap.y + dy) * BOARD_W + (cap.x + dx)] = TYPE_SINGLE | cap.color2;
  }

  // TODO: Queue VRAM nametable update for locked tiles & run Match-4 scan
  spawn_capsule();
}

void main(void) {
  uint8_t i;
  for (i = 0; i < BOARD_W * BOARD_H; ++i) board[i] = CELL_EMPTY;

  ppu_off();
  pal_all(palette);
  draw_static_screen();
  ppu_on_all();

  spawn_capsule();

  while (1) {
    ppu_wait_nmi(); // Sync to 60Hz VBlank

    pad_prev = pad_curr;
    pad_curr = pad_poll(0);
    pad_trig = pad_curr & ~pad_prev; // Newly pressed buttons this frame

    // Horizontal movement
    if ((pad_trig & PAD_LEFT) && can_place_capsule(cap.x - 1, cap.y, cap.rot)) {
      cap.x--;
    }
    if ((pad_trig & PAD_RIGHT) && can_place_capsule(cap.x + 1, cap.y, cap.rot)) {
      cap.x++;
    }

    // Rotation (A = clockwise, B = counter-clockwise)
    if (pad_trig & PAD_A) {
      uint8_t next_rot = (cap.rot + 1) & 3;
      if (can_place_capsule(cap.x, cap.y, next_rot)) {
        cap.rot = next_rot;
      } else if (can_place_capsule(cap.x - 1, cap.y, next_rot)) {
        // Basic wall kick left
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

    // Gravity & soft drop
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
}
