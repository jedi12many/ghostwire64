; The stock machine's fight: the start, the interrupt and the drawing.
;
; Memory:
;   $0801  this and what it reads       $2000  the place they fight in: a page
;   $2E00  the rest of the program             to a row, 208 of bits, 26 of ink
;   $BE00  cc65's stack
;   $C000  colours of the screen        $C400  flashes, four sprites
;   $C500  poses, four sprites a page   $E000  the bitmap
; The cartridge lies over $8000 to $9FFF, 8K at a time, but only while this
; reads it: ROM_ON puts BASIC over $A000 as well. The KERNAL stays on, as the
; cartridge needs it to: what is written to the bitmap goes to the memory under
; it, and so nothing here reads the bitmap.

        .setcpu "6502"
        .macpack longbranch
        .export __STARTUP__ : absolute = 1
        .import _main, _sid_audio_tick, _sid_regs, __BSS_RUN__, __BSS_SIZE__
        .import __STACK_TOP__, im_bank, im_hi, im_lo, _font
        .importzp c_sp, ptr1
        .export _ticks, _held, _tapped, _is_pal
        .export _rom_to, _rom_page, _rom_get
        .export _at_row, _at_col, _at_ink, _wipe, _put_text, _put_bits
        .export _place_show, _stamps := stamps
        .export _b_im, _b_ink, _b_col, _b_row, _stamp_now, _blit, _sweep
        .export _unhold, _t_row, _t_col, _t_lit, _tint
        .export _bar, _bar_n, _bar_w, _bar_was, _bar_ink, _cell_ink
        .export _f_y, _f_ink, _f_ptr, _f_rear, _f_few, _f_x, _f_at, _figure
        .export _sh_xy, _sh_ptr, _sh_ink, _sh_on, _sh_multi, _sh_roll
        .export _sh_behind, _sh_ready

ZP_KEEP = 26                    ; what cc65 keeps on the zero page
IRQ_STACK = $03FC
RASTER = 212                    ; under both of them
MATRIX = $C000
BITMAP = $E000
PLACE = $2000
ROM_ON = $37
ROM_OFF = $36
PANE_COL = 7
PLACE_ROW = 5
ROWS = 14
COLS = 26
INKS = 208                      ; where a row of the place has its colours

        .segment "ZEROPAGE": zeropage
src:    .res 2
bg:     .res 2                  ; the low byte stays 0
dst:    .res 2
mat:    .res 2
stp:    .res 2
left:   .res 1
solid:  .res 1
row:    .res 1
col:    .res 1
tmp:    .res 1
_stamp_now: .res 1
_b_im:  .res 1
_b_ink: .res 1
_b_col: .res 1
_b_row: .res 1
_f_at:  .res 2
_f_x:   .res 2
_f_y:   .res 1
_f_ink: .res 1
_f_ptr: .res 1
_f_rear: .res 1
_f_few: .res 1

        .segment "STARTUP"
        sei
        lda     #ROM_OFF
        sta     $01
        lda     #<__STACK_TOP__
        sta     c_sp
        lda     #>__STACK_TOP__
        sta     c_sp+1
        lda     #<__BSS_RUN__
        sta     ptr1
        lda     #>__BSS_RUN__
        sta     ptr1+1
        lda     #0
        tay
        ldx     #>(__BSS_SIZE__ + 255)
:       sta     (ptr1),y
        iny
        bne     :-
        inc     ptr1+1
        dex
        bne     :-
        sta     bg
        lda     $02A6
        sta     _is_pal
        lda     #$7F            ; no timers
        sta     $DC0D
        sta     $DD0D
        lda     $DC0D
        lda     $DD0D
        lda     #<handler
        sta     $0314
        lda     #>handler
        sta     $0315
        lda     #<ignore        ; the RESTORE key
        sta     $0318
        lda     #>ignore
        sta     $0319
        jsr     _wipe
        lda     #$3F            ; the VIC sees $C000 and up
        sta     $DD02
        lda     #$00
        sta     $DD00
        lda     #$08
        sta     $D018
        lda     #$C8
        sta     $D016
        lda     #0
        sta     $D015
        sta     $D01D
        sta     $D017
        sta     $D01B
        sta     $D020
        sta     $D021
        sta     $D025           ; the sprites' black, and their white
        lda     #1
        sta     $D026
        lda     #RASTER
        sta     $D012
        lda     #$3B
        sta     $D011
        lda     #1
        sta     $D01A
        sta     $D019
        jsr     _main           ; which lets the interrupts in
        jmp     $FCE2

        .segment "LOWBSS"
