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
  1012, // 2: Eb2 (bass)
  901,  // 3: F2  (bass)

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
uint8_t mus_timer, mus_env, cur_song;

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
}// === SONG 1: EDGE OF SANITY - BLACK TEARS (8-BIT ARRANGEMENT) ===
const uint8_t toccata_seq[] = {
  // Iconic twin-guitar harmonized intro & main lead riff (Gm - Eb - F - Dm)
  23,1,9, 19,1,9, 21,1,9, 23,1,9, 24,2,9, 23,2,9, 21,2,9, 19,2,9,
  18,3,9, 19,3,9, 21,3,9, 19,3,9, 18,5,9, 16,5,9, 15,5,9, 16,5,9,
  23,1,9, 19,1,9, 21,1,9, 23,1,9, 24,2,9, 23,2,9, 25,2,9, 24,2,9,
  23,3,9, 21,3,9, 19,3,9, 18,3,9, 16,1,18, 12,1,18,
  // Second pass with upper harmony variation
  27,1,9, 24,1,9, 23,1,9, 24,1,9, 25,2,9, 24,2,9, 23,2,9, 21,2,9,
  23,3,9, 21,3,9, 19,3,9, 18,3,9, 19,5,9, 18,5,9, 15,5,9, 16,5,9,
  // Anthemic Chorus ("Black tears...")
  19,1,18, 23,1,18, 25,2,18, 24,2,18, 23,3,18, 21,3,18, 23,1,36,
  27,1,18, 25,1,18, 24,2,18, 23,2,18, 21,3,18, 19,3,18, 18,5,18, 16,1,36,
  // Pre-verse chug breakdown back into main riff
  16,1,9, 16,1,9, 19,1,9, 18,1,9, 16,2,9, 16,2,9, 21,2,9, 19,2,9,
  18,3,9, 18,3,9, 19,3,9, 18,3,9, 15,5,18, 16,1,18
};

// === SONG 2: THE CURE - ONE HUNDRED YEARS (8-BIT ARRANGEMENT) ===
const uint8_t mountain_seq[] = {
  // Relentless mechanical Triangle bass intro (4 bars of hypnotic G2 pulse)
  0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7,
  0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7, 0,1,7,
  // Jagged brooding post-punk guitar riff over unchanging G2 -> Eb2 -> F2 drone
  12,1,7, 16,1,7, 19,1,14, 18,1,7, 16,1,7, 15,1,7, 16,1,14,
  12,2,7, 16,2,7, 19,2,14, 18,2,7, 16,2,7, 15,2,7, 16,2,14,
  12,3,7, 16,3,7, 19,3,14, 21,3,7, 19,3,7, 18,3,7, 16,3,14,
  15,5,7, 16,5,7, 18,5,14, 16,5,7, 15,5,7, 12,5,21,
  // Piercing high-register synth/guitar wail ("It doesn't matter if we all die...")
  23,1,14, 24,1,14, 23,1,14, 19,1,14,
  21,2,14, 23,2,14, 21,2,14, 18,2,14,
  23,3,14, 25,3,14, 24,3,14, 23,3,14,
  21,5,14, 19,5,14, 18,5,14, 16,1,28,
  // Claustrophobic downward guitar cadence back into the mechanical loop
  19,1,7, 18,1,7, 16,1,7, 15,1,7, 16,1,7, 12,1,7, 8,1,14,
  19,2,7, 18,2,7, 16,2,7, 15,2,7, 16,2,7, 12,2,7, 8,1,28
};



const uint8_t *cur_seq = danse_seq;
uint16_t cur_len = sizeof(danse_seq);
uint16_t cur_loop = 12;
uint16_t mus_pos;
uint8_t mus_timer, mus_env, cur_song;

void select_song(uint8_t id) {
  cur_song = id % 3;
  if (cur_song == 1) {
    cur_seq = toccata_seq;
    cur_len = sizeof(toccata_seq);
    cur_loop = 0;
  } else if (cur_song == 2) {
    cur_seq = mountain_seq;
    cur_len = sizeof(mountain_seq);
    cur_loop = 0;
  } else {
    cur_seq = danse_seq;
    cur_len = sizeof(danse_seq);
    cur_loop = 12;
  }
  mus_pos = 0;
  mus_timer = 1;
  mus_env = 0;
}

uint8_t get_song(void) {
  return cur_song;
}

void init_music(void) {
  APU_STATUS = 0x0F;
  select_song(0);
}

void update_music(void) {
  uint8_t lead, bass;
  uint16_t p;
  if (--mus_timer == 0) {
    lead = cur_seq[mus_pos];
    bass = cur_seq[mus_pos + 1];
    mus_timer = cur_seq[mus_pos + 2];
    mus_pos += 3;
    if (mus_pos >= cur_len) mus_pos = cur_loop;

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
