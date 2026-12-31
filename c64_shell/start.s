; The start of the program, the one interrupt, and the pager.
;
; Memory:
;   $0334  variables
;   $0400  colours of the picture being drawn      $0800  this program
;   $5C00  colours of the picture on show          $6000  its bitmap
;   $7F40  three sprites (five more are at $5AC0)
;   $8000  pages of code, from the REU             $C000  bitmap being drawn
;   $E000  variables
; The KERNAL is switched out except for disk work, and the I/O is switched out
; wherever the bitmap under it is touched.

        .setcpu "6502"
        .smart  on
        .export __STARTUP__ : absolute = 1
        .export farcall, farcall_s, farcall_t, cur_page
        .export _ticks, _key_queue, _key_in, _keys_down, _stick_down
        .export _irq_start, _irq_stop, _reu_get, _reu_put, _reu_size_ok
        .export _is_pal, _turbo_on, _turbo_off, _show, _mute
        .import _main, _load_pages, _sid_audio_tick, _sid_regs, _sid_flags
        .import __BSS_RUN__, __BSS_SIZE__, __HIBSS_RUN__, __HIBSS_SIZE__
        .import _gfx_drawn, drawn_from, drawn_to, drawn_wide, col_lo, col_hi
        .export _spr_on, _spr_hi, _spr_big, _spr_x, _spr_y, _spr_ink
        .export _spr_key, _spr_bar, _spr_multi, _spr_wide, _spr_show, _reu_at
        .import __STACK_TOP__
        .import __TAPE_RUN__, __TAPE_SIZE__
        .importzp c_sp, sreg, ptr1, ptr2, ptr3

ZP_KEEP = 26                    ; what cc65 keeps on the zero page
IRQ_STACK = $03FC               ; the tape buffer: the tick uses very little
NO_SLOT = 0

        .segment "ZEROPAGE": zeropage
fa:     .res 1
fx:     .res 1
fy:     .res 1
fp:     .res 2
fv:     .res 2
cur_page: .res 1
lp:     .res 1
tmp_n:  .res 1
from:   .res 2
to:     .res 2
page_at:   .res 1               ; about the page coming in, from the REU: where
page_from: .res 2               ; in the window it goes, where it is in there,
page_len:  .res 2               ; and how long it is

        .segment "LOADADDR"
        .word   $0801
        .segment "BASIC"
        .word   @next
        .word   64
        .byte   $9E, "2061", 0
@next:  .word   0

        .segment "STARTUP"
        sei
        cld
        ldx     #$FF
        txs
        lda     #$7F
        sta     $DC0D
        sta     $DD0D
        lda     $DC0D
        lda     $DD0D
        lda     #<handler
        sta     $FFFE
        lda     #>handler
        sta     $FFFF
        lda     #<ignore        ; the RESTORE key
        sta     $FFFA
        sta     $FFFC
        lda     #>ignore
        sta     $FFFB
        sta     $FFFD
        lda     #$35
        sta     $01
        lda     #<__HIBSS_RUN__
        ldx     #>__HIBSS_RUN__
        ldy     #<__HIBSS_SIZE__
        sty     ptr2
        ldy     #>__HIBSS_SIZE__
        jsr     clear
        lda     $02A6           ; the KERNAL worked it out at reset
        sta     pal
        inc     loaded          ; page 0 is the program itself
        lda     #0
        sta     cur_page
        lda     #<__STACK_TOP__
        sta     c_sp
        lda     #>__STACK_TOP__
        sta     c_sp+1
        jsr     _turbo_on
        jsr     _load_pages     ; it lies where the variables will be
        lda     #1
        sta     mirror
        jsr     _turbo_on
        lda     #<__BSS_RUN__
        ldx     #>__BSS_RUN__
        ldy     #<__BSS_SIZE__
        sty     ptr2
        ldy     #>__BSS_SIZE__
        jsr     clear
        lda     #<__TAPE_RUN__
        ldx     #>__TAPE_RUN__
        ldy     #<__TAPE_SIZE__
        sty     ptr2
        ldy     #>__TAPE_SIZE__
        jsr     clear
        jsr     _main
@halt:  jmp     @halt

; A/X the start, Y the pages, ptr2 the bytes over.
clear:  sta     ptr1
        stx     ptr1+1
        tya
        tax
        lda     #0
        tay
        cpx     #0
        beq     @rest
@page:  sta     (ptr1),y
        iny
        bne     @page
        inc     ptr1+1
        dex
        bne     @page
@rest:  cpy     ptr2
        beq     @done
        sta     (ptr1),y
        iny
        bne     @rest
