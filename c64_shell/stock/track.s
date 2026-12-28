; Backdoor Dash's drawing, for low.s. Everything on the track moves with every
; picture, but most of what moves leaves the screen as it was: what does not is
; the uprights between high and low, the walls and the dots of the grid. So the
; track is done by columns of the screen, 26 of them, and only as much of each
; as has changed. A column is written from top to bottom with one value and no
; loop. All of it is over before the beam is back at the top of the track.
;
; Where two of the track's cells meet comes every 16 pixels, so there is one
; meeting in every two columns, and always as far into them: see columns() in
; dashart.py.

        .import _bj
        .import up_l, up_r, line_l, line_r, dot_l, dot_r, ghost_at
        .import brick1, brick2, node_0, node_1
        .import eye_bits, eye_ink0, eye_ink1, eye_ink2
        .export _tune_flags
        .export _t_scroll, _t_lim, _t_glow, _t_wall, _t_calm := calm, _t_edge := edge
        .export _track, _track_reset, _track_inks, _ghosts, _g_from, _g_to
        .export _c_col, _c_ph, _c_lip, _c_eye, _core
        .export _s_x, _s_y, _s_ptr, _s_ink, _s_n, _s_on, _s_hi, _sprite
        .export _g_row, _g_col, _g_n, _g_val, _g_ink, _g_at, _gauge
        .export _gauge_was := gauge_was

COLS = 26
HIGH_Y = 58                     ; as in bit_jumper_core.h
LOW_Y = 108
CELL_HIGH = 1
CELL_WALL = 2
TALL = 256                      ; into BitJumperState
GRID = $88                      ; the dotted lines across

PANE_BITS = BITMAP + PANE_ROW * 320 + PANE_COL * 8
PANE_INKS = MATRIX + PANE_ROW * 40 + PANE_COL

; a line of the pane, X being 8 times the column
.macro  line    y_
        sta     PANE_BITS + ((y_) / 8) * 320 + ((y_) & 7),x
.endmacro
; the colours of a row, Y being the column
.macro  inks    row_
        sta     PANE_INKS + (row_) * 40,y
.endmacro

        .segment "ZEROPAGE": zeropage
_t_scroll: .res 2               ; bj.scroll_px
_t_lim: .res 1                  ; the first column that is not the track's
_t_glow: .res 1                 ; colours, times 16
_t_wall: .res 1
into:   .res 1                  ; the meeting is f + 2 pixels into its pair
kind:   .res 1
before: .res 1                  ; 16 if the cell before it is high
cell:   .res 1
seen:   .res 1
bits:   .res 1
g_now:  .res 1
wall_at: .res 1                 ; columns from a meeting to its cell's wall
wall_ph: .res 1
new_l:  .res 1                  ; the dots of a pair's halves have moved
new_r:  .res 1
is_l:   .res 1                  ; and are now these
is_r:   .res 1
walls:  .res 1                  ; there are some
walls_was: .res 1
b1:     .res 1
b2:     .res 1
_g_from: .res 1
_g_to:  .res 1
_c_col: .res 1
_c_ph:  .res 1
_c_lip: .res 1
_c_eye: .res 1
_s_x:   .res 1
_s_y:   .res 1
_s_ptr: .res 1
_s_ink: .res 1
_s_n:   .res 1
_s_on:  .res 1
_s_hi:  .res 1

        .segment "LOWBSS"
_tune_flags: .res 1
; what each column has in it now
was_up: .res COLS + 1
was_line: .res COLS + 1
calm:   .res COLS + 1           ; its colour with no upright in it
edge:   .res COLS + 1           ; and at +5V and 0V where the line is not
dots:   .res 2                  ; even columns, and odd
dots_was: .res 2
dots_new: .res 2                ; 1 if they have changed
wall_new: .res COLS + 6         ; from two columns to the left of the pane
wall_was: .res COLS + 6
lim8:   .res 1

        .segment "LOWCODE"

; what is between the lines of a column with no upright in it
        .macro  inner
        line    66
        line    70
        line    78
        line    82
        line    86
        line    94
        line    98
        line    102
        ora     #GRID
        line    74
        line    90
        .endmacro

