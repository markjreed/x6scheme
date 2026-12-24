; Rounding and math functions, on top of the builtins number?, exact?,
; floor and fp-func. (load 'math.scm) to use them; nothing here costs memory
; until loaded.
;
; Integers are exact and floats inexact. As in R7RS, the rounding functions
; keep a float a float: (floor 2.5) is the float 2, which prints as 2 and
; works wherever an integer is wanted. There are no rationals or complex
; numbers: (sqrt -4) is "Value out of range".

; (fp-func code x) calls a ROM function on x and gives a float:
; 0 floor, 1 sqrt, 2 exp, 3 log, 4 sin, 5 cos, 6 tan, 7 atan.
(define (exp x) (fp-func 2 x))
(define (sin x) (fp-func 4 x))
(define (cos x) (fp-func 5 x))
(define (tan x) (fp-func 6 x))

(define (inexact x) (+ x 0.))

(define (ceiling x) (- (floor (- x))))
(define (truncate x) (if (< x 0) (ceiling x) (floor x)))

; Halves round to the even integer: floor(x + 1/2), less one if x was a tie
; (r - x is 1/2) and r came out odd (r is not twice floor(r/2)).
(define (round x)
    (if (exact? x)
        x
        (let ((r (floor (+ x .5))))
          (if (and (= (- r x) .5) (not (= r (* 2 (floor (* r .5))))))
              (- r 1)
              r))))

; The root of an exact square is exact: (sqrt 16) is 4, (sqrt 2) a float.
(define (sqrt x)
    (let ((r (fp-func 1 x)))
      (if (and (exact? x) (integer? r)) (exact r) r)))

; (log x) is the natural log; (log x base) the log to that base.
(define (log x . base)
    (if (null? base)
        (fp-func 3 x)
        (/ (fp-func 3 x) (fp-func 3 (car base)))))

; (atan y) or (atan y x): the angle of the point (x, y), in the right
; quadrant. (atan 0 0) is 0.
(define (atan y . x)
    (if (null? x)
        (fp-func 7 y)
        (let ((x (car x)))
          (cond ((> x 0) (fp-func 7 (/ y x)))
                ((< x 0) ((if (< y 0) - +) (fp-func 7 (/ y x)) 3.14159265))
                ((> y 0) 1.57079633)
                ((< y 0) -1.57079633)
                (else 0)))))