@done:  rts

        .segment "DATA"
mirror: .byte   3               ; $D077 is all of it, $D075 the picture

        .segment "HIBSS"
pal:    .res 1
loaded: .res 256                ; by page: is it in the window
owner:  .res 64                 ; by 256 bytes of window: whose they are
_ticks: .res 1
_key_queue: .res 16
_key_in: .res 1
_keys_down: .res 8
keys_new: .res 8
_stick_down: .res 1
_mute:  .res 1
beat:   .res 1
held:   .res 1                  ; the key that repeats, and for how long
held_for: .res 1
zp_save: .res ZP_KEEP
RINGS = 8
RING_LEN = 44
rings:  .res RINGS * RING_LEN
ring:   .res 1
texts:  .res 256                ; what farcall_t copied, up to texts_at
texts_at: .res 1

; --- the pager --------------------------------------------------------------

        .segment "CODE"

; A function in another page is called through   jsr farcall
;                                               .byte page
;                                               .addr function
; It passes A, X, Y and sreg through both ways, and makes sure that whoever
; is waiting for the answer is still in memory when it comes.
farcall:
        sta     fa
        stx     fx
        sty     fy
        pla
        sta     fp
        pla
        sta     fp+1
        lda     cur_page
        pha
        jsr     enter
        sta     fa
        stx     fx
back:   pla
        sta     cur_page
        tay
        lda     loaded,y
        bne     @in
        jsr     load
@in:    ldx     fx
        lda     fa
        rts

; The same for a function that returns a string, which would go with its page:
; the caller gets a copy.
farcall_s:
        sta     fa
        stx     fx
        sty     fy
        pla
        sta     fp
        pla
        sta     fp+1
        lda     cur_page
        pha
        jsr     enter
        sta     fa
        stx     fx
        cpx     #0              ; no string at all
        beq     back
        cpx     #$80            ; one that stays put
        bcc     back
        cpx     #$C0
        bcs     back
        sta     from
        stx     from+1
        ldy     ring
        iny
        cpy     #RINGS
        bcc     :+
        ldy     #0
:       sty     ring
        lda     ring_lo,y
        sta     to
        sta     fa
        lda     ring_hi,y
        sta     to+1
        sta     fx
        ldy     #0
@copy:  lda     (from),y
        sta     (to),y
        beq     back
        iny
        cpy     #RING_LEN-1
        bcc     @copy
        lda     #0
        sta     (to),y
        beq     back

; The same for a function that is given strings, which could be on the caller's
; page and gone with it. After the address: how many, and where each is on the
; C stack, or 255 for the one in A and X. The copies last until it returns.
farcall_t:
        sta     fa
        stx     fx
        sty     fy
        pla
        sta     fp
        pla
        sta     fp+1
        lda     texts_at
        pha
        lda     cur_page
        pha
        ldy     #4
        lda     (fp),y
        sta     tmp_n
@each:  iny
        tya
        pha
        lda     (fp),y
        bmi     @last
        tay
        lda     (c_sp),y
        sta     from
        iny
        lda     (c_sp),y
        jsr     @copy
        bcs     @next
        sta     (c_sp),y
        dey
        lda     to
        sta     (c_sp),y
        bcc     @next
@last:  lda     fa
        sta     from
        lda     fx
        jsr     @copy
        bcs     @next
        sta     fx
        lda     to
        sta     fa
@next:  pla
        tay
        dec     tmp_n
        bne     @each
        jsr     enter
        sta     fa
        stx     fx
        pla
        tax
        pla
        sta     texts_at
        txa
        pha
        jmp     back
; The string at from and A: carry set if it can stay, or its copy at to and A.
@copy:  cmp     #$80
        bcc     @stay
        cmp     #$C0
        bcs     @done
        sta     from+1
        tya
        pha
        ldx     texts_at
        txa
        clc
        adc     #<texts
        sta     to
        lda     #0
        adc     #>texts
        sta     to+1
        ldy     #0
@byte:  lda     (from),y
        sta     texts,x
        beq     @end
        iny
        inx
        bne     @byte
        dex                     ; full: what is left of it is lost
        lda     #0
        sta     texts,x
        dex
@end:   inx
        stx     texts_at
        pla
        tay
        lda     to+1
        clc
@done:  rts
@stay:  sec
        rts

        .segment "RODATA"
ring_lo:
        .repeat RINGS, i
        .byte   <(rings + i * RING_LEN)
        .endrepeat
ring_hi:
        .repeat RINGS, i
        .byte   >(rings + i * RING_LEN)
        .endrepeat
        .segment "CODE"

