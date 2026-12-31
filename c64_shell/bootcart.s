; The cartridge's first bank (see mkcart.py): puts the pages into the REU and
; the program where LOAD would have, switches the cartridge off and starts it.
;
; The banks after this one are the program, from $0801, and then the REU's
; contents, packed 8K at a time (see pack() in mkcart.py). Magic Desk: $DE00
; picks the bank at $8000, and its bit 7 switches the cartridge off, after which
; the pages of code have that memory.

        .setcpu "6502"

PRG_BANKS = PRG_LEN             ; both from mkcart.py
REU_BANKS = REU_LEN
BUFFER = $2000                  ; the DMA cannot be counted on to see the ROM
LOADER = $C000                  ; clear of the buffer, the program and the ROM
from = $FB
to = $FD
bank = $02
page = $2A

        .org    $8000
        .addr   cold, cold
        .byte   $C3, $C2, $CD, "80"

cold:   sei
        cld
        ldx     #$FF
        txs
        stx     $D016
        jsr     $FDA3           ; what the KERNAL does at a reset: the CIAs,
        jsr     $FD50           ; memory,
        jsr     $FD15           ; vectors,
        jsr     $FF5B           ; and the screen, and PAL or NTSC in $02A6
        sei
        lda     #0
        sta     $D020
        sta     $D021
        ldx     #TEXT_LEN - 1
@text:  lda     text,x
        sta     $0400 + 12 * 40 + 1,x
        lda     #13
        sta     $D800 + 12 * 40 + 1,x
        dex
        bpl     @text
        ldx     #0
@move:  lda     image,x
        sta     LOADER,x
        lda     image + $100,x
        sta     LOADER + $100,x
        inx
        bne     @move
        jmp     LOADER

text:   .byte   10, 1, 3, 11, 9, 14, 7, 32, 9, 14, 46, 46, 46   ; JACKING IN...
TEXT_LEN = * - text

image:
        .org    LOADER
        lda     #$8F            ; the turbos: _turbo_on in start.s
        sta     $D031
        sta     $D07E
        sta     $D077
        sta     $D07F
        sta     $D07B

        lda     #0
        sta     $DF09
        sta     $DF0A
        sta     page
        lda     #1 + PRG_BANKS
        sta     bank
        sta     $DE00
pages:  lda     #<BUFFER
        sta     to
        lda     #>BUFFER
        sta     to+1
token:  jsr     next
        tax
        bmi     @again
        bne     @plain
        jmp     unpacked
@plain: jsr     next            ; X bytes as they are
        ldy     #0
        sta     (to),y
        inc     to
        bne     :+
        inc     to+1
:       dex
        bne     @plain
        beq     token
@again: cmp     #192
        bcs     @far
        and     #63             ; near: from A + 1 back
        adc     #2
        tax
        jsr     next
        eor     #$FF
        clc
        adc     to
        sta     from
        lda     to+1
        sbc     #0
        sta     from+1
        jmp     @copy
@far:   and     #63
        adc     #2              ; and the carry
        tax
        jsr     next
        sta     from
        jsr     next
        sta     from+1
        sec
        lda     to
        sbc     from
        sta     from
        lda     to+1
        sbc     from+1
        sta     from+1
@copy:  ldy     #0
:       lda     (from),y
        sta     (to),y
        iny
        dex
        bne     :-
        tya
        clc
        adc     to
        sta     to
        bcc     token
        inc     to+1
        bne     token
; The next byte of the cartridge, in A. X and Y are kept.
next:   lda     $8000
        inc     next+1
        bne     :+
        inc     next+2
        pha
        lda     next+2
        cmp     #$A0
        bne     @same
        lda     #$80
        sta     next+2
        inc     bank
        lda     bank
        sta     $DE00
@same:  pla
:       rts

unpacked:
        ldy     page
        lda     #0
        sta     $DF02
        sta     $DF04
        sta     $DF07
        lda     #>BUFFER
        sta     $DF03
        tya                     ; 32 times 256 bytes to a bank
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        sta     $DF05
        lda     #$20
        sta     $DF08
        tya
        lsr     a
        lsr     a
        lsr     a
        sta     $DF06
        lda     #$90            ; C64 to REU, now
        sta     $D07A
        sta     $DF01
        sta     $D07B
        inc     page
        lda     page
        cmp     #REU_BANKS
        beq     @done
        jmp     pages
@done:

        lda     #<$0801
        sta     to
        lda     #>$0801
        sta     to+1
        ldx     #1
program:
        stx     $DE00
        lda     #$00
        sta     from
        lda     #$80
        sta     from+1
        ldy     #0
:       lda     (from),y
        sta     (to),y
        iny
        bne     :-
        inc     to+1
        inc     from+1
        lda     from+1
        cmp     #$A0
        bne     :-
        inx
        cpx     #1 + PRG_BANKS
        bne     program
        ldx     #90             ; the drive was reset too, and takes a while: a
@frame: bit     $D011           ; game that looks too soon would see no save
        bpl     @frame
:       bit     $D011
        bmi     :-
        dex
        bne     @frame
        lda     #$80
        sta     $DE00
        jmp     $080D
        .assert * <= LOADER + $200, error, "the loader is over 512 bytes"
