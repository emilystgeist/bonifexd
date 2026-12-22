.export _pal_all, _ppu_off, _ppu_on_all, _ppu_wait_nmi
.export _oam_clear, _oam_spr, _pad_poll
.export _vram_adr, _vram_put, _vram_fill, _vram_write, _set_vram_update
.export _pal_bright, _bank_spr, _bank_bg
.export __STARTUP__:absolute=1
.import _main, copydata, zerobss, __RAM_START__, __RAM_SIZE__
.importzp sp

.segment "ZEROPAGE"
NMI_FLAG:   .res 1
VRAM_UPD:   .res 2
PAL_PTR:    .res 2
PAL_UPD:    .res 1
PPU_MASK_V: .res 1
PPU_CTRL_V: .res 1
PTR1:       .res 2
LEN1:       .res 2
TEMP:       .res 4

.segment "HEADER"
  .byte 'N','E','S',$1A
  .byte 2      ; 2 x 16KB = 32KB PRG ROM (NROM-256)
  .byte 1      ; 1 x 8KB = 8KB CHR ROM
  .byte $01    ; Vertical mirroring, Mapper 0
  .byte $00
  .res 8, 0

.segment "STARTUP"
reset:
  sei
  cld
  ldx #$40
  stx $4017
  ldx #$FF
  txs
  inx
  stx $2000
  stx $2001
  stx $4010
  bit $2002
@v0: bit $2002
  bpl @v0
@v1: bit $2002
  bpl @v1
@clr:
  lda #$00
  sta $000,x
  sta $100,x
  sta $300,x
  sta $400,x
  sta $500,x
  sta $600,x
  sta $700,x
  lda #$FF
  sta $200,x
  inx
  bne @clr
@v2: bit $2002
  bpl @v2
  jsr zerobss
  jsr copydata
  lda #<(__RAM_START__ + __RAM_SIZE__)
  sta sp
  lda #>(__RAM_START__ + __RAM_SIZE__)
  sta sp+1
  lda #$80
  sta PPU_CTRL_V
  sta $2000
  jmp _main

nmi:
  pha
  txa
  pha
  tya
  pha
  lda PPU_MASK_V
  beq @skip_dma
  lda #$00
  sta $2003
  lda #$02
  sta $4014
  lda PAL_UPD
  beq @no_pal
  lda #$00
  sta PAL_UPD
  bit $2002
  lda #$3F
  sta $2006
  lda #$00
  sta $2006
  ldy #$00
@plp:
  lda (PAL_PTR),y
  sta $2007
  iny
  cpy #32
  bne @plp
@no_pal:
  lda VRAM_UPD+1
  beq @no_vram
  bit $2002
  ldy #$00
@vlp:
  lda (VRAM_UPD),y
  cmp #$FF
  beq @no_vram
  and #$3F
  sta $2006
  iny
  lda (VRAM_UPD),y
  sta $2006
  iny
  lda (VRAM_UPD),y
  tax
  iny
@vrow:
  lda (VRAM_UPD),y
  sta $2007
  iny
  dex
  bne @vrow
  jmp @vlp
@no_vram:
  bit $2002
  lda #$00
  sta $2006
  sta $2006
  sta $2005
  sta $2005
  lda PPU_CTRL_V
  sta $2000
@skip_dma:
  inc NMI_FLAG
  pla
  tay
  pla
  tax
  pla
irq:
  rti

_pal_all:
  sta PAL_PTR
  stx PAL_PTR+1
  lda PPU_MASK_V
  bne @defer
  bit $2002
  lda #$3F
  sta $2006
  lda #$00
  sta $2006
  ldy #$00
@lp:
  lda (PAL_PTR),y
  sta $2007
  iny
  cpy #32
  bne @lp
  rts
@defer:
  lda #$01
  sta PAL_UPD
  rts

_ppu_off:
  lda #$00
  sta PPU_MASK_V
  sta $2001
  rts

_ppu_on_all:
  lda #$1E
  sta PPU_MASK_V
  sta $2001
  rts

_ppu_wait_nmi:
  lda NMI_FLAG
@w: cmp NMI_FLAG
  beq @w
  rts

_oam_clear:
  ldx #$00
  lda #$FF
@lp: sta $200,x
  inx
  bne @lp
  rts

_oam_spr:
  tax
  ldy #0
  lda (sp),y
  sta $200+2,x
  iny
  lda (sp),y
  sta $200+1,x
  iny
  lda (sp),y
  sta $200+0,x
  iny
  lda (sp),y
  sta $200+3,x
  lda sp
  clc
  adc #4
  sta sp
  bcc @ok
  inc sp+1
@ok: txa
  clc
  adc #4
  rts

_pad_poll:
  tax
  lda #$01
  sta $4016
  lda #$00
  sta $4016
  ldy #8
@lp: lda $4016,x
  lsr a
  rol TEMP
  dey
  bne @lp
  lda TEMP
  rts

_vram_adr:
  bit $2002
  stx $2006
  sta $2006
  rts

_vram_put:
  sta $2007
  rts

_vram_fill:
  sta LEN1
  stx LEN1+1
  ldy #0
  lda (sp),y
  inc sp
  bne @go
  inc sp+1
@go: ldx LEN1+1
  beq @rem
@blk: ldy #0
@b1: sta $2007
  dey
  bne @b1
  dex
  bne @blk
@rem: ldy LEN1
  beq @done
@r1: sta $2007
  dey
  bne @r1
@done: rts

_vram_write:
  sta LEN1
  stx LEN1+1
  ldy #0
  lda (sp),y
  sta PTR1
  iny
  lda (sp),y
  sta PTR1+1
  lda sp
  clc
  adc #2
  sta sp
  bcc @go
  inc sp+1
@go: ldy #0
@lp: lda LEN1
  ora LEN1+1
  beq @done
  lda (PTR1),y
  sta $2007
  inc PTR1
  bne @d
  inc PTR1+1
@d: lda LEN1
  bne @d2
  dec LEN1+1
@d2: dec LEN1
  jmp @lp
@done: rts

_set_vram_update:
  sta VRAM_UPD
  stx VRAM_UPD+1
  rts

_pal_bright:
  rts

_bank_spr:
  lda #$00
  sta TEMP
  lda PPU_CTRL_V
  and #$F7
  ora TEMP
  sta PPU_CTRL_V
  sta $2000
  rts

_bank_bg:
  and #$01
  asl a
  asl a
  asl a
  asl a
  sta TEMP
  lda PPU_CTRL_V
  and #$EF
  ora TEMP
  sta PPU_CTRL_V
  sta $2000
  rts

.segment "VECTORS"
  .word nmi, reset, irq

.segment "CHARS"
  .incbin "tiles.chr"