_ticks: .res 1
_held:  .res 1
_tapped: .res 1
_is_pal: .res 1
beat:   .res 1
zp_save: .res ZP_KEEP
_sh_xy: .res 17
_sh_ptr: .res 8
_sh_ink: .res 8
_sh_on: .res 1
_sh_multi: .res 1
_sh_roll: .res 1
_sh_behind: .res 1
_sh_ready: .res 1

        .segment "LOWCODE"
; --- fifty times a second ---------------------------------------------------

handler:                        ; the KERNAL has put A, X and Y by
        lda     $01
        pha
        lda     #ROM_OFF
        sta     $01
        lda     #1
        sta     $D019
        lda     _sh_ready
        jeq     @shown
        lda     #0
        sta     _sh_ready
        .repeat 17, i
        lda     _sh_xy + i
        sta     $D000 + i
        .endrepeat
        .repeat 8, i
        lda     _sh_ptr + i
        sta     MATRIX + $3F8 + i
        lda     _sh_ink + i
        sta     $D027 + i
        .endrepeat
        lda     _sh_on
        sta     $D015
        lda     _sh_multi
        sta     $D01C
        lda     _sh_behind
        sta     $D01B
        lda     _sh_roll
        sta     $D016
@shown: jsr     controls
        lda     _is_pal
        bne     @beat           ; it is 1, and Z is clear
        inc     beat            ; five in six
        lda     beat
        cmp     #6
        bcc     @beat
        lda     #0
        sta     beat
        jmp     @done
@beat:  inc     _ticks
        .repeat ZP_KEEP, i
        lda     c_sp + i
        sta     zp_save + i
        .endrepeat
        lda     #<IRQ_STACK
        sta     c_sp
        lda     #>IRQ_STACK
        sta     c_sp+1
        cld
        lda     #0
        jsr     _sid_audio_tick
        .repeat ZP_KEEP, i
        lda     zp_save + i
        sta     c_sp + i
        .endrepeat
        .repeat 25, i
        lda     _sid_regs + i
        sta     $D400 + i
        .endrepeat
@done:  pla
        sta     $01
        pla
        tay
        pla
        tax
        pla
ignore: rti

; The stick in port 2, or the keys if nobody has hold of it.
controls:
        lda     #$FF
        sta     $DC00
        lda     $DC00
        eor     #$FF
        and     #$1F
        beq     @keys
        tax
        lda     stick,x
        jmp     @have
@keys:  sta     $DC00           ; any at all?
        ldx     $DC01
        inx
        beq     @have
        sta     tap_new
        ldx     #KEYS-1
@key:   lda     key_col,x
        sta     $DC00
        lda     $DC01
        and     key_bit,x
        bne     :+
        lda     tap_new
        ora     key_is,x
        sta     tap_new
:       dex
        bpl     @key
        lda     tap_new
@have:  ldx     #$FF
        stx     $DC00
        tax
        eor     _held
        stx     _held
        and     _held
        ora     _tapped
        sta     _tapped
        rts

        .segment "LOWBSS"
tap_new: .res 1
        .segment "LOWDATA"
UP = 1
FIRE = 2
STOP = 4
DOWN = 8
LEFT = 16
RIGHT = 32
stick:  .repeat 32, i
        .byte   (i & 1) | ((i & 2) << 2) | ((i & 4) << 2) | ((i & 8) << 2) | ((i & 16) >> 3)
        .endrepeat