; column Y, which is the left or the right one of its pair
        .macro  half    ups, lines, moved, dot
        .local  same, bare, done
        ldx     kind
        lda     lines,x
        cmp     was_line,y
        beq     same
        jsr     level
        ldx     kind
same:   lda     ups,x
        cmp     was_up,y
        beq     bare
        jsr     upright
        jmp     done
bare:   tax
        bne     done            ; just the dots, then, if they have moved
        lda     moved
        beq     done
        ldx     col8_lo,y
        lda     dot
        inner
done:
        .endmacro

; void track(void)
_track: lda     _t_lim
        asl     a
        asl     a
        asl     a
        sta     lim8
        lda     #14
        sec
        sbc     _t_scroll
        and     #15
        tax
        and     #7
        sta     into
        tay
        clc
        adc     #7
        and     #7
        sta     wall_ph
        lda     #1              ; five on from the meeting: in the next column
        cpy     #0              ; unless that is right at the start of this one
        bne     :+
        lda     #0
:       sta     wall_at
        txa
        lsr     a
        lsr     a
        lsr     a
        sta     seen            ; 1 if column 0 is the right half of a pair
        tax
        lda     dot_l,y
        sta     is_l
        sta     dots,x
        txa
        eor     #1
        tax
        lda     dot_r,y
        sta     is_r
        sta     dots,x
        lda     _t_scroll       ; the cell after the first pair's meeting
        clc
        adc     #17
        sta     tmp
        lda     _t_scroll+1
        adc     #0
        asl     a
        asl     a
        asl     a
        asl     a
        sta     cell
        lda     tmp
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        ora     cell
        sta     cell

; the grid above and below, which is the same whatever the track does
        ldy     #1
@grid:  lda     #0
        sta     dots_new,y
        lda     dots,y
        cmp     dots_was,y
        beq     @same
        sta     dots_was,y
        sta     g_now
        lda     #1
        sta     dots_new,y
        ldx     col8_lo,y
@col:   lda     g_now
        line    18
        line    22
        line    30
        line    34
        line    38
        line    46
        line    50
        line    54
        line    114
        line    118
        ora     #GRID
        line    26
        line    42
        txa
        clc
        adc     #16
        tax
        cpx     lim8
        bcc     @col
@same:  dey
        bpl     @grid

        ldx     seen            ; the right halves are the even columns, then
        lda     dots_new,x
        sta     new_l
        lda     dots_new+1
        cpx     #0
        beq     :+
        lda     dots_new
:       sta     new_r

; the cell that column 0 starts in, and its wall
        ldx     cell
        dex
        stx     cell
        ldy     #<-2            ; as if its meeting were a pair to the left
        lda     seen
        beq     :+
        iny
:       lda     _bj,x
        and     #CELL_WALL
        beq     :+
        jsr     note
:       ldx     cell
        lda     _bj,x
        and     #CELL_HIGH
        asl     a
        asl     a
        asl     a
        sta     tmp
        asl     a
        sta     before
        ldy     #0
        lda     seen
        beq     @pairs
        txa                     ; column 0 has the end of the pair before
        beq     :+              ; there is nothing before cell 0
        lda     _bj-1,x
        and     #CELL_HIGH
        asl     a
        asl     a
        asl     a
        asl     a
        jmp     @first
:       lda     before
@first: ora     tmp
        ora     into
        sta     kind
        inc     cell
        jmp     on_right
@pairs: inc     cell

on_pair: ldx     cell
        lda     _bj,x
        sta     seen
        and     #CELL_HIGH
        asl     a
        asl     a
        asl     a
        sta     tmp
        ora     before
        ora     into
        sta     kind
        asl     tmp
        lda     tmp
        sta     before
        lda     seen
        and     #CELL_WALL
        beq     :+
        jsr     note
:       inc     cell
        half    up_l, line_l, new_l, is_l
        iny
        cpy     _t_lim
        jcs     on_walls
on_right: half    up_r, line_r, new_r, is_r
        iny
        cpy     _t_lim
        jcc     on_pair

