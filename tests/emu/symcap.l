; Create new symbols s1, s2, ... forever, displaying the count after each.
; measure.sh reports the last count printed before the panic.
(def mk (lambda (n)
  (begin (implode-symbol (cons 's (explode n)))
         (display n) (newline)
         (mk (+ n 1)))))