enter:  ldy     #3
        lda     (fp),y
        sta     fv+1
        dey
        lda     (fp),y
        sta     fv
        dey
        lda     (fp),y
        sta     cur_page
        tay
        lda     loaded,y
        bne     @in
        jsr     load
@in:    ldy     fy
        ldx     fx
        lda     fa
        jmp     (fv)

; Bring page Y in. What there is to know about each lies in the REU, 8 bytes
; apiece from 256 on (see image() in pager.py): it is not missed until now.
load:   sty     lp
        lda     #0
        sta     $DF03
        sta     $DF06
        sta     $DF08
        sta     $DF09
        sta     $DF0A
        lda     #<page_at
        sta     $DF02
        lda     #5
        sta     $DF07
        tya
        asl     a
        asl     a
        asl     a
        sta     $DF04
        tya
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        clc
        adc     #1
        sta     $DF05
        lda     #$91            ; REU to C64, now
        sta     $D07A           ; a SuperCPU has to slow down for the DMA
        sta     $DF01
        sta     $D07B
        ldx     page_len+1      ; how much of the window it takes
        inx
        stx     tmp_n
        lda     page_at
        sec
        sbc     #$80
        tax
@evict: ldy     owner,x
        beq     @free
        lda     #0
        sta     loaded,y
@free:  lda     lp
        sta     owner,x
        inx
        dec     tmp_n
        bne     @evict
        ldy     lp
        lda     #1
        sta     loaded,y
        sta     $D07A
        lda     #0
        sta     $DF02
        sta     $DF04
        lda     page_at
        sta     $DF03
        lda     page_from
        sta     $DF05
        lda     page_from+1
        sta     $DF06
        lda     page_len
        sta     $DF07
        lda     page_len+1
        sta     $DF08
        lda     #$91
        sta     $DF01
        sta     $D07B
        rts

; void reu_get(void *to, unsigned from_page, unsigned len): from_page counts
; 256 bytes, and reu_at is how far into it. And the other way.
        .import popax
_reu_put:
        ldy     #$90
        .byte   $2C
_reu_get:
        ldy     #$91
        sty     @mode+1
        sta     $DF07
        stx     $DF08
        jsr     popax
        sta     $DF05
        stx     $DF06
        jsr     popax
        sta     $DF02
        stx     $DF03
        lda     _reu_at
        sta     $DF04
        lda     #0
        sta     $DF09
        sta     $DF0A
        sta     $D07A
@mode:  lda     #$91
        sta     $DF01
        sta     $D07B
        rts

; --- speed ------------------------------------------------------------------

; The Ultimate's turbo register, with its bad lines off, and the SuperCPU's
; switches: while the pages load everything it stores goes out to the slow
; memory, where the REU can see it, and from then on only the picture's 16K. On
; anything else these addresses do nothing.
_turbo_on:
        lda     #$8F
        sta     $D031
        sta     $D07E
        ldx     mirror
        sta     $D074,x
        sta     $D07F
        sta     $D07B
        rts
_turbo_off:
        lda     #0
        sta     $D031
        sta     $D07A
        rts

_is_pal:
        lda     pal
        ldx     #0
        rts

; --- the picture ------------------------------------------------------------

; void show(void): bring the picture on show up to date. Only what changed is
; written, since that memory is slow; and only where something was drawn is it
; compared: gfx64.s keeps the rows of cells, and whether it was all in the pane.
SHOWN = 11                      ; bytes to a row of the loop below
_show:  lda     _gfx_drawn
        bne     :+
        jmp     _spr_show
:       lda     #0
        sta     _gfx_drawn
        lda     $01
        pha
        lda     #$34
        sta     $01
        ldx     #8              ; columns 1 to 26, or
        lda     #216
        bit     drawn_wide
        bpl     :+
        ldx     #0              ; 0 to 31, and then the last eight
        txa
:       sta     bits_end
        jsr     compare
        bit     drawn_wide
        bpl     :+
        lda     #1
        jsr     shift_rows
        ldx     #64
        stx     bits_end
        ldx     #0
        jsr     compare
        lda     #<-1
        jsr     shift_rows
:
        ldx     drawn_from      ; the colours
@color: lda     col_lo,x
        sta     ptr1
        sta     ptr2
        lda     col_hi,x
        sta     ptr1+1
        ora     #$58            ; $0400 and $5C00
        sta     ptr2+1
        ldy     #26
        bit     drawn_wide
        bpl     :+
        ldy     #39
:       lda     (ptr1),y
        cmp     (ptr2),y
        beq     :+
        sta     (ptr2),y
