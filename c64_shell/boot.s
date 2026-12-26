;
; The cartridge's boot code, in bank 0 at $8000. It sets the machine up as a
; reset would, copies the program out of the banks and starts it. The overlays
; stay in the banks until cart.s fetches them.
;
; The directory at $8100 is written by mkcrt.c; entry 0 is the program.
;
DIR     = $8100
BANKREG = $DE00                 ; Magic Desk: bank, or $80 to switch out
MARK    = $02A7                 ; tells the program it came from the cartridge
LOADER  = $0340                 ; the tape buffer: unused, and below BASIC
START   = $080D                 ; past the program's BASIC line

src     = $FB
dst     = $FD

        .segment "CODE"

        .word   cold
        .word   $FEBC           ; RESTORE: just return
        .byte   $C3, $C2, $CD, $38, $30         ; "CBM80"

cold:
        sei
        cld
        ldx     #$FF
        txs
        jsr     $FDA3           ; the chips
        jsr     $FD50           ; low memory
        jsr     $FD15           ; KERNAL vectors
        jsr     $FF5B           ; the screen
        ; A bank switch pulls this code out from under itself, so the copying
        ; is done from RAM.
        ldx     #loader_end - loader
@move:  lda     loader_image - 1,x
        sta     LOADER - 1,x
        dex
        bne     @move
        jmp     LOADER

loader_image:
        .org    LOADER
loader:
        ldy     DIR             ; first bank
        sty     bank
        lda     DIR+1
        sta     left
        lda     DIR+2
        sta     left+1
        sty     BANKREG
        lda     $8000           ; the load address comes first
        sta     dst
        lda     $8001
        sta     dst+1
        lda     #$02
        sta     src
        lda     #$80
        sta     src+1
        lda     left
        sec
        sbc     #2
        sta     left
        bcs     @copy
        dec     left+1
@copy:  lda     left
        ora     left+1
        beq     @done
        ldy     #0
        lda     (src),y
        sta     (dst),y
        inc     dst
        bne     @from
        inc     dst+1
@from:  inc     src
        bne     @count
        inc     src+1
        lda     src+1
        cmp     #$A0            ; off the end of the bank
        bne     @count
        lda     #$80
        sta     src+1
        inc     bank
        lda     bank
        sta     BANKREG
@count: lda     left
        bne     @low
        dec     left+1
@low:   dec     left
        jmp     @copy
@done:  lda     #$80
        sta     BANKREG         ; cartridge out
        lda     #$43            ; "CR"
        sta     MARK
        lda     #$52
        sta     MARK+1
        lda     #8              ; saves go to drive 8
        sta     $BA
        lda     #0
        jsr     $FF90           ; no KERNAL messages
        cli
        jmp     START
bank:   .byte   0
left:   .word   0
loader_end:
        .reloc