on_walls: lda     walls
        ora     walls_was
        beq     @done
        lda     walls
        sta     walls_was
        lda     #0
        sta     walls
        ldy     #0
@wall:  lda     wall_new+2,y
        beq     @gone
        jsr     brick
        jmp     @on
@gone:  lda     wall_was+2,y
        beq     @on
        jsr     clear
@on:    iny
        cpy     _t_lim
        bcc     @wall
        ldx     #COLS + 5
:       lda     wall_new,x
        sta     wall_was,x
        lda     #0
        sta     wall_new,x
        dex
        bpl     :-
@done:  rts

; Column Y has this much of the line at +5V, and the rest of it at 0V. For the
; colours: where there is no line there can still be a ghost of one.
level:  sta     was_line,y
        sta     bits
        tax
        beq     :+
        lda     _t_glow
        bne     :++
:       lda     edge,y
:       inks    HIGH_Y / 8
        inx
        beq     :+
        lda     _t_glow
        bne     :++
:       lda     edge,y
:       inks    LOW_Y / 8
        ldx     col8_lo,y
        lda     bits
        line    HIGH_Y
        line    HIGH_Y + 1
        line    HIGH_Y + 2
        eor     #$FF
        line    LOW_Y
        line    LOW_Y + 1
        line    LOW_Y + 2
        rts

; Column Y has this in it from one line down to the other
upright:
        sta     bits
        tax
        beq     @none
        lda     was_up,y
        bne     @lit
        lda     _t_glow
        jmp     @ink
@none:  lda     calm,y
@ink:   .repeat 5, i
        inks    8 + i
        .endrepeat
@lit:   lda     bits
        sta     was_up,y
        ldx     col8_lo,y
        .repeat LOW_Y - HIGH_Y - 3, i
        .if i <> 74 - HIGH_Y - 3 .and i <> 90 - HIGH_Y - 3
        line    HIGH_Y + 3 + i
        .endif
        .endrepeat
        ora     #GRID
        line    74
        line    90
        lda     bits
        beq     dot_it
        rts

; the dots of column Y, which had an upright in it
dot_it: tya
        and     #1
        tax
        lda     dots,x
        ldx     col8_lo,y
        inner
        rts

; The cell has a wall: 1 if it is one block high, and 2 if it is two; and 128
; for the right one of its two columns. Y is its meeting's column.
note:   sty     col
        lda     cell
        and     #7
        tax
        lda     bit_of,x
        sta     tmp
        lda     cell
        lsr     a
        lsr     a
        lsr     a
        tax
        lda     _bj + TALL,x
        and     tmp
        beq     :+
        lda     #1
:       clc
        adc     #1
        sta     tmp
        lda     col
        clc
        adc     wall_at
        tax
        inx
        inx
        lda     tmp
        sta     wall_new,x
        ora     #$80
        sta     wall_new+1,x
        sta     walls           ; not 0
        rts

        .macro  course  top
        lda     b1
        line    top
        line    top + 1
        line    top + 2
        line    top + 8
        line    top + 9
        line    top + 10
        lda     b2
        line    top + 4
        line    top + 5
        line    top + 6
        line    top + 12
        line    top + 13
        lda     #0
        line    top + 3
        line    top + 7
        line    top + 11
        .endmacro

; column Y has a piece of a wall in it, A
brick:  sta     bits
        asl     a
        lda     wall_ph
        bcc     :+
        adc     #7              ; and the carry
:       tax
        lda     brick1,x
        sta     b1
        lda     brick2,x
        sta     b2
        ldx     col8_lo,y
        course  HIGH_Y - 14
        lda     _t_wall
        inks    5
        inks    6
        lda     bits
        and     #2
        beq     @low
        course  HIGH_Y - 28
        lda     _t_wall
        inks    3
        inks    4
        rts
@low:   lda     wall_was+2,y    ; it has lost its upper one, then
        and     #2
        bne     clear_top
        rts