;                W    A    S    D    RETURN    SPACE STOP R    down right
key_col: .byte  $FD, $FD, $FD, $FB, $FE,      $7F,  $7F, $FB, $FE, $FE
key_bit: .byte  $02, $04, $20, $04, $02,      $10,  $80, $02, $80, $04
key_is:  .byte  UP,  LEFT, DOWN, RIGHT, FIRE, FIRE, STOP, $80, DOWN, RIGHT
KEYS = * - key_is

; --- the cartridge ----------------------------------------------------------

        .segment "LOWBSS"
_rom_page: .res 2
_rom_to: .res 1
        .segment "LOWCODE"
_rom_get:
        lda     _rom_page       ; 32 pages to a bank
        sta     tmp
        and     #31
        ora     #$80
        .repeat 8, i
        sta     rom_lda + i * 6 + 2
        .endrepeat
        lda     _rom_page+1
        sta     tmp
        lda     _rom_page
        lsr     tmp
        ror     a               ; there are fewer than 1024
        lsr     tmp
        ror     a
        lsr     a
        lsr     a
        lsr     a
        sta     $DE00
        lda     _rom_to
        .repeat 8, i
        sta     rom_lda + i * 6 + 5
        .endrepeat
        lda     #ROM_ON
        sta     $01
        ldx     #31
rom_lda:
        .repeat 8, i
        lda     $8000 + i * 32,x
        sta     $C000 + i * 32,x
        .endrepeat
        dex
        bpl     rom_lda
        lda     #ROM_OFF
        sta     $01
        rts

; --- the screen -------------------------------------------------------------

        .segment "LOWBSS"
_at_row: .res 1
_at_col: .res 1
_at_ink: .res 1
        .segment "LOWCODE"
_wipe:  lda     #<BITMAP
        sta     dst
        lda     #>BITMAP
        sta     dst+1
        lda     #0
        tay
        ldx     #31
:       sta     (dst),y
        iny
        bne     :-
        inc     dst+1
        dex
        bne     :-
:       sta     $FF00,x
        inx
        cpx     #$40
        bne     :-
        tax
:       sta     MATRIX,x
        sta     MATRIX + $100,x
        sta     MATRIX + $200,x
        sta     MATRIX + $2E8,x
        inx
        bne     :-
        rts

; dst and mat to the cell at_row, at_col
aim:    ldx     _at_row
        ldy     _at_col
        lda     col8_lo,y
        clc
        adc     bits_lo,x
        sta     dst
        lda     col8_hi,y
        adc     bits_hi,x
        sta     dst+1
        lda     ink_lo,x
        sta     mat
        lda     ink_hi,x
        sta     mat+1
        rts

; void put_bits(const uint8_t *eight): a cell of them
_put_bits:
        sta     src
        stx     src+1
        jsr     aim
        ldy     _at_col
        lda     _at_ink
        sta     (mat),y
        ldy     #7
:       lda     (src),y
        sta     (dst),y
        dey
        bpl     :-
        rts

; void put_text(const char *s)
_put_text:
        sta     stp
        stx     stp+1
        jsr     aim
        ldy     #0
        sty     left
@each:  ldy     left
        lda     (stp),y
        beq     @done
        inc     left
        ldx     #0
        stx     src+1
        sec
        sbc     #32
        asl     a
        asl     a
        rol     src+1
        asl     a
        rol     src+1
        adc     #<_font
        sta     src
        lda     src+1
        adc     #>_font
        sta     src+1
        ldy     #7
:       lda     (src),y
        sta     (dst),y
        dey
        bpl     :-
        lda     dst
        clc
        adc     #8
        sta     dst
        bcc     :+
        inc     dst+1
:       ldy     _at_col
        lda     _at_ink
        sta     (mat),y
        inc     _at_col
        jmp     @each
@done:  rts

; --- pictures over the place ------------------------------------------------

; Each cell of the place has a stamp: 0, it is as it should be; 1 or 2, the
; picture that something was last drawn there in; 255, it is not to be
; touched. The cells with something in them are in a list.
        .segment "LOWBSS"
