;
; Overlays from a Magic Desk cartridge: 8K banks at $8000, chosen through
; $DE00, whose top bit switches the cartridge out. This must sit below $8000,
; so it goes in LOWCODE, at the start of the program.
;
; The directory is in bank 0 at $8100: four bytes a part, its first bank, its
; length and a spare. Each part starts with its two byte load address.
;
        .export _cart_present, _cart_load
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2

DIR     = $8100
BANKREG = $DE00
MARK    = $02A7                 ; the boot code leaves "CR" here

        .segment "LOWCODE"

_cart_present:
        lda     #0
        tax
        ldy     MARK
        cpy     #$43            ; "CR", as boot.s writes it
        bne     @no
        ldy     MARK+1
        cpy     #$52
        bne     @no
        lda     #1
@no:    rts

; void cart_load(uint8_t part)
_cart_load:
        asl     a
        asl     a
        sta     tmp2            ; offset into the directory
        sei
        lda     $01
        pha
        lda     #$37            ; BASIC in, so ROML shows at $8000
        sta     $01
        lda     #0
        sta     BANKREG
        ldx     tmp2
        lda     DIR,x
        sta     tmp1            ; bank
        lda     DIR+1,x
        sta     ptr3            ; bytes still to copy
        lda     DIR+2,x
        sta     ptr3+1
        lda     tmp1
        sta     BANKREG
        lda     #0
        sta     ptr1
        lda     #$80
        sta     ptr1+1          ; source
        ldy     #0
        lda     (ptr1),y        ; the load address comes first
        sta     ptr2
        iny
        lda     (ptr1),y
        sta     ptr2+1
        lda     #2
        sta     ptr1
        lda     ptr3
        sec
        sbc     #2
        sta     ptr3
        bcs     @copy
        dec     ptr3+1
@copy:  lda     ptr3
        ora     ptr3+1
        beq     @done
        ldy     #0
        lda     (ptr1),y
        sta     (ptr2),y
        inc     ptr2
        bne     @src
        inc     ptr2+1
@src:   inc     ptr1
        bne     @count
        inc     ptr1+1
        lda     ptr1+1
        cmp     #$A0            ; off the end of the bank
        bne     @count
        lda     #$80
        sta     ptr1+1
        inc     tmp1
        lda     tmp1
        sta     BANKREG
@count: lda     ptr3
        bne     @low
        dec     ptr3+1
@low:   dec     ptr3
        jmp     @copy
@done:  lda     #$80
        sta     BANKREG         ; cartridge out
        pla
        sta     $01
        cli
        rts
