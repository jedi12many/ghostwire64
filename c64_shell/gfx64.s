; bit_jumper/pc_shell/gfx.h on the C64's bitmap: 320x200, two colours to each
; 8x8 cell. The game draws as if every pixel had its own colour; a cell that
; is asked for a third one gives its foreground to the newcomer.
;
; A cell whose two colours are the same is plain, and its bits are all 0. That
; makes filling and clearing quick, and tells which colour is free to change.

        .setcpu "6502"
        .smart  on
        .export _gfx_clip, _gfx_noclip, _gfx_px, _gfx_rect, _gfx_text
        .export _gfx_cells, _gfx_cell_put, _gfx_font
        .export row_lo, row_hi
        .export _gfx_mix, _gfx_sum, _gfx_polite, _gfx_now, _gfx_glyph
        .export _gfx_touch, _gfx_drawn, drawn_from, drawn_to, drawn_wide, col_lo, col_hi
        .export _gfx_block, _gfx_fill, _blk_col, _blk_row, _blk_cols
        .export _blk_rows, _blk_page
        .import popax
        .import incsp4, incsp6, incsp8
        .importzp c_sp, ptr1

PORT    = $01

        .segment "ZEROPAGE": zeropage
bp:     .res 2                  ; the cell's bits
cp:     .res 2                  ; the colours of its row
gp:     .res 2                  ; the glyph, or eight bytes of pattern
sp2:    .res 2                  ; the string
x0:     .res 2
x1:     .res 2
y0:     .res 2
y1:     .res 2
cx0:    .res 2                  ; the clip
cx1:    .res 2
cy0:    .res 1
cy1:    .res 1
ink:    .res 1
ink2:   .res 1                  ; the ink in both halves
col:    .res 1
col_end: .res 1
left:   .res 1
right:  .res 1
mask:   .res 1
l0:     .res 1
l1:     .res 1
row:    .res 1
was:    .res 1
shift:  .res 1
port:   .res 1
shift2: .res 1
mask2:  .res 1
ink2x:  .res 1

        .segment "HIBSS"
pat:    .res 32                 ; a shifted glyph: 16 lines left, 16 right
quad:   .res 8                  ; a quarter of a doubled one
_gfx_sum: .res 4
_gfx_polite: .res 1
_gfx_now: .res 1
_gfx_drawn: .res 1             ; anything since the last show?
drawn_from: .res 1              ; if so, in these rows of cells,
drawn_to: .res 1
drawn_wide: .res 1              ; and 128 if it was not all in the pane
_blk_col: .res 1
_blk_row: .res 1
_blk_cols: .res 1
_blk_rows: .res 1
_blk_page: .res 2
way:    .res 1

        .segment "RODATA"
row_lo: .repeat 25, i
        .byte   <($C000 + i * 320)
        .endrepeat
row_hi: .repeat 25, i
        .byte   >($C000 + i * 320)
        .endrepeat
col_lo: .repeat 25, i
        .byte   <($0400 + i * 40)
        .endrepeat
col_hi: .repeat 25, i
        .byte   >($0400 + i * 40)
        .endrepeat
from_bit:
        .byte   $FF, $7F, $3F, $1F, $0F, $07, $03, $01
to_bit: .byte   $80, $C0, $E0, $F0, $F8, $FC, $FE, $FF
one_bit:
        .byte   $80, $40, $20, $10, $08, $04, $02, $01
twice:  .repeat 16, i
        .byte   i * 17
        .endrepeat
wide:   .byte   $00, $03, $0C, $0F, $30, $33, $3C, $3F
        .byte   $C0, $C3, $CC, $CF, $F0, $F3, $FC, $FF

        .segment "CODE"

; Fetch the int at Y on the C stack into a zero page pair.
.macro  arg     where, at
        ldy     #at
        lda     (c_sp),y
        sta     where
        iny
        lda     (c_sp),y
        sta     where+1
.endmacro

; void gfx_clip(int x, int y, int w, int h)
_gfx_clip:
        sta     cy1             ; h
        arg     x1, 0
        arg     y0, 2
        arg     x0, 4
        ldx     #0
        lda     x0+1
        bmi     :+
        ldx     x0
        stx     cx0
        sta     cx0+1
        jmp     :++
