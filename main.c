/*
 * Bonifex D - Homebrew NES Puzzle Game
 * Target: NES (NROM / Mapper 0) via 8bitworkshop (cc65 + neslib)
 */

//#link "chr_generic.s"

#include "config.h"
#include "title.h"
#include "board.h"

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
      if (game_state == STATE_CREDITS) init_credits_screen();
    } else if (game_state == STATE_CREDITS) {
      update_credits_screen();
      if (game_state == STATE_GAME) init_game_screen();
    } else {
      update_game_screen();
    }
  }
}