:       dey
        bpl     :--
        inx
        cpx     drawn_to
        bcc     @color
        beq     @color
        lda     #25
        sta     drawn_from
        lda     #0
        sta     drawn_to
        sta     drawn_wide
        pla
        sta     $01
        jmp     _spr_show

; The rows that were drawn on, from byte X of each up to bits_end. The row after
; the last of them is made a jump out of the loop for as long as it takes.
compare:
        ldy     drawn_to
        iny
        jsr     row_at
        ldy     #2
:       lda     (ptr1),y
        sta     kept_code,y
        lda     show_end,y
        sta     (ptr1),y
        dey
        bpl     :-
        lda     ptr1
        sta     ptr2
        lda     ptr1+1
        sta     ptr2+1
        ldy     drawn_from
        jsr     row_at
        jsr     @run
        ldy     #2
:       lda     kept_code,y
        sta     (ptr2),y
        dey
        bpl     :-
        rts
@run:   jmp     (ptr1)

; Where the loop has row Y.
row_at: lda     #<show_rows
        sta     ptr1
        lda     #>show_rows
        sta     ptr1+1
        bne     @next
@add:   clc
        lda     ptr1
        adc     #SHOWN
        sta     ptr1
        bcc     @next
        inc     ptr1+1
@next:  dey
        bpl     @add
        rts

; Move what the loop looks at by A times 256 bytes.
shift_rows:
        sta     kept_code
        ldy     #0
        jsr     row_at
        ldx     #25
@row:   ldy     #2              ; the high bytes of its three addresses
        jsr     @one
        ldy     #5
        jsr     @one
        ldy     #10
        jsr     @one
        clc
        lda     ptr1
        adc     #SHOWN
        sta     ptr1
        bcc     :+
        inc     ptr1+1
:       dex
        bne     @row
        rts
@one:   clc
        lda     (ptr1),y
        adc     kept_code
        sta     (ptr1),y
        rts

show_rows:
        .repeat 25, i
        lda     $C000 + i * 320,x
        cmp     $6000 + i * 320,x
        beq     :+
        sta     $6000 + i * 320,x
:
        .endrepeat
show_end:
        jmp     show_next
show_next:
        inx
        cpx     bits_end
        beq     :+
        jmp     (ptr1)
:       rts

; void spr_show(void): put the eight sprites where they are said to be.
_spr_show:
        lda     _spr_multi
        sta     $D01C
        lda     _spr_big
        sta     $D017
        ora     _spr_wide
        sta     $D01D
        lda     _spr_hi
        sta     $D010
        ldx     #7
        ldy     #14
:       lda     _spr_x,x
        sta     $D000,y
        lda     _spr_y,x
        sta     $D001,y
        lda     _spr_ink,x
        sta     $D027,x
        dey
        dey
        dex
        bpl     :-
        lda     _spr_on
        sta     $D015
        rts

        .segment "HIBSS"        ; show() runs before the others are there
bits_end: .res 1
kept_code: .res 3
_spr_on: .res 1
_spr_hi: .res 1
_spr_big: .res 1
_spr_multi: .res 1
_spr_wide: .res 1
_reu_at: .res 1
_spr_x: .res 8
_spr_y: .res 8
_spr_ink: .res 8
_spr_key: .res 8
_spr_bar: .res 8
        .segment "CODE"

        .segment "INIT"
; uint8_t reu_size_ok(void): is there an REU, and does it go past 512K?
_reu_size_ok:
        ldx     #7              ; the pages may be in there already
        lda     #$91
        jsr     @go
        lda     spot
        sta     was
        lda     #$5A
        sta     spot
        ldx     #15             ; a mark near 1M, past all that is kept ...
        jsr     @poke
        lda     #$A5
        sta     spot
        ldx     #7              ; ... that one near 512K must not touch
        jsr     @poke
        lda     #0
        sta     spot
        ldx     #15
        lda     #$91
        jsr     @go
        lda     spot
        pha
        lda     was
        sta     spot
        ldx     #7
        jsr     @poke
        pla
        ldx     #0
        cmp     #$5A
        beq     :+
        txa
        rts
:       lda     #1
        rts
@poke:  lda     #$90
@go:    pha
        lda     #<spot
        sta     $DF02
        lda     #>spot
        sta     $DF03
        lda     #$00
        sta     $DF04
        sta     $DF09
        sta     $DF0A
        sta     $DF08
        lda     #$FF
        sta     $DF05
        stx     $DF06
        lda     #1
        sta     $DF07
        sta     $D07A
        pla
        sta     $DF01
        sta     $D07B
        rts
