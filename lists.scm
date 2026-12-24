; List utilities beyond the prelude. (load 'lists.scm) to use them.

; (iota count [start [step]]): count numbers from start (default 0), each
; step (default 1) more than the last, as in SRFI 1: (iota 5) is
; (0 1 2 3 4), (iota 5 1) is (1 2 3 4 5), (iota 3 0 .5) is (0 .5 1).
; Built from the end, so it is a loop: any length works.
(define (iota count . args)
    (let ((start (if (null? args) 0 (car args)))
          (step (if (or (null? args) (null? (cdr args))) 1 (cadr args))))
      (do ((i (- count 1) (- i 1))
           (l nil (cons (+ start (* i step)) l)))
          ((< i 0) l))))
