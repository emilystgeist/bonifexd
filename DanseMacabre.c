#include <stdint.h>

#define APU_PL1_VOL  (*(volatile uint8_t*)0x4000)
#define APU_PL1_LO   (*(volatile uint8_t*)0x4002)
#define APU_PL1_HI   (*(volatile uint8_t*)0x4003)
#define APU_TRI_CTRL (*(volatile uint8_t*)0x4008)
#define APU_TRI_LO   (*(volatile uint8_t*)0x400A)
#define APU_TRI_HI   (*(volatile uint8_t*)0x400B)
#define APU_STATUS   (*(volatile uint8_t*)0x4015)

// Full 2-octave NTSC timer lookup table for Saint-Saens Op. 40
const uint16_t note_tbl[] = {
  0,    // 0: Rest
  851,  // 1: G2  (bass)
  758,  // 2: A2  (bass)
  715,  // 3: Bb2 (bass)
  637,  // 4: C3  (bass)
  568,  // 5: D3  (bass)
  536,  // 6: Eb3 (bass)
  477,  // 7: F3  (bass)
  426,  // 8: G3
  379,  // 9: A3
  358,  // 10: Bb3
  319,  // 11: C4
  284,  // 12: D4
  268,  // 13: Eb4
  238,  // 14: F4
  225,  // 15: F#4
  213,  // 16: G4
  201,  // 17: Ab4
  190,  // 18: A4
  179,  // 19: Bb4
  169,  // 20: B4
  160,  // 21: C5
  151,  // 22: C#5
  142,  // 23: D5
  134,  // 24: Eb5
  119,  // 25: F5
  112,  // 26: F#5
  106,  // 27: G5
  95    // 28: A5 (Rooster crow peak)
};

// [lead_note, bass_note, duration_frames]
const uint8_t danse_seq[] = {
  // === 1. MIDNIGHT BELLS & SCORDATURA TRITONE INTRO ===
  23,0,22, 23,0,22, 23,0,22, 23,0,22,
  12,1,14, 18,5,14, 12,5,14, 12,1,14, 13,6,14, 12,6,14,
  12,1,14, 18,5,14, 12,5,14, 12,1,14, 13,6,28,

  // === 2. THEME A: G-MINOR WALTZ ===
  16,1,14, 19,5,14, 23,5,14, 21,1,14, 19,5,14, 18,5,14,
  16,1,14, 15,5,14, 16,5,14, 18,1,28,  9,5,14,
  16,1,14, 19,5,14, 23,5,14, 24,6,14, 23,6,14, 21,6,14,
  19,1,14, 18,5,14, 15,5,14, 16,1,42,
  // Theme A Answer (up to F5 / Eb5)
  19,3,14, 23,7,14, 25,7,14, 24,6,14, 23,6,14, 21,6,14,
  19,4,14, 18,7,14, 19,7,14, 21,5,28, 12,5,14,
  16,1,14, 19,5,14, 23,5,14, 24,6,14, 23,6,14, 21,6,14,
  19,1,14, 18,5,14, 15,5,14, 16,1,42,

  // === 3. THEME B: RATTLING SKELETON XYLOPHONE ===
  23,1,7, 19,0,7, 16,5,7, 12,0,7, 16,5,7, 19,0,7,
  23,1,7, 24,0,7, 23,5,7, 19,0,7, 18,5,7, 15,0,7,
  16,1,7, 19,0,7, 23,5,7, 27,0,14, 26,5,7, 27,0,7,
  23,1,14, 19,5,14, 16,5,28,
  27,1,7, 24,0,7, 23,5,7, 19,0,7, 23,5,7, 24,0,7,
  27,1,7, 26,0,7, 27,5,7, 23,0,7, 19,5,7, 18,0,7,
  19,1,7, 18,0,7, 16,5,7, 15,0,7, 18,5,7, 15,0,7,
  16,1,42,
  // === 4. DEVELOPMENT & FUGATO CLIMB ===
  16,1,14, 17,1,14, 18,2,14, 19,3,14, 20,4,14, 21,5,14,
  22,5,14, 23,6,14, 24,6,14, 23,5,28, 18,5,14,
  23,1,7, 21,0,7, 19,5,7, 18,0,7, 16,5,7, 15,0,7,
  16,1,7, 18,0,7, 19,5,7, 21,0,7, 23,5,7, 24,0,7,
  25,3,14, 24,7,14, 23,7,14, 21,4,14, 19,7,14, 18,7,14,
  16,1,14, 15,5,14, 12,5,14, 16,1,42,

  // === 5. LYRICAL TRIO CONTRAST (Bb MAJOR / G MINOR) ===
  19,3,28, 23,7,14, 25,3,28, 24,6,14,
  23,3,28, 21,7,14, 19,3,42,
  21,4,28, 24,7,14, 27,1,28, 25,7,14,
  24,6,28, 23,5,14, 21,5,42,

  // === 6. FRANTIC WALTZ REPRISE & CODA ===
  16,1,10, 19,5,10, 23,5,10, 21,1,10, 19,5,10, 18,5,10,
  16,1,10, 15,5,10, 16,5,10, 18,1,20, 9,5,10,
  16,1,10, 19,5,10, 23,5,10, 27,1,10, 26,5,10, 27,5,10,
  23,1,10, 19,5,10, 16,5,10, 12,1,30,

  // === 7. DAWN: OBOE ROOSTER CROW & FADING CADENCE ===
  0,0,28,
  18,0,12, 23,0,12, 26,0,12, 28,0,36, 26,0,12, 23,0,24,
  0,0,14,
  16,1,28, 12,5,28, 10,1,28, 8,5,42, 0,0,28
};

uint16_t mus_pos;
uint8_t mus_timer, mus_env;

void init_music(void) {
  APU_STATUS = 0x0F; // Enable Pulse 1, Pulse 2, Triangle, Noise
  mus_pos = 0;
  mus_timer = 1;
  mus_env = 0;
}

void update_music(void) {
  uint8_t lead, bass;
  uint16_t p;
  if (--mus_timer == 0) {
    lead = danse_seq[mus_pos];
    bass = danse_seq[mus_pos + 1];
    mus_timer = danse_seq[mus_pos + 2];
    mus_pos += 3;
    if (mus_pos >= sizeof(danse_seq)) mus_pos = 12; // Loop after opening midnight chimes

    if (lead) {
      p = note_tbl[lead];
      APU_PL1_LO = p & 0xFF;
      APU_PL1_HI = (p >> 8) | 0x08;
      mus_env = 12;
    } else {
      mus_env = 0;
    }

    if (bass) {
      p = note_tbl[bass];
      APU_TRI_CTRL = 0xFF;
      APU_TRI_LO = p & 0xFF;
      APU_TRI_HI = (p >> 8) | 0x08;
    } else {
      APU_TRI_CTRL = 0x00;
    }
  }
  if (mus_env > 0) mus_env--;
  APU_PL1_VOL = 0x70 | mus_env;
}
