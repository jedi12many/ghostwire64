; The fight's drawing, for low.s. The place they fight in is at $2000: a page to
; a row, 208 bytes of bits and then 26 of ink. Poses are four sprites a page
; from $C500, and the flashes are at $C400.

        .import im_bank, im_hi, im_lo
        .export _place_show, _stamps := stamps
        .export _b_im, _b_ink, _b_col, _b_row, _stamp_now, _blit, _sweep
        .export _unhold, _t_row, _t_col, _t_lit, _tint
        .export _bar, _bar_n, _bar_w, _bar_was, _bar_ink, _cell_ink
        .export _f_y, _f_ink, _f_ptr, _f_rear, _f_few, _f_x, _f_at, _figure
        .export _sh_xy, _sh_ptr, _sh_ink, _sh_on, _sh_multi, _sh_roll
        .export _sh_behind, _sh_ready

PLACE = $2000
PLACE_ROW = PANE_ROW + 3
ROWS = 14
COLS = 26
INKS = 208                      ; where a row of the place has its colours

        .segment "ZEROPAGE": zeropage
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

        .segment "LOWBSS"
_sh_xy: .res 17
_sh_ptr: .res 8
_sh_ink: .res 8
_sh_on: .res 1
_sh_multi: .res 1
_sh_roll: .res 1
_sh_behind: .res 1
_sh_ready: .res 1

        .segment "LOWCODE"
; once a frame, under the pane: the sprites that figures() has put together
show_figures:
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
@shown: rts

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