; what a wall leaves behind it in column Y
clear:  sta     bits
        tya
        and     #1
        tax
        lda     dots,x
        sta     g_now
        ldx     col8_lo,y
        lda     #0
        line    44
        line    45
        line    47
        line    48
        line    49
        line    51
        line    52
        line    53
        line    55
        line    56
        line    57
        lda     g_now
        line    46
        line    50
        line    54
        lda     calm,y
        inks    5
        inks    6
        lda     bits
        and     #2
        bne     clear_top
        rts
clear_top:
        tya
        and     #1
        tax
        lda     dots,x
        sta     g_now
        ldx     col8_lo,y
        lda     #0
        line    31
        line    32
        line    33
        line    35
        line    36
        line    37
        line    39
        line    40
        line    41
        line    43
        lda     g_now
        line    30
        line    34
        line    38
        ora     #GRID
        line    42
        lda     calm,y
        inks    3
        inks    4
        rts

; void track_reset(void): an empty pane, and nothing known of what is in it
_track_reset:
        lda     #18
        sta     row
@row:   ldx     row
        lda     bits_lo + PANE_ROW,x
        clc
        adc     #PANE_COL * 8
        sta     dst
        lda     bits_hi + PANE_ROW,x
        adc     #0
        sta     dst+1
        lda     #0
        ldy     #COLS * 8 - 1
:       sta     (dst),y
        dey
        cpy     #$FF
        bne     :-
        lda     ink_lo + PANE_ROW,x
        clc
        adc     #PANE_COL
        sta     mat
        lda     ink_hi + PANE_ROW,x
        adc     #0
        sta     mat+1
        lda     #$B0
        cpx     #HIGH_Y / 8
        bcc     :+
        cpx     #LOW_Y / 8 + 1
        bcs     :+
        lda     _t_glow
:       ldy     #COLS - 1
:       sta     (mat),y
        dey
        bpl     :-
        dec     row
        bpl     @row
        ldx     #COLS
:       lda     #$FF            ; nothing is ever like these
        sta     was_up,x
        lda     #$5A
        sta     was_line,x
        lda     #$B0
        sta     calm,x
        lda     _t_glow
        sta     edge,x
        dex
        bpl     :-
        stx     dots_was
        stx     dots_was+1
        stx     core_col
        ldx     #COLS + 5
        lda     #0
        sta     walls
        sta     walls_was
:       sta     wall_new,x
        sta     wall_was,x
        dex
        bpl     :-
        lda     #COLS
        sta     core_in
        ldx     #GAUGES - 1
        lda     #$FF
:       sta     gauge_was,x
        sta     gauge_ink,x
        dex
        bpl     :-
        rts

; void track_inks(void): all its colours again, for t_glow and t_calm
_track_inks:
        ldy     #0
@col:   lda     was_up,y
        beq     :+
        lda     _t_glow
        bne     :++
:       lda     calm,y
:       .repeat 5, i
        inks    8 + i
        .endrepeat
        ldx     was_line,y
        beq     :+
        lda     _t_glow
        bne     :++
:       lda     edge,y
:       inks    HIGH_Y / 8
        inx
        beq     :+
        lda     _t_glow
        bne     :++
:       lda     edge,y
:       inks    LOW_Y / 8
        iny
        cpy     _t_lim
        bcc     @col
        rts

; void ghosts(void): from column g_from up to g_to, dots where the track is
; about to be; and none in the others, where there may have been some
_ghosts:
        ldx     into
        lda     ghost_at,x
        sta     bits
        ldy     #0
@col:   ldx     col8_lo,y
        lda     was_line,y
        cpy     _g_from
        bcc     @plain
        cpy     _g_to
        bcs     @plain
        ora     bits
        line    HIGH_Y
        lda     was_line,y
        eor     #$FF
        ora     bits
        line    LOW_Y
        iny
        cpy     _t_lim
        bcc     @col
        rts
@plain: line    HIGH_Y
        eor     #$FF
        line    LOW_Y
        iny
        cpy     _t_lim
        bcc     @col
        rts

; --- their system core ------------------------------------------------------

; It is a face eight wide and then blue, with four bus lines of its own and an
; eye. Rows 4 to 7 of it are nothing but blue, and in the foreground, so that
; the runner is behind them on the way in; and so are the lips of the socket.
CORE_ROWS = 16
EYE_COL = 2                     ; from the face
EYE_ROW = 9
EYE_COLS = 6
EYE_ROWS = 5
BLUE = 6
LBLUE = 14

        .segment "LOWBSS"
