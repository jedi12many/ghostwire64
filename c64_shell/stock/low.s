; What both of the stock machine's games have: the start, the interrupt, the
; controls, the cartridge and words on the screen. Each has its own drawing at
; the end of this: pics.s for the fight, and track.s for the dash (-D DASH).
;
; Memory:
;   $0801  this and what it reads, and then the rest of the program
;   $BE00  cc65's stack
;   $C000  colours of the screen        $C400  sprites, up to $CFFF
;   $E000  the bitmap
; The cartridge lies over $8000 to $9FFF, 8K at a time, but only while this
; reads it: ROM_ON puts BASIC over $A000 as well. The KERNAL stays on, as the
; cartridge needs it to: what is written to the bitmap goes to the memory under
; it, and so nothing here reads the bitmap.

        .setcpu "6502"
        .macpack longbranch
        .export __STARTUP__ : absolute = 1
        .import _main, _sid_audio_tick, _sid_regs, __BSS_RUN__, __BSS_SIZE__
        .import __STACK_TOP__, _font
        .importzp c_sp, ptr1
        .export _ticks, _held, _tapped, _is_pal
        .export _rom_to, _rom_page, _rom_get
        .export _at_row, _at_col, _at_ink, _wipe, _put_text, _put_bits
        .export _leave

ZP_KEEP = 26                    ; what cc65 keeps on the zero page
IRQ_STACK = $03FC
.ifdef DASH
RASTER = 178                    ; under the track: it is drawn from here on
SOUND = 100                     ; and by here that is over
.else
RASTER = 212                    ; under both of them
.endif
MATRIX = $C000
BITMAP = $E000
ROM_ON = $37
ROM_OFF = $36
PANE_COL = 7
PANE_ROW = 2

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
split:  .res 1
owed:   .res 1                  ; ticks of the sound
zp_save: .res ZP_KEEP

        .segment "LOWCODE"
; --- fifty times a second ---------------------------------------------------

handler:                        ; the KERNAL has put A, X and Y by
        lda     $01
        pha
        lda     #ROM_OFF
        sta     $01
        lda     #1
        sta     $D019
        .ifdef DASH
        lda     split           ; twice a frame, the second time for the sound
        eor     #1
        sta     split
        jeq     @again
        lda     #SOUND
        sta     $D012
        .else
        jsr     show_figures
        .endif
        jsr     controls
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
        .ifdef DASH
        inc     owed
        jmp     @done
@again: lda     #RASTER
        sta     $D012
        lda     owed
        jeq     @done
        dec     owed
        .endif
        .repeat ZP_KEEP, i
        lda     c_sp + i
        sta     zp_save + i
        .endrepeat
        lda     #<IRQ_STACK
        sta     c_sp
        lda     #>IRQ_STACK
        sta     c_sp+1
        cld
        .ifdef DASH
        lda     _tune_flags
        .else
        lda     #0
        .endif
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
;                W    A    S    D    RETURN    SPACE STOP R    B    down right
key_col: .byte  $FD, $FD, $FD, $FB, $FE,      $7F,  $7F, $FB, $F7, $FE, $FE
key_bit: .byte  $02, $04, $20, $04, $02,      $10,  $80, $02, $10, $80, $04
key_is:  .byte  UP,  LEFT, DOWN, RIGHT, FIRE, FIRE, STOP, $80, $40, DOWN, RIGHT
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

; void leave(uint8_t n): start one of the cartridge's programs in this one's
; place
_leave: sei
        tax
        lda     #0
        sta     $D418           ; not a sound while it is fetched
        sta     $D015
        sta     $D01A
        sta     $D011
        lda     #ROM_ON
        sta     $01
        lda     #0
        sta     $DE00
        jmp     $8009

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

        .segment "LOWDATA"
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

.ifdef DASH
        .include "track.s"
.else
        .include "pics.s"
.endif
