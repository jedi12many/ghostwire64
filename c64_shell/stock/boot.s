; The cartridge's first bank: copy a program to $0801 and start it. The
; cartridge stays on, for the art. leave() in low.s comes back here for the
; other one.
        .setcpu "6502"
from = $FB
to = $FD
upto = $FA                      ; the bank after its last
COPY = $0340                    ; the tape buffer

        .org    $8000
        .addr   cold, cold
        .byte   $C3, $C2, $CD, "80"
        jmp     again           ; at $8009, with the program's number in X
cold:   sei
        cld
        ldx     #$FF
        txs
        stx     $D016
        jsr     $FDA3           ; as the KERNAL does at a reset
        jsr     $FD50
        jsr     $FD15
        jsr     $FF5B           ; PAL or NTSC is in $02A6 now
        ldx     #0
again:  sei
        txa
        ldx     #$FF
        txs
        tax
        lda     firsts+1,x
        sta     upto
        lda     firsts,x
        pha
        lda     #0
        sta     $D011
        sta     $D020
        ldx     #COPY_LEN - 1
:       lda     image,x
        sta     COPY,x
        dex
        bpl     :-
        pla
        tax
        jmp     COPY
        ; the first bank of each program, and of the art
firsts: .byte   1, 1 + FIGHT_BANKS, 1 + FIGHT_BANKS + DASH_BANKS
image:
        .org    COPY
        lda     #<$0801
        sta     to
        lda     #>$0801
        sta     to+1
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
        cpx     upto
        bne     bank
        jmp     $0801
COPY_LEN = * - COPY
        .assert COPY_LEN <= 128, error, "too long to copy like that"
