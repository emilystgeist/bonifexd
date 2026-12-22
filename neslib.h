#ifndef _NESLIB_H_
#define _NESLIB_H_
#include <stdint.h>

#define PAD_A      0x80
#define PAD_B      0x40
#define PAD_SELECT 0x20
#define PAD_START  0x10
#define PAD_UP     0x08
#define PAD_DOWN   0x04
#define PAD_LEFT   0x02
#define PAD_RIGHT  0x01

#define NTADR_A(x,y) (0x2000 | (((y) & 0x1F) << 5) | ((x) & 0x1F))
#define MSB(x)       (((x) >> 8) & 0xFF)
#define LSB(x)       ((x) & 0xFF)
#define NT_UPD_HORZ  0x40
#define NT_UPD_EOF   0xFF

void __fastcall__ pal_all(const void *data);
void __fastcall__ ppu_off(void);
void __fastcall__ ppu_on_all(void);
void __fastcall__ ppu_wait_nmi(void);
void __fastcall__ oam_clear(void);
uint8_t __fastcall__ oam_spr(uint8_t x, uint8_t y, uint8_t chrnum, uint8_t attr, uint8_t sprid);
uint8_t __fastcall__ pad_poll(uint8_t pad);
void __fastcall__ vram_adr(uint16_t adr);
void __fastcall__ vram_put(uint8_t n);
void __fastcall__ vram_fill(uint8_t n, uint16_t len);
void __fastcall__ vram_write(const void *src, uint16_t size);
void __fastcall__ set_vram_update(const void *buf);
#endif
#ifndef NULL
#define NULL ((void*)0)
#endif
void __fastcall__ pal_bright(uint8_t bright);
void __fastcall__ bank_spr(uint8_t n);
void __fastcall__ bank_bg(uint8_t n);