core_col: .res 1                ; where it was
core_in: .res 1                 ; from here on it is all there
        .segment "LOWCODE"

; void core(void): c_col and c_ph are where its face is, c_lip the colour of the
; socket's lips, times 16, and c_eye which of three colours the eye has
_core:  lda     _c_col
        cmp     core_col
        bne     :+
        jmp     @face
:       sta     core_col
; its inside, as far as that is new
        clc
        adc     #2
        tay
        sta     tmp
@fill:  cpy     core_in
        jcs     @filled
        ldx     col8_lo,y
        lda     #0
        .repeat 4 * 8, i
        .if i <> 12 .and i <> 28
        line    i
        .endif
        .endrepeat
        .repeat 8 * 8, i
        .if i <> 4 .and i <> 52
        line    64 + i
        .endif
        .endrepeat
        lda     #$FF
        line    12
        line    28
        .repeat 4 * 8, i
        line    32 + i
        .endrepeat
        line    68
        line    116
        lda     #LBLUE << 4 | BLUE
        .repeat 4, i
        inks    i
        .endrepeat
        .repeat 8, i
        inks    8 + i
        .endrepeat
        lda     #BLUE << 4 | BLUE
        .repeat 4, i
        inks    4 + i
        .endrepeat
        iny
        jmp     @fill
@filled:
        lda     tmp
        cmp     core_in
        bcs     :+
        sta     core_in
; what the eye leaves
:       lda     _c_col
        clc
        adc     #EYE_COL + EYE_COLS
        tay
        cpy     #COLS
        jcs     @faced
        ldx     col8_lo,y
        lda     #0
        .repeat EYE_ROWS * 8, i
        line    EYE_ROW * 8 + i
        .endrepeat
        lda     #LBLUE << 4 | BLUE
        .repeat EYE_ROWS, i
        inks    EYE_ROW + i
        .endrepeat
@faced: ldy     _c_col          ; and the face's own colours
        lda     #LBLUE << 4
        .repeat 4, i
        inks    i
        .endrepeat
        .repeat 8, i
        inks    8 + i
        .endrepeat
        lda     #0
        inks    5
        inks    6
        iny
        cpy     #COLS
        bcs     @face
        lda     #BLUE << 4 | LBLUE
        .repeat 4, i
        inks    i
        .endrepeat
        .repeat 8, i
        inks    8 + i
        .endrepeat
        lda     #BLUE << 4
        inks    5
        inks    6

; the face, every time
@face:  ldy     _c_col
        lda     _c_lip
        inks    4
        inks    7
        ldx     _c_ph
        lda     from,x
        sta     bits
        ldx     col8_lo,y
        .repeat 5 * 8, i
        line    i
        .endrepeat
        .repeat 9 * 8, i
        .if i < 2 .or i > 4
        line    56 + i
        .endif
        .endrepeat
        lda     #0
        .repeat 16, i
        line    40 + i
        .endrepeat
        lda     #$FF            ; the track runs into it
        line    58
        line    59
        line    60
        iny
        cpy     #COLS
        jcs     @done
        lda     _c_lip
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        ora     #BLUE << 4
        inks    4
        inks    7
        ldx     col8_lo,y
        lda     bits
        .repeat CORE_ROWS * 8, i
        line    i
        .endrepeat

; the lights on its bus lines
        ldx     _c_ph
        lda     node_0,x
        sta     b1
        lda     node_1,x
        sta     b2
        ldx     col8_lo+1,y
@nodes: cpx     #COLS * 8
        bcs     @eye
        lda     b1
        .repeat 2, i
        line    11 + i * 2
        line    27 + i * 2
        line    67 + i * 2
        line    115 + i * 2
        .endrepeat
        lda     b1              ; the other one next time
        ldy     b2
        sty     b1
        sta     b2
        txa
        clc
        adc     #8
        tax
        bne     @nodes
@done:  rts

