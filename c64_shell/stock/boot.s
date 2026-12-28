; The cartridge's first bank: copy the program to $0801 and start it. The
; cartridge stays on, for the art.
        .setcpu "6502"
from = $FB
to = $FD
COPY = $0340                    ; the tape buffer

        .org    $8000
        .addr   cold, cold
        .byte   $C3, $C2, $CD, "80"
cold:   sei
        cld
        ldx     #$FF
        txs
        stx     $D016
        jsr     $FDA3           ; as the KERNAL does at a reset
        jsr     $FD50
        jsr     $FD15
        jsr     $FF5B           ; PAL or NTSC is in $02A6 now
        sei
        lda     #0
        sta     $D011
        sta     $D020
        ldx     #COPY_LEN - 1
:       lda     image,x
        sta     COPY,x
        dex
        bpl     :-
        jmp     COPY
image:
        .org    COPY
        lda     #<$0801
        sta     to
        lda     #>$0801
        sta     to+1
        ldx     #1
bank:   stx     $DE00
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
        bne     bank
        jmp     $0801
COPY_LEN = * - COPY
        .assert COPY_LEN <= 128, error, "too long to copy like that"
