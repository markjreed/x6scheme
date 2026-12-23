; Access to the code-image store in high RAM banks (see page.c). The images
; are a linear 32 KB address space spread over four 8 KB banks starting at
; the bank given to img_init. The node heap lives in the 8 KB window at $A000
; in whatever bank was selected at startup; each access here switches to the
; image bank, touches one byte, and switches back, with interrupts off so
; no interrupt handler sees the other bank.
        .export _img_init, _img_seek, _img_get, _img_put
        .export _name_put, _name_get, _name_cmp, _name_src, _name_dst
        .importzp ptr1, ptr2
RAM_BANK = $00

        .bss
img_pos:   .res 2       ; next image address (0-32767)
first_bank: .res 1      ; bank holding image addresses 0-8191
heap_bank: .res 1       ; the bank to switch back to
names_bank: .res 1      ; the bank below the images: symbol names
_name_src: .res 2       ; arguments of the name_ routines
_name_dst: .res 2

        .code
; unsigned char img_init(void): use the top four RAM banks for images and
; return 1, or return 0 if there are fewer than 16 banks. MEMTOP with carry
; set returns the number of banks in A (0 means 256).
MEMTOP = $FF99
.proc _img_init
        lda     RAM_BANK
        sta     heap_bank
        sec
        jsr     MEMTOP
        sec
        sbc     #4              ; first image bank (256 - 4 if A was 0)
        sta     first_bank
        sbc     #1              ; (carry still set) the bank below: names
        sta     names_bank
        lda     first_bank
        cmp     #12             ; at least 16 banks?
        lda     #0
        rol     a               ; carry set: 1
        ldx     #0
        rts
.endproc

; void __fastcall__ img_seek(unsigned addr)
.proc _img_seek
        sta     img_pos
        stx     img_pos+1
        rts
.endproc

; select the image bank for img_pos and point ptr1 at its byte
.proc select
        lda     img_pos+1
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a               ; address >> 13: 0-3
        clc
        adc     first_bank
        sta     RAM_BANK
        lda     img_pos+1
        and     #$1F
        ora     #$A0
        sta     ptr1+1
        lda     img_pos
        sta     ptr1
        rts
.endproc

; unsigned char img_get(void): the byte at img_pos, which moves on
.proc _img_get
        php
        sei
        jsr     select
        lda     (ptr1)
        ldx     heap_bank
        stx     RAM_BANK
        inc     img_pos
        bne     :+
        inc     img_pos+1
:       plp
        ldx     #0
        rts
.endproc

; void __fastcall__ img_put(unsigned char b): store b at img_pos, which moves on
.proc _img_put
        php
        sei
        pha
        jsr     select
        pla
        sta     (ptr1)
        ldx     heap_bank
        stx     RAM_BANK
        inc     img_pos
        bne     :+
        inc     img_pos+1
:       plp
        rts
.endproc

; Symbol names in the names bank (see symbol.c): name_src and name_dst are
; the arguments; a banked name is at $A000-$BFFF in names_bank.

; set ptr1 = name_src, ptr2 = name_dst, select the names bank (interrupts
; off: the caller has done php/sei)
.proc name_setup
        lda     _name_src
        sta     ptr1
        lda     _name_src+1
        sta     ptr1+1
        lda     _name_dst
        sta     ptr2
        lda     _name_dst+1
        sta     ptr2+1
        lda     names_bank
        sta     RAM_BANK
        ldy     #0
        rts
.endproc

; void name_put(void): copy the NUL-terminated name at name_src (main RAM)
; to name_dst (in the names bank)
.proc _name_put
        php
        sei
        jsr     name_setup
:       lda     (ptr1),y
        sta     (ptr2),y
        beq     done
        iny
        bne     :-
done:   lda     heap_bank
        sta     RAM_BANK
        plp
        rts
.endproc

; void name_get(void): copy the banked name at name_src to name_dst (main RAM)
_name_get = _name_put           ; the same copy: both ends are in the window
                                ; only while the names bank is selected,
                                ; and main RAM is visible either way

; unsigned char name_cmp(void): 0 if the banked name at name_src equals
; the string at name_dst (main RAM), else nonzero
.proc _name_cmp
        php
        sei
        jsr     name_setup
:       lda     (ptr1),y
        cmp     (ptr2),y
        bne     differ
        tax                     ; the NUL: equal
        beq     same
        iny
        bne     :-
differ: ldx     #1
same:   lda     heap_bank
        sta     RAM_BANK
        plp
        txa
        ldx     #0
        rts
.endproc
