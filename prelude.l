; x6scheme prelude — library functions written in Scheme, baked into the
; interpreter and evaluated at startup (see prelude.c, generated from this
; file by the Makefile).
;
; NOTE: every definition here lives in the node heap for the whole session,
; so keep the prelude lean. Things that need short-circuit evaluation
; must be macros (when, unless) or special forms in eval.c (and, or, cond),
; not lambdas: a lambda evaluates all its arguments eagerly. and/or/cond
; were prelude macros briefly; as special forms they cost no node heap.
;
; Comments start with ';' and run to end of line.

; --- list accessors beyond car/cdr ---
(define before (free))
(define (caar l) (car (car l)))
(define (cadr l) (car (cdr l)))
(define (cdar l) (cdr (car l)))
(define (cddr l) (cdr (cdr l)))
(define (caddr l) (car (cdr (cdr l))))

(define (first l) (car l))
(define (second l) (cadr l))
(define (third l) (caddr l))
(define (rest l) (cdr l))

; --- predicates ---
(define (not x) (if x nil true))
(define (zero? n) (= n 0))
(define (positive? n) (> n 0))
(define (negative? n) (< n 0))

; --- control macros ---
; (when test body...) and (unless test body...) run the body forms in order
; if test is true (when) or false (unless), returning the last one's value;
; otherwise they return the unspecified value, which the REPL doesn't print.
(defmacro when (c . body) `(if ,c (begin ,@body)))
(defmacro unless (c . body) `(if ,c (void) (begin ,@body)))
; (let ((name init) ...) body...) is ((lambda (name ...) body...) init ...):
; the inits are evaluated in the enclosing environment, then the body runs
; with the names bound. Macros are expanded once per use site, so after the
; first run this is as fast as writing the lambda by hand. (No named let
; or let* yet.)
(defmacro let (bindings . body)
  `((lambda ,(map car bindings) ,@body) ,@(map cadr bindings)))
;
; --- small arithmetic helpers ---
(define (inc n) (+ n 1))
(define (dec n) (- n 1))

; --- list algorithms ---
(define (reverse l)
  (if (nil? l)
      nil
      (append (reverse (cdr l)) (cons (car l) nil))))

(define (append a b)
  (if (nil? a)
      b
      (cons (car a) (append (cdr a) b))))

(define (map f l)
  (if (nil? l)
      nil
      (cons (f (car l)) (map f (cdr l)))))

(define (filter pred l)
  (if (nil? l)
      nil
      (if (pred (car l))
          (cons (car l) (filter pred (cdr l)))
          (filter pred (cdr l)))))

(define (foldl f acc l)
  (if (nil? l)
      acc
      (foldl f (f acc (car l)) (cdr l))))

(define (list-ref l n) (if (= n 0) (car l) (list-ref (cdr l) (- n 1))))
; my fingers know common lisp better...
(define (nth n l) (list-ref l n))

; (Trimmed from the prelude to save heap: member, cadddr, foldr.
;  Re-add if needed — they cost ~15-40 heap blocks each.)
(define (even? n) (zero? (remainder n 2)))
(define (odd? n) (not (even? n)))
(define (fib n)
  (if (< n 0)
      (if (even? n) (- (fib (- n))) (fib (- n)))
      (if (< n 2) n
          (+ (fib (- n 1)) (fib (- n 2))))))

(define (poweroff) (sys $FEC9 $00 $42 $01))
(define (cls) (void (sys $FFD2 147)))