:       stx     cx0
        stx     cx0+1
:       clc
        lda     x0
        adc     x1
        sta     cx1
        lda     x0+1
        adc     x1+1
        sta     cx1+1
        lda     cx1             ; no further than 320
        cmp     #<320
        lda     cx1+1
        sbc     #>320
        bcc     :+
        lda     #<320
        sta     cx1
        lda     #>320
        sta     cx1+1
:       lda     y0+1
        bmi     @above
        lda     y0
        sta     cy0
        clc
        adc     cy1
        bcs     @below
        cmp     #200
        bcc     @y1
@below: lda     #200
@y1:    sta     cy1
        jmp     incsp6
@above: lda     #0
        sta     cy0
        clc
        lda     y0
        adc     cy1
        sta     cy1
        jmp     incsp6

_gfx_noclip:
        lda     #0
        sta     cx0
        sta     cx0+1
        sta     cy0
        lda     #<320
        sta     cx1
        lda     #>320
        sta     cx1+1
        lda     #200
        sta     cy1
        rts

; The bitmap runs on under the I/O.
.macro  io_off
        lda     PORT
        sta     port
        lda     #$34
        sta     _gfx_drawn
        sta     PORT
.endmacro
.macro  io_on
        lda     port
        sta     PORT
.endmacro

; Rows A to X are about to be drawn in, inside the clip: note that, and get the
; I/O out of the way.
mark:   jsr     mark_rows
        lda     cx0+1
        ora     cx1+1
        bne     @wide
        lda     cx0
        cmp     #8
        bcc     @wide
        lda     #216
        cmp     cx1
        bcs     @off
@wide:  jsr     mark_wide
@off:   io_off
        rts
mark_wide:
        lda     #$80
        sta     drawn_wide
marked: rts

mark_rows:
        cmp     drawn_from
        bcs     :+
        sta     drawn_from
:       cpx     drawn_to
        bcc     marked
        stx     drawn_to
        rts

; void gfx_touch(uint8_t row): someone has changed a colour in the pane on
; their own.
_gfx_touch:
        tax
        stx     _gfx_drawn      ; never row 0
        jmp     mark_rows

; The same for a block: whoever asks for one does not care about the clip.
mark_block:
        ldx     _blk_col
        dex
        txa                     ; from 0 for column 1; from 255 for 0
        bmi     :+
        clc
        adc     _blk_cols
        cmp     #27
        bcc     :++
:       jsr     mark_wide
:       lda     _blk_row
        clc
        adc     _blk_rows
        tax
        dex
        lda     _blk_row
        jmp     mark_rows

; The same for the lines from y0 to X after it.
mark_lines:
        txa
        clc
        adc     y0
        lsr     a
        lsr     a
        lsr     a
        cmp     #25
        bcc     :+
        lda     #24
:       tax
        lda     y0
        lsr     a
        lsr     a
        lsr     a
        jmp     mark

; void gfx_px(int x, int y, int color)
_gfx_px:
        and     #15
        sta     ink
        ldy     #1
        lda     (c_sp),y
        bne     @off            ; y outside 0..255
        dey
        lda     (c_sp),y
        cmp     cy0
        bcc     @off
        cmp     cy1
        bcs     @off
        sta     y0
        ldy     #3
        lda     (c_sp),y
        sta     x0+1
        dey
        lda     (c_sp),y
        sta     x0
        cmp     cx0
        lda     x0+1
        sbc     cx0+1
        bcc     @off            ; a negative x is a large one here
        lda     x0
        cmp     cx1
        lda     x0+1
        sbc     cx1+1
        bcs     @off
        lda     x0
        and     #7
        tax
        lda     one_bit,x
        sta     mask
        lda     y0
        and     #7
        sta     l0
        clc
        adc     #1
        sta     l1
        jsr     find_cell
        lda     row
        tax
        jsr     mark
        jsr     cell
        io_on
@off:   jmp     incsp4

; Point at the cell holding x0, y0.
find_cell:
        lda     x0+1
        lsr     a
        lda     x0
        ror     a
        lsr     a
        lsr     a
        sta     col
        lda     y0
        lsr     a
        lsr     a
        lsr     a
        tax
        stx     row
        lda     col_lo,x
        sta     cp
        lda     col_hi,x
        sta     cp+1
        lda     x0
        and     #$F8
        clc
        adc     row_lo,x
        sta     bp
        lda     x0+1
        adc     row_hi,x
        sta     bp+1
        rts