stamps: .res ROWS * COLS
list_row: .res 256
list_col: .res 256
listed: .res 1
_t_row: .res 1
_t_col: .res 1
_t_lit: .res 1
        .segment "LOWCODE"

_place_show:
        lda     #ROWS-1
        sta     row
@row:   lda     #COLS-1
        sta     col
@cell:  jsr     mend
        dec     col
        bpl     @cell
        dec     row
        bpl     @row
        lda     #0
        sta     listed
        rts

; row and col as they should be, and the stamp gone
mend:   ldx     row
        lda     stamp_lo,x
        sta     stp
        lda     stamp_hi,x
        sta     stp+1
        ldy     col
        lda     #0
        sta     (stp),y
mend_it:                        ; X and Y are the row and the column
        lda     p_ink_lo,x
        sta     mat
        lda     p_ink_hi,x
        sta     mat+1
        lda     p_bits_lo,x
        sta     dst
        lda     p_bits_hi,x
        sta     dst+1
        txa
        ora     #>PLACE
        sta     bg+1
        tya
        clc
        adc     #INKS
        tay
        lda     (bg),y
        ldy     col
        sta     (mat),y
        lda     col8_lo,y
        tay
        .repeat 8, i
        lda     (bg),y
        sta     (dst),y
        .if i < 7
        iny
        .endif
        .endrepeat
        rts

; void blit(void): b_im, from the cell b_col, b_row
_blit:  lda     #ROM_ON
        sta     $01
        ldx     _b_im
        lda     im_bank,x
        sta     $DE00
        lda     im_lo,x
        sta     src
        lda     im_hi,x
        sta     src+1
        ldy     #0
        lda     (src),y
        sta     solid
        and     #$7F
        sta     left
        inc     src
        bne     cell
        inc     src+1
cell:   ldy     #0
        lda     (src),y
        clc
        adc     _b_col
        cmp     #COLS
        jcs     skip
        sta     col
        iny
        lda     (src),y
        clc
        adc     _b_row
        cmp     #ROWS
        jcs     skip
        sta     row
        tax
        ldy     col
        lda     stamp_lo,x
        sta     stp
        lda     stamp_hi,x
        sta     stp+1
        lda     (stp),y
        jmi     skip            ; it is to be left alone
        bne     @known
        ldy     listed
        txa
        sta     list_row,y
        lda     col
        sta     list_col,y
        inc     listed
        tay
@known: lda     _stamp_now
        sta     (stp),y
        lda     p_ink_lo,x
        sta     mat
        lda     p_ink_hi,x
        sta     mat+1
        lda     p_bits_lo,x
        sta     dst
        lda     p_bits_hi,x
        sta     dst+1
        ldy     #2
        lda     (src),y
        bne     :+
        lda     _b_ink
:       bit     solid
        bmi     over
        sta     tmp
        txa
        ora     #>PLACE
        sta     bg+1
        lda     col
        clc
        adc     #INKS
        tay
        lda     (bg),y
        and     #15
        ora     tmp
        ldy     col
        sta     (mat),y
        jsr     line_up
        .repeat 8, i
        lda     (stp),y
        ora     (bg),y
        sta     (dst),y
        .if i < 7
        iny
        .endif
        .endrepeat
skip:   lda     src
        clc
        adc     #11
        sta     src
        bcc     :+
        inc     src+1
:       dec     left
        beq     :+
        jmp     cell
:       lda     #ROM_OFF
        sta     $01
        rts
over:   ldy     col
        sta     (mat),y
        jsr     line_up
        .repeat 8, i
        lda     (stp),y
        sta     (dst),y
        .if i < 7
        iny
        .endif
        .endrepeat
        jmp     skip

; stp so that Y, which is col * 8, finds the cell's bits with it
line_up:
        lda     col8_lo,y
        tay
        sta     tmp
        lda     src
        clc
        adc     #3
        sta     stp
        lda     src+1
        adc     #0
        sta     stp+1
        lda     stp
        sec
        sbc     tmp
        sta     stp
        bcs     :+
        dec     stp+1
