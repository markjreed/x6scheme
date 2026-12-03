; Definitions for the emulator smoke test (loaded by smoke.in), which also
; checks that load works. Lines in smoke.in must be under 80 characters,
; so longer definitions go here.
(def sq (lambda (x) (* x x)))
(def qq-test (lambda (x l) `(a ,x ,@l b . ,x)))
(defmacro swap! (a b)
  ((lambda (tmp) `((lambda (,tmp) (set! ,a ,b) (set! ,b ,tmp)) ,a))
   (gensym)))
(def count-args (lambda args (length args)))
(def first-rest (lambda (a . rest) (list a rest)))
(def fib (lambda (n) (if (< n 2) n (+ (fib (- n 2)) (fib (- n 1))))))
(def deep (lambda (n) (if (= n 0) 0 (+ 1 (deep (- n 1))))))