; void gfx_rect(int x, int y, int w, int h, int color)
_gfx_rect:
        and     #15
        sta     ink
        tax
        lda     twice,x
        sta     ink2
        arg     y1, 0
        arg     x1, 2
        arg     y0, 4
        arg     x0, 6
        clc                     ; the far edges
        lda     x0
        adc     x1
        sta     x1
        lda     x0+1
        adc     x1+1
        sta     x1+1
        clc
        lda     y0
        adc     y1
        sta     y1
        lda     y0+1
        adc     y1+1
        sta     y1+1

        bmi     @none           ; all above the picture
        bne     @bottom
        lda     y1
        cmp     cy1
        bcc     :+
@bottom:
        lda     cy1
        sta     y1
:       lda     y0+1
        bmi     @top
        bne     @none
        lda     y0
        cmp     cy0
        bcs     :+
@top:   lda     cy0
        sta     y0
:       lda     y0
        cmp     y1
        bcs     @none

        lda     x1+1
        bmi     @none
        lda     x1
        cmp     cx1
        lda     x1+1
        sbc     cx1+1
        bcc     :+
        lda     cx1
        sta     x1
        lda     cx1+1
        sta     x1+1
:       lda     x0+1
        bmi     @side
        lda     x0
        cmp     cx0
        lda     x0+1
        sbc     cx0+1
        bcs     :+
@side:  lda     cx0
        sta     x0
        lda     cx0+1
        sta     x0+1
:       lda     x0
        cmp     x1
        lda     x0+1
        sbc     x1+1
        bcc     @some
@none:  jmp     incsp8

@some:  lda     x0
        and     #7
        tax
        lda     from_bit,x
        sta     left
        lda     x1              ; the last column, and how much of it
        sec
        sbc     #1
        sta     x1
        bcs     :+
        dec     x1+1
:       and     #7
        tax
        lda     to_bit,x
        sta     right
        lda     x1+1
        lsr     a
        lda     x1
        ror     a
        lsr     a
        lsr     a
        sta     col_end
        lda     y1
        sec
        sbc     y0
        tax
        dex
        jsr     mark_lines
        jsr     find_cell

@row:   lda     y0
        and     #7
        sta     l0
        lda     row
        asl     a
        asl     a
        asl     a
        sta     l1              ; the row's top, for now
        lda     y1
        sec
        sbc     l1
        cmp     #8
        bcc     :+
        lda     #8
:       sta     l1

        lda     bp              ; to come back to
        sta     gp
        lda     bp+1
        sta     gp+1
        lda     col
        sta     shift
        lda     left
@col:   ldx     col
        cpx     col_end
        bne     :+
        and     right
:       sta     mask
        cmp     #$FF
        bne     @part
        lda     l0
        bne     @part
        lda     l1
        cmp     #8
        bne     @part
        ldy     col             ; a whole cell
        lda     ink2
        cmp     (cp),y
        beq     @next
        sta     (cp),y
        ldy     #7
        lda     #0
        sta     (bp),y
        dey
        sta     (bp),y
        dey
        sta     (bp),y
        dey
        sta     (bp),y
        dey
        sta     (bp),y
        dey
        sta     (bp),y
        dey
        sta     (bp),y
        dey
        sta     (bp),y
        jmp     @next
@part:  jsr     cell
@next:  lda     col
        cmp     col_end
        bcs     @down
        inc     col
        lda     bp
        adc     #8              ; carry clear
        sta     bp
        bcc     :+
        inc     bp+1
:       lda     #$FF
        bne     @col

@down:  lda     shift
        sta     col
        inc     row
        ldx     row
        lda     row
        asl     a
        asl     a
        asl     a
        sta     y0
        cmp     y1
        bcs     @done
        lda     gp
        adc     #<320           ; carry clear
        sta     bp
        lda     gp+1
        adc     #>320
        sta     bp+1
        lda     col_lo,x
        sta     cp
        lda     col_hi,x
        sta     cp+1
        jmp     @row
