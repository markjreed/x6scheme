; Definitions for the emulator smoke test (loaded by smoke.in), which also
; checks that load works. Lines in smoke.in must be under 80 characters,
; so longer definitions go here.
; the long form, kept so the smoke test still covers it:
(define sq (lambda (x) (* x x)))
(define (qq-test x l) `(a ,x ,@l b . ,x))
(defmacro swap! (a b)
  ((lambda (tmp) `((lambda (,tmp) (set! ,a ,b) (set! ,b ,tmp)) ,a))
   (gensym)))
(define (count-args . args) (length args))
(define (first-rest a . rest) (list a rest))
(define (fib n) (if (< n 2) n (+ (fib (- n 2)) (fib (- n 1)))))
(define (deep n) (if (= n 0) 0 (+ 1 (deep (- n 1)))))
; (date-ok? d): d looks like (current-date)'s result from time.scm:
; (year month day hour minute second), each in range.
(define (in-range? x lo hi) (and (>= x lo) (<= x hi)))
(define (date-ok? d)
  (and (= (length d) 6)
       (in-range? (list-ref d 0) 2000 2155)
       (in-range? (list-ref d 1) 1 12)
       (in-range? (list-ref d 2) 1 31)
       (in-range? (list-ref d 3) 0 23)
       (in-range? (list-ref d 4) 0 59)
       (in-range? (list-ref d 5) 0 59)))
