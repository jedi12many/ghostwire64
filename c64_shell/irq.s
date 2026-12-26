; 
; The one interrupt: the raster. It scrolls the rows Bit Jumper moves and
; leaves the rest still, counts frames, and scans the keyboard. The KERNAL ROM
; is switched out, so the vectors at the top of RAM are ours; it is banked in
; here just long enough to read the keys. Its timer interrupt is turned off so
; nothing else can delay the split.
;
        .export _irq_install, _irq_off, _irq_on
        .export _frame_count, _split_scroll, _stick, _shift_band

SCNKEY  = $FF9F
PORT    = $01
ROMS    = $36                   ; KERNAL and I/O
RAM     = $35                   ; I/O, and RAM where the KERNAL was

TOP     = 90                    ; just above the scrolled rows
BOTTOM  = 190                   ; and just below them
STILL   = $C8                   ; 40 columns, no scroll

        .bss
phase:  .res 1
_frame_count:  .res 1
_split_scroll: .res 1

        .code

_irq_install:
        sei
        lda     #STILL
        sta     _split_scroll
        lda     #<handler       ; writes land in RAM under the ROM
        sta     $FFFE
        lda     #>handler
        sta     $FFFF
        lda     #<ignore        ; the RESTORE key
        sta     $FFFA
        lda     #>ignore
        sta     $FFFB
        lda     #$7F            ; no timer interrupts
        sta     $DC0D
        lda     $DC0D
        lda     #RAM
        sta     PORT
        jsr     arm
        cli
        rts

; uint8_t stick(void): the joystick in port 2. Its lines read low when pushed,
; and the keyboard scan leaves other values on the port, so set it first.
_stick:
        sei
        lda     #$FF
        sta     $DC00
        lda     $DC00
        cli
        eor     #$FF
        and     #$1F
        ldx     #$00
        rts

; void shift_band(void): move Bit Jumper's track one column left, screen rows
; 6 to 16. In assembly because C takes half a frame over it.
BAND    = $0400 + 6 * 40

_shift_band:
        ldx     #0
@column:
        .repeat 11, row
        lda     BAND + row * 40 + 1,x
        sta     BAND + row * 40,x
        .endrepeat
        inx
        cpx     #39
        bne     @column
        rts

; Round disk work.
_irq_off:
        sei
        lda     #0
        sta     $D01A
        lda     #1
        sta     $D019
        lda     #STILL
        sta     $D016
        cli
        rts

_irq_on:
        sei
        jsr     arm
        cli
        rts

arm:    lda     #0
        sta     phase
        lda     $D011
        and     #$7F
        sta     $D011
        lda     #TOP
        sta     $D012
        lda     #1
        sta     $D019
        sta     $D01A
        rts

handler:
        pha
        txa
        pha
        tya
        pha
        lda     PORT
        pha
        lda     #RAM
        sta     PORT
        lda     $D019
        and     #$01
        beq     done
        sta     $D019
        lda     phase
        bne     low
        lda     _split_scroll
        sta     $D016
        lda     #BOTTOM
        sta     $D012
        inc     phase
        jmp     done
low:    lda     #STILL
        sta     $D016
        lda     #TOP
        sta     $D012
        lda     #0
        sta     phase
        inc     _frame_count
        lda     #ROMS
        sta     PORT
        jsr     SCNKEY
done:   pla
        sta     PORT
        pla
        tay
        pla
        tax
        pla
ignore: rti