@done:  io_on
        jmp     incsp8

; Put ink on the bits of mask, lines l0 to l1, of the cell at bp, cp + col.
cell:   ldy     col
        lda     (cp),y
        sta     was
        and     #15
        tax                     ; the background
        cmp     ink
        beq     @erase
        lda     was
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     ink
        beq     @set
        stx     shift2
        cmp     shift2          ; a plain cell takes any second colour
        beq     @take
        lda     _gfx_polite
        beq     @force
        bpl     @plain
        and     #15             ; in the colour of what is there, if it is on
        cmp     shift2          ; this background
        beq     @set
        rts
@force: jsr     survey          ; is one of the two colours gone?
@take:  lda     ink
        asl     a
        asl     a
        asl     a
        asl     a
        ora     shift2
        ldy     col
        sta     (cp),y
@set:   ldy     l0
@or:    lda     (bp),y
        ora     mask
        sta     (bp),y
        iny
        cpy     l1
        bne     @or
        rts
@erase: lda     was
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     ink
        beq     @plain          ; there is nothing else in it
        ldy     l0
        lda     mask
        eor     #$FF
        sta     mask2
@and:   lda     (bp),y
        and     mask2
        sta     (bp),y
        iny
        cpy     l1
        bne     @and
@plain: rts

; If the cell is all foreground, make that the background in shift2, so that
; it is not lost.
survey: ldy     #7
        lda     (bp),y
        cmp     #$FF
        bne     @no
@each:  dey
        bmi     @all
        lda     (bp),y
        cmp     #$FF
        beq     @each
@no:    rts
@all:   iny
        tya                     ; 0
        ldy     #7
@wipe:  sta     (bp),y
        dey
        bpl     @wipe
        lda     was
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     shift2
        rts

; Put the eight lines at gp in ink on the cell at bp, cp + col. Lettering over
; a pattern replaces it, or it could not be read.
stamp:  ldy     col
        lda     (cp),y
        sta     was
        and     #15
        sta     shift2
        cmp     ink
        beq     @erase
        lda     was
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     ink
        beq     @set
        cmp     shift2
        beq     @only
        jsr     survey
@only:  lda     ink
        asl     a
        asl     a
        asl     a
        asl     a
        ora     shift2
        ldy     col
        sta     (cp),y
        ldy     #7
:       lda     (gp),y
        sta     (bp),y
        dey
        bpl     :-
        rts
@set:   ldy     #7
:       lda     (gp),y
        ora     (bp),y
        sta     (bp),y
        dey
        bpl     :-
        rts
@erase: ldy     #7
:       lda     (gp),y
        eor     #$FF
        and     (bp),y
        sta     (bp),y
        dey
        bpl     :-
        rts

; The glyph for A, in gp. Lower case is upper, 1 is the yen.
glyph:  cmp     #'a'
        bcc     @plain
        cmp     #'z'+1
        bcs     @plain
        sbc     #31             ; carry clear: 32
@plain: cmp     #1
        beq     @yen
        cmp     #96
        bcs     @bad
        sbc     #31             ; carry clear: 32
        bcs     @ok
@bad:   lda     #'?'-32
@ok:    ldx     #0
        stx     gp+1
        asl     a
        asl     a
        rol     gp+1
        asl     a
        rol     gp+1
        clc
        adc     #<_gfx_font
        sta     gp
        lda     gp+1
        adc     #>_gfx_font
        sta     gp+1
        rts
@yen:   lda     #64
        bne     @ok

; void gfx_text(int x, int y, const char *s, int color)
_gfx_text:
        and     #15
        sta     ink
        arg     sp2, 0
        arg     y0, 2
        arg     x0, 4
        lda     y0+1
        bne     @gone
        lda     y0
        cmp     #200
        bcs     @gone
        ldx     #7
        jsr     mark_lines
        ldy     #0
        lda     (sp2),y
        beq     @end
@char:  sta     shift
        lda     x0              ; wholly off either side?
        clc
        adc     #7
        tax
        lda     x0+1
        adc     #0
        bmi     @skip
        cpx     cx0
        sbc     cx0+1
        bcc     @skip
        lda     x0+1
        bmi     @skip           ; hanging off the left edge of the screen
        lda     x0
        cmp     cx1
        lda     x0+1
        sbc     cx1+1
        bcs     @end
        lda     shift
        cmp     #' '
        beq     @skip
        jsr     glyph
        jsr     place
