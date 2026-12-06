; Glue for calling the X16 ROM math library (ROM bank 4, jump table at
; $FE00) from C. The library works on its accumulators FACC and ARG in zero
; page $A9-$D3, clear of cc65's $22-$7F and the KERNAL registers $02-$21.
;
; The library reports errors (overflow, division by zero, illegal quantity)
; through BASIC's error routine, which starts with JMP (IERROR) at $0300.
; fp_call points that vector at its own handler for the duration of the
; call, so an error returns to the C caller instead of dropping into BASIC.

        .export _fp_call, _fp_a, _fp_x, _fp_y

ROM_SEL = $01           ; ROM bank select
IERROR  = $0300         ; BASIC's error vector (error number in X)

        .bss
_fp_a:     .res 1       ; register values passed in and returned
_fp_x:     .res 1
_fp_y:     .res 1
fp_err:    .res 1       ; BASIC error number, 0 if none
saved_sp:  .res 1
saved_rom: .res 1
saved_vec: .res 2
target:    .res 2

        .code
; unsigned char __fastcall__ fp_call(unsigned addr)
; Call the math routine at addr with A, X, Y taken from fp_a, fp_x, fp_y,
; and store the registers it returns back into them. Returns the BASIC
; error number the routine raised, or 0.
.proc _fp_call
        sta target
        stx target+1
        lda ROM_SEL
        sta saved_rom
        lda IERROR
        sta saved_vec
        lda IERROR+1
        sta saved_vec+1
        lda #<catch
        sta IERROR
        lda #>catch
        sta IERROR+1
        lda #0
        sta fp_err
        lda #4
        sta ROM_SEL
        tsx                     ; stack as it is before the call, for catch
        stx saved_sp
        lda _fp_a
        ldx _fp_x
        ldy _fp_y
        jsr call
        sta _fp_a
        stx _fp_x
        sty _fp_y
done:   lda saved_rom
        sta ROM_SEL
        lda saved_vec
        sta IERROR
        lda saved_vec+1
        sta IERROR+1
        lda fp_err
        ldx #0
        rts
call:   jmp (target)
; Reached through IERROR from deep inside the library: record the error,
; drop whatever the library left on the stack, and return normally.
catch:  stx fp_err
        ldx saved_sp
        txs
        jmp done
.endproc