:       rts

; void sweep(void): whatever was not drawn again goes
_sweep: ldx     #0
        stx     solid           ; how many of them stay
@each:  cpx     listed
        beq     @done
        stx     left
        lda     list_col,x
        sta     col
        tay
        lda     list_row,x
        sta     row
        tax
        lda     stamp_lo,x
        sta     stp
        lda     stamp_hi,x
        sta     stp+1
        lda     (stp),y
        bmi     @next
        cmp     _stamp_now
        beq     @stays
        lda     #0
        sta     (stp),y
        jsr     mend_it
@next:  ldx     left
        inx
        bne     @each
@stays: ldy     solid
        lda     row
        sta     list_row,y
        lda     col
        sta     list_col,y
        inc     solid
        bne     @next
@done:  lda     solid
        sta     listed
        rts

_unhold:
        lda     #ROWS-1
        sta     row
@row:   ldx     row
        lda     stamp_lo,x
        sta     stp
        lda     stamp_hi,x
        sta     stp+1
        ldy     #COLS-1
@cell:  lda     (stp),y
        bpl     @next
        sty     col
        lda     #0
        sta     (stp),y
        ldx     row
        jsr     mend_it
        ldy     col
@next:  dey
        bpl     @cell
        dec     row
        bpl     @row
        rts

_tint:  ldx     _t_row
        ldy     _t_col
        lda     stamp_lo,x
        sta     stp
        lda     stamp_hi,x
        sta     stp+1
        lda     (stp),y
        bne     @done           ; there is something in the way
        txa
        ora     #>PLACE
        sta     bg+1
        lda     p_ink_lo,x
        sta     mat
        lda     p_ink_hi,x
        sta     mat+1
        tya
        clc
        adc     #INKS
        tay
        lda     (bg),y
        ldx     _t_lit
        beq     :+
        pha
        and     #15
        sta     tmp
        pla
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        tax
        lda     bright,x
        ora     tmp
:       ldy     _t_col
        sta     (mat),y
@done:  rts

; --- a bar ------------------------------------------------------------------

        .segment "LOWBSS"
_bar_n: .res 1
_bar_w: .res 1
_bar_was: .res 1
_bar_ink: .res 1
cell_fill: .res 44
_cell_ink: .res 44
        .segment "LOWCODE"

_bar:   ldx     _bar_n
        lda     bar_first,x
        sta     col             ; the cell
        lda     bar_col,x
        sta     _at_col
        lda     bar_row,x
        sta     _at_row
        lda     #11
        sta     left
@cell:  ldy     _bar_was        ; how much of this one is full
        lda     #0
        cpy     #8
        bcc     @some
        tya
        sbc     #8
        ldy     #8
@some:  sta     _bar_was
        lda     _bar_n
        lsr     a
        lda     fill_left,y
        bcc     :+
        lda     fill_right,y
:       sta     tmp
        ldx     #$C0            ; and its colour
        cpy     #0
        beq     :+
        ldx     #$10
        lda     _bar_w
        beq     :+
        ldx     _bar_ink
:       stx     solid
        lda     _bar_w
        sec
        sbc     #8
        bcs     :+
        lda     #0
:       sta     _bar_w
        ldy     col
        lda     tmp
        cmp     cell_fill,y
        bne     @draw
        lda     solid
        cmp     _cell_ink,y
        beq     @next
@draw:  lda     tmp
        sta     cell_fill,y
        lda     solid
        sta     _cell_ink,y
        jsr     aim
        ldy     _at_col
        lda     solid
        sta     (mat),y
        lda     _bar_n
        cmp     #2
        lda     tmp
        ldy     #4
        bcs     :+
        iny
:       sta     (dst),y
        dey
        bne     :-
        lda     _bar_n
        cmp     #2
        bcs     @next
        lda     #$FF
        sta     (dst),y
        ldy     #6
        sta     (dst),y
@next:  inc     col
        lda     _bar_n
        lsr     a
        bcc     :+
        inc     _at_col
        bne     @on