; and the eye
@eye:   lda     #0
        sta     src
        lda     #>eye_bits
        clc
        adc     _c_ph
        sta     src+1
        lda     _c_col
        clc
        adc     #EYE_COL
        sta     col
        lda     #EYE_COLS
        sta     left
        ldy     #0
@lash:  ldx     col
        cpx     #COLS
        jcs     @lid
        lda     col8_lo,x
        tax
        .repeat EYE_ROWS * 8, i
        lda     (src),y
        line    EYE_ROW * 8 + i
        iny
        .endrepeat
        inc     col
        dec     left
        jne     @lash
@lid:   lda     _c_ph           ; 32 colours to each of the eight
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        tax
        ldy     _c_eye
        lda     eye_lo,y
        sta     src
        lda     eye_hi,y
        sta     src+1
        txa
        tay
        lda     _c_col
        clc
        adc     #EYE_COL
        tax
        lda     #EYE_COLS
        sta     left
@iris:  cpx     #COLS
        bcs     @out
        .repeat EYE_ROWS, i
        lda     (src),y
        sta     PANE_INKS + (EYE_ROW + i) * 40,x
        iny
        .endrepeat
        inx
        dec     left
        bne     @iris
@out:   rts

        .segment "LOWDATA"
from:   .byte   $FF, $7F, $3F, $1F, $0F, $07, $03, $01
bit_of: .byte   1, 2, 4, 8, 16, 32, 64, 128
eye_lo: .byte   <eye_ink0, <eye_ink1, <eye_ink2
eye_hi: .byte   >eye_ink0, >eye_ink1, >eye_ink2
        .segment "LOWCODE"

; --- sprites ----------------------------------------------------------------

; void sprite(void): the next of them, at s_x and s_y in the pane. This is
; written where the VIC reads it, for it is not reading then.
_sprite:
        ldx     _s_n
        txa
        asl     a
        tay
        lda     _s_x
        clc
        adc     #24 + PANE_COL * 8
        sta     $D000,y
        bcc     :+
        lda     bit_of,x
        ora     _s_hi
        sta     _s_hi
:       lda     _s_y
        clc
        adc     #50 + PANE_ROW * 8
        sta     $D001,y
        lda     _s_ptr
        sta     MATRIX + $3F8,x
        lda     _s_ink
        sta     $D027,x
        lda     bit_of,x
        ora     _s_on
        sta     _s_on
        inc     _s_n
        rts

; --- gauges -----------------------------------------------------------------

; Cells of a gauge are kept from g_at in gauge_was, and its colour: only the
; ones that have changed are drawn.
GAUGES = 24
        .segment "LOWBSS"
_g_row: .res 1                  ; of the screen
_g_col: .res 1
_g_n:   .res 1                  ; cells
_g_val: .res 1                  ; pixels
_g_ink: .res 1
_g_at:  .res 1
gauge_was: .res GAUGES
gauge_ink: .res GAUGES
        .segment "LOWCODE"
; void gauge(void)
_gauge: lda     _g_row
        sta     _at_row
        lda     _g_col
        sta     _at_col
        lda     _g_n
        sta     left
@cell:  ldy     _g_val
        lda     #0
        cpy     #8
        bcc     :+
        tya
        sbc     #8
        ldy     #8
:       sta     _g_val
        lda     full,y
        ldx     _g_at
        cmp     gauge_was,x
        bne     @draw
        ldy     _g_ink
        tya
        cmp     gauge_ink,x
        beq     @next
        lda     gauge_was,x
@draw:  sta     gauge_was,x
        sta     bits
        lda     _g_ink
        sta     gauge_ink,x
        jsr     aim
        ldy     _at_col
        lda     _g_ink
        sta     (mat),y
        lda     bits
        ldy     #2
:       sta     (dst),y
        iny
        cpy     #6
        bne     :-
        lda     #$FF
        sta     (dst),y
        ldy     #1
        sta     (dst),y
@next:  inc     _g_at
        inc     _at_col
        dec     left
        bne     @cell
        rts

        .segment "LOWDATA"
full:   .byte   $00, $80, $C0, $E0, $F0, $F8, $FC, $FE, $FF
