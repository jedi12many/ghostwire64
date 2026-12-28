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
        .export farcall, farcall_s, cur_page
        .export _ticks, _key_queue, _key_in, _keys_down, _stick_down
        .export _irq_start, _irq_stop, _reu_get, _reu_put, _reu_size_ok
        .export _is_pal, _turbo_on, _turbo_off, _show, _mute
        .import _main, _load_pages, _sid_audio_tick, _sid_regs, _sid_flags
        .import __BSS_RUN__, __BSS_SIZE__, __HIBSS_RUN__, __HIBSS_SIZE__
        .import _gfx_drawn
        .export _body_on, _body_x, _body_y
        .export _spr_on, _spr_hi, _spr_big, _spr_x, _spr_y, _spr_ink
        .export _spr_key, _spr_bar, _spr_multi, _spr_show, _reu_at
        .export _body_bits := $7F40
        .import __STACK_TOP__
        .import __TAPE_RUN__, __TAPE_SIZE__
        .import page_at, page_len_lo, page_len_hi, page_from_lo, page_from_hi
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
tmp_hi: .res 1
from:   .res 2
to:     .res 2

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

; Bring page Y in.
load:   sty     lp
        lda     page_len_hi,y   ; how much of the window it takes
        clc
        adc     #1
        sta     tmp_n
        lda     page_at,y
        sta     tmp_hi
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
        sta     $D07A           ; a SuperCPU has to slow down for the DMA
        lda     #0
        sta     $DF02
        sta     $DF04
        sta     $DF09
        sta     $DF0A
        lda     tmp_hi
        sta     $DF03
        lda     page_from_lo,y
        sta     $DF05
        lda     page_from_hi,y
        sta     $DF06
        lda     page_len_lo,y
        sta     $DF07
        lda     page_len_hi,y
        sta     $DF08
        lda     #$91            ; REU to C64, now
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
; written, since that memory is slow.
_show:  lda     _gfx_drawn
        bne     :+
        rts
:       lda     #0
        sta     _gfx_drawn
        lda     $01
        pha
        lda     #$34
        sta     $01
        ldx     #0
@bits:
        .repeat 31, i
        lda     $C000 + i * 256,x
        cmp     $6000 + i * 256,x
        beq     :+
        sta     $6000 + i * 256,x
:
        .endrepeat
        inx
        beq     @last
        jmp     @bits
@last:  lda     $DF00,x
        cmp     $7F00,x
        beq     :+
        sta     $7F00,x
:       inx
        cpx     #$40
        bne     @last
        ldx     #0
@color:
        .repeat 4, i
        lda     $0400 + i * 250,x
        cmp     $5C00 + i * 250,x
        beq     :+
        sta     $5C00 + i * 250,x
:
        .endrepeat
        inx
        cpx     #250
        bne     @color
        pla
        sta     $01
        lda     _body_on        ; the runner, or the eight others
        beq     @plain
        lda     _body_x
        sta     $D000
        sta     $D002
        lda     _body_y
        sta     $D001
        sta     $D003
        lda     #13             ; light green
        sta     $D027
        lda     #3              ; cyan
        sta     $D028
        sta     $D01C
        sta     $D015
        lda     #0
        sta     $D010
        sta     $D017
        sta     $D01D
        sta     _body_on
        rts
@plain:                         ; and on into

; void spr_show(void): put the eight sprites where they are said to be.
_spr_show:
        lda     _spr_multi
        sta     $D01C
        lda     _spr_big
        sta     $D017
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
_body_on: .res 1
_body_x: .res 1
_body_y: .res 1
_spr_on: .res 1
_spr_hi: .res 1
_spr_big: .res 1
_spr_multi: .res 1
_reu_at: .res 1
_spr_x: .res 8
_spr_y: .res 8
_spr_ink: .res 8
_spr_key: .res 8
_spr_bar: .res 8
        .segment "CODE"

        .segment "INIT"
; uint8_t reu_size_ok(void): is there an REU, and does it go past 256K?
_reu_size_ok:
        ldx     #3              ; the pages may be in there already
        lda     #$91
        jsr     @go
        lda     spot
        sta     was
        lda     #$5A
        sta     spot
        ldx     #7              ; a mark near 512K, past all that is kept ...
        jsr     @poke
        lda     #$A5
        sta     spot
        ldx     #3              ; ... that one near 256K must not touch
        jsr     @poke
        lda     #0
        sta     spot
        ldx     #7
        lda     #$91
        jsr     @go
        lda     spot
        pha
        lda     was
        sta     spot
        ldx     #3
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