@skip:  clc
        lda     x0
        adc     #8
        sta     x0
        bcc     :+
        inc     x0+1
:       inc     sp2
        bne     :+
        inc     sp2+1
:       ldy     #0
        lda     (sp2),y
        bne     @char
@end:   io_on
@gone:  jmp     incsp6

; The eight lines at gp, at x0, y0.
place:  jsr     find_cell
        lda     x0
        ora     y0
        and     #7
        bne     @between
        jsr     visible
        bcs     :+
        jmp     stamp
@between:
        jmp     spread
:       rts

; void gfx_glyph(int x, int y, const uint8_t *bits, int scale, int color)
; Nothing that is off the screen altogether is given to this.
_gfx_glyph:
        and     #15
        sta     ink
        arg     sp2, 2
        arg     y0, 4
        arg     x0, 6
        ldx     #15
        jsr     mark_lines
        ldy     #0
        lda     (c_sp),y        ; the scale
        cmp     #2
        beq     @double
        lda     sp2
        sta     gp
        lda     sp2+1
        sta     gp+1
        jsr     place
@done:  io_on
        jmp     incsp8

@double:
        lda     #0              ; the line of bits, and 128 for a right half
        sta     shift
@quarter:
        lda     shift
        and     #7
        tay
        ldx     #0
@line:  lda     (sp2),y
        bit     shift
        bmi     :+
        lsr     a
        lsr     a
        lsr     a
        lsr     a
:       and     #15
        stx     mask
        tax
        lda     wide,x
        ldx     mask
        sta     quad,x
        sta     quad+1,x
        iny
        inx
        inx
        cpx     #8
        bne     @line
        lda     #<quad
        sta     gp
        lda     #>quad
        sta     gp+1
        jsr     place
        lda     shift
        eor     #$80
        sta     shift
        bpl     @lower
        clc                     ; to the right
        lda     x0
        adc     #8
        sta     x0
        bcc     @quarter
        inc     x0+1
        bcs     @quarter
@lower: eor     #4
        sta     shift
        beq     @done
        sec
        lda     x0
        sbc     #8
        sta     x0
        bcs     :+
        dec     x0+1
:       lda     y0
        adc     #7              ; carry set
        sta     y0
        jmp     @quarter

; void gfx_mix(const void *what, unsigned len): a running sum in which the
; order counts.
_gfx_mix:
        sta     x1
        stx     x1+1
        jsr     popax
        sta     gp
        stx     gp+1
        ldy     #0
        ldx     x1
        beq     @page
@byte:  lda     (gp),y
        clc
        adc     _gfx_sum
        sta     _gfx_sum
        eor     _gfx_sum+1
        rol     a
        sta     _gfx_sum+1
        adc     _gfx_sum+2
        sta     _gfx_sum+2
        iny
        bne     :+
        inc     gp+1
:       dex
        bne     @byte
@page:  dec     x1+1
        bpl     @byte
        rts

; Where the block's next row lies: bits at bp, colours at cp.
at_row: ldx     _blk_row
        lda     #0
        sta     bp+1
        lda     _blk_col
        asl     a
        asl     a
        asl     a
        rol     bp+1
        clc
        adc     row_lo,x
        sta     bp
        lda     bp+1
        adc     row_hi,x
        sta     bp+1
        lda     col_hi,x
        sta     cp+1
        clc
        lda     col_lo,x
        adc     _blk_col
        sta     cp
        bcc     :+
        inc     cp+1
:       rts

; void gfx_block(uint8_t way)
_gfx_block:
        sta     way
        ora     _gfx_drawn
        sta     _gfx_drawn
        lda     way
        beq     :+
        jsr     mark_block
:       lda     way
        tax
        bne     @row            ; a SuperCPU's REU reads the slow memory, so
        sta     $D07E           ; let what is written go there
        sta     $D077
        sta     $D07F
