; Graphics and KERNAL-register routines for the Commander X16.
; Load with (load 'graphics.l). These were C builtins until v0.14.0 (call
; still is); as a library they cost nothing unless loaded.
;
; The KERNAL's graphics routines read 16-bit parameters from zero-page
; words ("registers") r0, r1, ... at addresses 2, 4, 6, ...: register N is
; at 2 + 2N. (sys addr a x y flags) calls a routine with those CPU
; registers; flag bit 0 is the carry, which several GRAPH routines use as
; a mode switch (filled vs outline).

; --- registers ---
(define (r n) (+ 2 (* 2 n)))                  ; address of register N
(define (r@ n) (peekw (r n)))                 ; its word value
(define (r! n v) (pokew (r n) v) v)           ; store V, return V

; (call ADDR [WORDS [A [X [Y [FLAGS]]]]]) is a builtin: it stores WORDS in
; r0, r1, ..., then calls ADDR with those CPU registers, and returns nil
; without building a result list (sys does build one), so it is the cheap
; way to call the GRAPH routines.
; (callsys ADDR WORDS A X Y FLAGS): the older name for the same thing.
(define (callsys addr words a x y p) (call addr words a x y p))

; --- graphics ---
(define (screen mode) (call $ff5f nil mode))  ; KERNAL screen_mode
; switch to 320x240 graphics (screen mode 128) and clear it (GRAPH_clear)
(define (gr) (screen 128) (call $ff20 '(0)))
; Rectangle-based shapes: x y width height color. GRAPH_set_colors ($ff29)
; takes the stroke color in A and, for filled shapes, the fill color in X;
; the drawing routine ($ff2f rectangle, $ff35 ellipse) gets carry = 1 for
; filled. Each shape has its own body (rather than sharing a helper) to
; save a procedure call per shape.
(define (frame x y w h c)                     ; rectangle outline
  (call $ff29 nil c) (call $ff2f (list x y w h)))
(define (rect x y w h c)                      ; filled rectangle
  (call $ff29 nil c c) (call $ff2f (list x y w h) 0 0 0 1))
(define (ring x y w h c)                      ; ellipse outline
  (call $ff29 nil c) (call $ff35 (list x y w h)))
(define (oval x y w h c)                      ; filled ellipse
  (call $ff29 nil c c) (call $ff35 (list x y w h) 0 0 0 1))
; (line x1 y1 x2 y2 color): GRAPH_draw_line ($ff2c)
(define (line x1 y1 x2 y2 c)
  (call $ff29 nil c)
  (call $ff2c (list x1 y1 x2 y2)))

; --- video memory and bytes (C builtins until v0.17.2) ---
; (vpeek addr), (vpoke addr value): VERA video memory. VRAM addresses are
; 17 bits, 0-131071: those above 65535 are floats (they don't fit an
; integer; hex literals stop at $FFFF). A negative integer is a bank-0
; address $8000-$FFFF, as with peek. Past 131071 is "Value out of range"
; (raised by pokew, whose word can't hold addr - 65536 then). vera-select
; sets data port 0's address directly: ADDRx_L/M at $9F20 (a word),
; ADDRx_H at $9F22 (bit 0 = address bit 16, increment 0), with ADDRSEL
; (bit 0 of CTRL, $9F25) cleared; DATA0 is $9F23. vpoke returns the old
; value.
(define (vera-select addr)
  (poke $9f25 (bitwise-and (peek $9f25) 254))
  (if (< addr 65536)
      (begin (pokew $9f20 addr) (poke $9f22 0))
      (begin (pokew $9f20 (- addr 65536)) (poke $9f22 1))))
(define (vpeek addr) (vera-select addr) (peek $9f23))
(define (vpoke addr value)
  (vera-select addr)
  (let ((old (peek $9f23))) (poke $9f23 value) old))
; (lsb n), (msb n): the low and high bytes of n as a 16-bit word.
(define (lsb n) (bitwise-and n 255))
(define (msb n) (bitwise-and (arithmetic-shift n -8) 255))