:       dec     _at_col
@on:    dec     left
        beq     :+
        jmp     @cell
:       rts

        .segment "LOWDATA"
bar_first: .byte 0, 11, 22, 33
bar_col: .byte  PANE_COL + 10, PANE_COL + 15, PANE_COL + 10, PANE_COL + 15
bar_row: .byte  3, 3, 4, 4
fill_left: .byte $00, $01, $03, $07, $0F, $1F, $3F, $7F, $FF
fill_right: .byte $00, $80, $C0, $E0, $F0, $F8, $FC, $FE, $FF
        .segment "LOWCODE"

; --- a figure ---------------------------------------------------------------

; void figure(void): f_x and f_y are where its feet are, on the screen as
; sprites count; f_at has four x and y; f_ptr is the first of four sprites.
_figure:
        ldy     #0
        ldx     _f_rear
@each:  stx     row
        iny
        lda     (_f_at),y
        beq     @none
        sta     tmp
        lda     slot2,x
        tax
        lda     _f_y
        sec
        sbc     tmp
        sta     _sh_xy+1,x
        dey
        lda     (_f_at),y       ; one byte, with a sign
        sta     tmp
        clc
        adc     _f_x
        sta     _sh_xy,x
        lda     _f_x+1
        adc     #0
        bit     tmp
        bpl     :+
        sec
        sbc     #1
:       iny
        ldx     row
        lsr     a
        bcc     :+
        lda     slot_bit,x
        ora     _sh_xy+16
        sta     _sh_xy+16
:       lda     slot_bit,x
        ora     _sh_on
        sta     _sh_on
        lda     slot,x
        tax
        lda     _f_ink
        sta     _sh_ink,x
        lda     _f_ptr
        sta     _sh_ptr,x
        ldx     row
@none:  iny
        inc     _f_ptr
        inx
        cpy     _f_few          ; 8, or 6 if the last one is wanted elsewhere
        bne     @each
        rts

        .segment "LOWDATA"
; whoever is in front, and then the other
slot:   .byte   1, 2, 3, 4, 5, 6, 7, 0
slot2:  .byte   2, 4, 6, 8, 10, 12, 14, 0
slot_bit: .byte 2, 4, 8, 16, 32, 64, 128, 1
; a colour, lit up
bright: .byte   $00, $10, $A0, $10, $A0, $D0, $E0, $10
        .byte   $70, $80, $10, $F0, $10, $10, $30, $10

col8_lo: .repeat 40, i
        .byte   <(i * 8)
        .endrepeat
col8_hi: .repeat 40, i
        .byte   >(i * 8)
        .endrepeat
bits_lo: .repeat 25, i
        .byte   <(BITMAP + i * 320)
        .endrepeat
bits_hi: .repeat 25, i
        .byte   >(BITMAP + i * 320)
        .endrepeat
ink_lo: .repeat 25, i
        .byte   <(MATRIX + i * 40)
        .endrepeat
ink_hi: .repeat 25, i
        .byte   >(MATRIX + i * 40)
        .endrepeat
; the same for the place's own cells
p_bits_lo: .repeat ROWS, i
        .byte   <(BITMAP + (PLACE_ROW + i) * 320 + PANE_COL * 8)
        .endrepeat
p_bits_hi: .repeat ROWS, i
        .byte   >(BITMAP + (PLACE_ROW + i) * 320 + PANE_COL * 8)
        .endrepeat
p_ink_lo: .repeat ROWS, i
        .byte   <(MATRIX + (PLACE_ROW + i) * 40 + PANE_COL)
        .endrepeat
p_ink_hi: .repeat ROWS, i
        .byte   >(MATRIX + (PLACE_ROW + i) * 40 + PANE_COL)
        .endrepeat
stamp_lo: .repeat ROWS, i
        .byte   <(stamps + i * COLS)
        .endrepeat
stamp_hi: .repeat ROWS, i
        .byte   >(stamps + i * COLS)
        .endrepeat