@row:   jsr     at_row
        lda     _blk_cols       ; the bits
        ldx     #0
        stx     x1+1
        asl     a
        asl     a
        asl     a
        rol     x1+1
        sta     x1
        jsr     @go
        lda     cp              ; the colours
        sta     bp
        lda     cp+1
        sta     bp+1
        lda     _blk_cols
        sta     x1
        lda     #0
        sta     x1+1
        jsr     @go
        inc     _blk_row
        dec     _blk_rows
        bne     @row
        sta     $D07E
        sta     $D075
        sta     $D07F
        rts

; x1 bytes at bp. The bitmap lies under the REU's own registers, so it is
; told to wait for a write to $FF00, by when they are out of the way.
@go:    php
        sei
        lda     way
        bne     @set
        lda     #$34
        sta     PORT
        lda     bp+1            ; write it again, for the SuperCPU
        pha
        ldx     x1+1
        ldy     #0
@again: lda     (bp),y
        sta     (bp),y
        iny
        bne     :+
        inc     bp+1
        dex
:       cpy     x1
        bne     @again
        cpx     #0
        bne     @again
        pla
        sta     bp+1
        lda     #$35
        sta     PORT
@set:   lda     bp
        sta     $DF02
        lda     bp+1
        sta     $DF03
        lda     #0
        sta     $DF04
        sta     $DF09
        sta     $DF0A
        lda     _blk_page
        sta     $DF05
        lda     _blk_page+1
        sta     $DF06
        lda     x1
        sta     $DF07
        lda     x1+1
        sta     $DF08
        lda     way
        ora     #$80
        sta     $DF01
        sta     $D07A
        lda     #$34
        sta     PORT
        lda     $FF00
        sta     $FF00
        lda     #$35
        sta     PORT
        sta     $D07B
        plp
        lda     x1+1            ; 320 bytes take two lots of 256
        clc
        adc     #1
        adc     _blk_page
        sta     _blk_page
        bcc     :+
        inc     _blk_page+1
:       rts

; void gfx_fill(const uint8_t *tile, uint8_t colors): all of the block, two
; cells at a time.
_gfx_fill:
        sta     ink2
        jsr     popax
        sta     sp2
        stx     sp2+1
        lda     #0
        sta     way
        jsr     mark_block
        io_off
@row:   jsr     at_row
        clc
        lda     sp2             ; one half of the tile, or the other
        adc     way
        sta     gp
        lda     sp2+1
        adc     #0
        sta     gp+1
        ldy     _blk_cols
        dey
        lda     ink2
:       sta     (cp),y
        dey
        bpl     :-
        lda     _blk_cols
        lsr     a
        tax
@pair:  ldy     #15
:       lda     (gp),y
        sta     (bp),y
        dey
        bpl     :-
        clc
        lda     bp
        adc     #16
        sta     bp
        bcc     :+
        inc     bp+1
:       dex
        bne     @pair
        lda     way
        eor     #16
        sta     way
        inc     _blk_row
        dec     _blk_rows
        bne     @row
        io_on
        rts

; Carry clear if the cell's row and column are inside the clip.
visible:
        lda     row
        cmp     #25
        bcs     @no
        asl     a
        asl     a
        asl     a
        cmp     cy1
        bcs     @no
        adc     #7
        cmp     cy0
        bcc     @no2
        lda     col
        cmp     #40
        bcs     @no
        lda     cx0+1
        lsr     a
        lda     cx0
        ror     a
        lsr     a
        lsr     a
        cmp     col
        beq     :+
        bcs     @no
:       lda     cx1+1
        lsr     a
        lda     cx1
        ror     a
        lsr     a
        lsr     a
        sta     mask2
        lda     col
        cmp     mask2           ; carry clear if col < edge
        rts
@no2:   sec
@no:    rts

; A glyph that lies across cells: shift it into pat, then stamp up to four.
spread: ldx     #31
        lda     #0
:       sta     pat,x
        dex
        bpl     :-
        lda     y0
        and     #7
        sta     l0
        lda     #0
        sta     l1
@line:  ldy     l1
        lda     (gp),y
        sta     was
        lda     #0
        sta     mask
        lda     x0
        and     #7
        tax
        beq     @put
@shift: lsr     was
        ror     mask
        dex
        bne     @shift