spot:   .byte   0
was:    .byte   0

        .segment "CODE"

; --- the interrupt ----------------------------------------------------------

; Sixty times a second whatever the television, as on the PC; the music goes
; fifty times.
_irq_start:
        sei
        lda     #$7F
        sta     $DC0D
        lda     $DC0D
        ldx     #<17044
        ldy     #>17044
        lda     pal
        beq     :+
        ldx     #<16420
        ldy     #>16420
:       stx     $DC04
        sty     $DC05
        lda     #$81
        sta     $DC0D
        lda     #$11
        sta     $DC0E
        lda     #$FF
        sta     $DC02
        lda     #0
        sta     $DC03
        cli
        rts

_irq_stop:
        sei
        lda     #$7F
        sta     $DC0D
        lda     $DC0D
        cli
        rts

handler:
        pha
        txa
        pha
        tya
        pha
        lda     $01
        pha
        lda     #$35
        sta     $01
        lda     $DC0D
        cld
        inc     _ticks
        jsr     keyboard
        inc     beat
        lda     beat
        cmp     #6
        bcc     @music
        lda     #0
        sta     beat
        beq     @done
@music: ldx     #ZP_KEEP-1
@save:  lda     c_sp,x
        sta     zp_save,x
        dex
        bpl     @save
        lda     #<IRQ_STACK
        sta     c_sp
        lda     #>IRQ_STACK
        sta     c_sp+1
        lda     _sid_flags
        jsr     _sid_audio_tick
        ldx     #ZP_KEEP-1
@load:  lda     zp_save,x
        sta     c_sp,x
        dex
        bpl     @load
        ldx     #24
        lda     _mute
        bne     @quiet
@sid:   lda     _sid_regs,x
        sta     $D400,x
        dex
        bpl     @sid
        bmi     @done
@quiet: lda     #0
:       sta     $D400,x
        dex
        bpl     :-
@done:  pla
        sta     $01
        pla
        tay
        pla
        tax
        pla
ignore: rti

; Every key that goes down is queued as column * 8 + row, and the stick's
; directions and button as 64..68. A cursor key, DEL or a direction held down
; is queued again and again.
keyboard:
        lda     #$FF
        sta     $DC00
        lda     $DC00           ; port 2
        eor     #$FF
        and     #$1F
        tay
        ldx     _stick_down
        sty     _stick_down
        txa
        eor     #$FF
        and     _stick_down
        beq     @matrix
        ldx     #64
@bit:   lsr     a
        bcc     @next
        jsr     queue
@next:  inx
        cmp     #0
        bne     @bit
@matrix:
        lda     _stick_down     ; the stick reads as keys too
        bne     @repeat
        lda     #$FE
        ldx     #0
@column:
        sta     $DC00
        pha
:       lda     $DC01
        cmp     $DC01
        bne     :-
        eor     #$FF
        sta     keys_new,x
        pla
        sec
        rol     a
        inx
        cpx     #8
        bne     @column
        lda     #$FF
        sta     $DC00
        ldx     #7
@each:  lda     _keys_down,x
        eor     #$FF
        and     keys_new,x
        beq     @same
        stx     irq_x
        pha
        txa
        asl     a
        asl     a
        asl     a
        tax
        pla
@down:  lsr     a
        bcc     :+
        jsr     queue
:       inx
        cmp     #0
        bne     @down
        ldx     irq_x
@same:  lda     keys_new,x
        sta     _keys_down,x
        dex
        bpl     @each

@repeat:
        lda     held
        cmp     #64
        bcs     @stick
        lsr     a
        lsr     a
        lsr     a
        tax
        lda     held
        and     #7
        tay
        lda     _keys_down,x
        and     bits,y
        jmp     @test
@stick: sbc     #64
        tay
        lda     _stick_down
        and     bits,y
@test:  beq     @up
        inc     held_for
        lda     held_for
        cmp     #24
        bcc     @out
        lda     #18
        sta     held_for
        ldx     held
        cpx     #0              ; DEL
        beq     push
        cpx     #2              ; the cursor keys
        beq     push
        cpx     #7
        beq     push
        cpx     #64
        bcc     @out
        cpx     #68
        bcc     push
@out:   rts
@up:    sta     held_for
        rts

queue:  stx     held
        ldy     #0
        sty     held_for
push:   pha
        ldy     _key_in
        cpy     #16
        bcs     :+
        txa
        sta     _key_queue,y
        inc     _key_in
:       pla
        rts

        .segment "HIBSS"
irq_x:  .res 1
        .segment "RODATA"
bits:   .byte   1, 2, 4, 8, 16, 32, 64, 128
