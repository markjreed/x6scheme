; The GC root stack operations from heap.c, in assembly for the X16 build.
; eval() and its helpers call these about 33 times per Scheme procedure call;
; as C functions each call cost a pushax for the argument plus cc65's
; software-stack access. Here the argument arrives in A/X (fastcall) and
; nothing touches the C stack. Host builds use the C versions in heap.c.
;
; gc_roots is an array of MAX_GC_ROOTS (192) pointers, 384 bytes: slot i is
; at byte offset 2*i, which is past 255 for i >= 128, so the upper half is
; addressed from gc_roots+256.
        .export _gc_push_root, _gc_pop_root, _gc_set_cur_env
        .export _gc_root_mark, _gc_root_reset
        .import _gc_roots, _gc_root_count, _gc_cur_env, _panic
        .importzp tmp1
MAX_GC_ROOTS = 192      ; keep equal to heap.h

        .code
; void __fastcall__ gc_push_root(node_t *n)
.proc _gc_push_root
        pha
        lda     _gc_root_count
        cmp     #MAX_GC_ROOTS
        bcs     overflow
        inc     _gc_root_count
        asl     a               ; byte offset; carry set for slots >= 128
        tay
        pla
        bcs     upper
        sta     _gc_roots,y
        txa
        sta     _gc_roots+1,y
        rts
upper:  sta     _gc_roots+256,y
        txa
        sta     _gc_roots+257,y
        rts
overflow:
        pla
        lda     #<msg
        ldx     #>msg
        jmp     _panic
.endproc

; void gc_pop_root(void)
.proc _gc_pop_root
        lda     _gc_root_count
        beq     done
        dec     _gc_root_count
done:   rts
.endproc

; node_t *__fastcall__ gc_set_cur_env(node_t *env): returns the previous one
.proc _gc_set_cur_env
        ldy     _gc_cur_env     ; old low byte
        sty     tmp1
        ldy     _gc_cur_env+1   ; old high byte
        sta     _gc_cur_env
        stx     _gc_cur_env+1
        tya
        tax
        lda     tmp1
        rts
.endproc

; unsigned char gc_root_mark(void)
.proc _gc_root_mark
        lda     _gc_root_count
        ldx     #0
        rts
.endproc

; void __fastcall__ gc_root_reset(unsigned char mark)
.proc _gc_root_reset
        sta     _gc_root_count
        rts
.endproc

        .rodata
msg:    .byte   "gc root stack overflow", 0