@put:   ldx     l0
        lda     was
        sta     pat,x
        lda     mask
        sta     pat+16,x
        inc     l0
        inc     l1
        lda     l1
        cmp     #8
        bne     @line

        lda     bp
        sta     x1
        lda     bp+1
        sta     x1+1
        lda     #<pat
        jsr     @one
        lda     #<(pat+16)
        jsr     @right
        lda     y0
        and     #7
        beq     @done
        inc     row
        ldx     row
        cpx     #25
        bcs     @done
        lda     col_lo,x
        sta     cp
        lda     col_hi,x
        sta     cp+1
        dec     col
        clc
        lda     x1
        adc     #<320
        sta     bp
        sta     x1
        lda     x1+1
        adc     #>320
        sta     bp+1
        sta     x1+1
        lda     #<(pat+8)
        jsr     @one
        lda     #<(pat+24)
        jsr     @right
@done:  rts
@right: inc     col
        tax
        clc
        lda     x1
        adc     #8
        sta     bp
        lda     x1+1
        adc     #0
        sta     bp+1
        txa
@one:   sta     gp
        cmp     #<pat           ; the pattern may cross a page
        lda     #>pat
        bcs     :+
        adc     #1
:       sta     gp+1
        ldy     #7              ; nothing in this one?
        lda     #0
:       ora     (gp),y
        dey
        bpl     :-
        tax
        beq     @done
        jsr     visible
        bcs     @done
        jmp     stamp

; void gfx_cells(int col, int row, const char *s, int fg, int bg)
_gfx_cells:
        and     #15
        sta     ink2x           ; the background
        arg     y1, 0
        lda     y1
        and     #15
        sta     ink
        asl     a
        asl     a
        asl     a
        asl     a
        ora     ink2x
        sta     ink2
        arg     sp2, 2
        arg     y0, 4
        arg     x1, 6
        lda     y0+1
        bne     @away
        ldx     y0
        cpx     #25
        bcc     @there
@away:  jmp     incsp8
@there:
        stx     row
        lda     col_lo,x
        sta     cp
        lda     col_hi,x
        sta     cp+1
        lda     x1
        sta     col
        sta     bp
        lda     #0
        sta     bp+1
        ldx     #3
:       asl     bp
        rol     bp+1
        dex
        bne     :-
        ldx     row
        clc
        lda     bp
        adc     row_lo,x
        sta     bp
        lda     bp+1
        adc     row_hi,x
        sta     bp+1
        txa
        jsr     mark
@char:  ldy     #0
        lda     (sp2),y
        bne     :+
        jmp     @end
:       sta     shift
        jsr     visible
        bcs     @skip
        ldy     col
        lda     shift
        cmp     #' '
        bne     :+
        ldx     ink2x
        lda     twice,x
        sta     (cp),y
        lda     #' '
        bne     :++
:       lda     ink2
        sta     (cp),y
        lda     shift
:       jsr     glyph
        ldy     #7
:       lda     (gp),y
        sta     (bp),y
        dey
        bpl     :-
@skip:  inc     col
        clc
        lda     bp
        adc     #8
        sta     bp
        bcc     :+
        inc     bp+1
:       inc     sp2
        bne     :+
        inc     sp2+1
:       jmp     @char
@end:   io_on
        jmp     incsp8

; void gfx_cell_put(int col, int row, const uint8_t bits[8], uint8_t colors)
_gfx_cell_put:
        sta     ink2
        arg     gp, 0
        arg     y0, 2
        arg     x1, 4
        ldx     y0
        stx     row
        lda     x1
        sta     col
        jsr     visible
        bcs     @out
        ldx     row
        lda     col_lo,x
        sta     cp
        lda     col_hi,x
        sta     cp+1
        lda     #0
        sta     bp+1
        lda     col
        asl     a
        asl     a
        asl     a
        rol     bp+1
        clc
        adc     row_lo,x
        sta     bp
        lda     bp+1
        adc     row_hi,x
        sta     bp+1
        txa
        jsr     mark
        ldy     col
        lda     ink2
        sta     (cp),y
        ldy     #7
:       lda     (gp),y
        sta     (bp),y
        dey
        bpl     :-
        io_on
@out:   jmp     incsp6

        .segment "RODATA"
_gfx_font:
        .include "font.inc"
