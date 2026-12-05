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
