; The disk, through the KERNAL. This and what it reads and writes have to be
; outside $E000-$FFFF, where its ROM comes in; the interrupt, the turbo and the
; sound are off meanwhile, and the serial bus gets its own timing back. So are
; the sprites: they hold the 6502 up for long enough that the KERNAL misses a bit
; from the drive, and then waits for it for good.

        .setcpu "6502"
        .smart  on
        .export _disk_read, _disk_write, _disk_device, _reboot
        .import _irq_start, _irq_stop, _turbo_on, _turbo_off
        .import popax
        .importzp c_sp, ptr1, ptr2, ptr3, ptr4, tmp1, tmp2

READST  = $FFB7
SETLFS  = $FFBA
SETNAM  = $FFBD
OPEN    = $FFC0
CLOSE   = $FFC3
CHKIN   = $FFC6
CHKOUT  = $FFC9
CLRCHN  = $FFCC
CHRIN   = $FFCF
CHROUT  = $FFD2
LOAD    = $FFD5
SETMSG  = $FF90

        .segment "DATA"
_disk_device: .byte 8
name:   .res 32                 ; S0:NAME,S,R
name_len: .byte 0               ; as far as the comma
sprites: .byte 0

; Loading the pages is done before anything else, by code that then makes room
; for variables. The rest is on a page with disk64.c.
.macro  bus_code
quiet:  sta     name_len
        jsr     _irq_stop
        jsr     _turbo_off
        ldx     #24
        lda     #0
:       sta     $D400,x
        dex
        bpl     :-
        lda     $D015
        sta     sprites
        inx
        stx     $D015
:       bit     $D011           ; one that has begun goes on to its last line
        bpl     :-
        lda     #$36
        sta     $01
        lda     #0
        jmp     SETMSG
resume: jsr     CLRCHN
        lda     #$35
        sta     $01
        lda     sprites
        sta     $D015
        jsr     _turbo_on
        jmp     _irq_start
.endmacro

        .segment "INIT"
.scope
        bus_code

; uint8_t disk_load(const char *name, void *to)
_disk_load:
        sta     ptr2
        stx     ptr2+1
        jsr     popax
        sta     ptr1
        stx     ptr1+1
        ldy     #0
:       lda     (ptr1),y
        beq     :+
        sta     name,y
        iny
        bne     :-
:       tya
        jsr     quiet
        lda     name_len
        ldx     #<name
        ldy     #>name
        jsr     SETNAM
        lda     #1
        ldx     _disk_device
        ldy     #0
        jsr     SETLFS
        lda     #0
        ldx     ptr2
        ldy     ptr2+1
        jsr     LOAD
        lda     #0
        rol     a
        eor     #1
        sta     tmp2
        jsr     resume
        jsr     _irq_stop
        lda     tmp2
        ldx     #0
        rts
        .export _disk_load
.endscope

        .segment "PAGE1"
        bus_code

; Lay the name at ptr1 out with the letter in A at the end, and go quiet.
names:  pha
        ldx     #2
:       lda     scratch_it,x
        sta     name,x
        dex
        bpl     :-
        ldy     #0
:       lda     (ptr1),y
        beq     :+
        sta     name+3,y
        iny
        bne     :-
:       lda     #','
        sta     name+3,y
        sta     name+5,y
        lda     #'S'
        sta     name+4,y
        pla
        sta     name+6,y
        tya
        jmp     quiet

; Channel 2 on the file itself.
file:   lda     name_len
        clc
        adc     #4
        ldx     #<(name+3)
        ldy     #>(name+3)
        jsr     SETNAM
        lda     #2

; Open channel A with the name that is set.
channel:
        tay
        ldx     _disk_device
        jsr     SETLFS
        jmp     OPEN

; The drive's verdict. Carry clear when it is 00.
verdict:
        ldx     #15
        jsr     CHKIN
        bcs     @bad
        jsr     CHRIN
        sta     tmp1
        jsr     CHRIN
        ora     tmp1
        sta     tmp1
:       jsr     READST
        bne     :+
        jsr     CHRIN
        cmp     #13
        bne     :-
:       jsr     CLRCHN
        lda     tmp1
        cmp     #'0'
        bne     @bad
        clc
        rts
@bad:   sec
        rts

; unsigned disk_read(const char *name, void *to, unsigned cap)
_disk_read:
        sta     ptr3
        stx     ptr3+1
        jsr     popax
        sta     ptr2
        stx     ptr2+1
        jsr     popax
        sta     ptr1
        stx     ptr1+1
        lda     #0
        sta     ptr4
        sta     ptr4+1
        lda     #'R'
        jsr     names
        lda     #0
        jsr     SETNAM
        lda     #15
        jsr     channel
        bcs     @done
        jsr     file
        bcs     @shut
        jsr     verdict
        bcs     @shut
        ldx     #2
        jsr     CHKIN
        bcs     @shut
@byte:  lda     ptr4            ; room for more?
        cmp     ptr3
        lda     ptr4+1
        sbc     ptr3+1
        bcs     @shut
        jsr     CHRIN
        ldy     #0
        sta     (ptr2),y
        inc     ptr2
        bne     :+
        inc     ptr2+1
:       inc     ptr4
        bne     :+
        inc     ptr4+1
:       jsr     READST
        beq     @byte
@shut:  jsr     CLRCHN
        lda     #2
        jsr     CLOSE
@done:  lda     #15
        jsr     CLOSE
        jsr     resume
        lda     ptr4
        ldx     ptr4+1
        rts

; uint8_t disk_write(const char *name, const void *from, unsigned len): the old
; file goes first, since the drive's own replace is not safe.
_disk_write:
        sta     ptr3
        stx     ptr3+1
        jsr     popax
        sta     ptr2
        stx     ptr2+1
        jsr     popax
        sta     ptr1
        stx     ptr1+1
        lda     #0
        sta     tmp2
        lda     #'W'
        jsr     names
        lda     name_len
        clc
        adc     #3
        ldx     #<name
        ldy     #>name
        jsr     SETNAM
        lda     #15
        jsr     channel
        bcs     @done
        jsr     verdict
        jsr     file
        bcs     @shut
        jsr     verdict
        bcs     @shut
        ldx     #2
        jsr     CHKOUT
        bcs     @shut
@byte:  ldy     #0
        lda     (ptr2),y
        jsr     CHROUT
        jsr     READST
        bne     @shut
        inc     ptr2
        bne     :+
        inc     ptr2+1
:       lda     ptr3
        bne     :+
        dec     ptr3+1
:       dec     ptr3
        lda     ptr3
        ora     ptr3+1
        bne     @byte
        inc     tmp2
@shut:  jsr     CLRCHN
        lda     #2
        jsr     CLOSE
        jsr     verdict
        bcc     @done
        lda     #0
        sta     tmp2
@done:  lda     #15
        jsr     CLOSE
        jsr     resume
        lda     tmp2
        ldx     #0
        rts

_reboot:
        jsr     _irq_stop
        jsr     _turbo_off
        sei
        lda     #$37
        sta     $01
        jmp     ($FFFC)

scratch_it: .byte "S0:"
