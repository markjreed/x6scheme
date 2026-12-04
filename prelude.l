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
(def before (free))
(def caar   (lambda (l) (car (car l))))
(def cadr   (lambda (l) (car (cdr l))))
(def cdar   (lambda (l) (cdr (car l))))
(def cddr   (lambda (l) (cdr (cdr l))))
(def caddr  (lambda (l) (car (cdr (cdr l)))))

(def first  (lambda (l) (car l)))
(def second (lambda (l) (cadr l)))
(def third  (lambda (l) (caddr l)))
(def rest   (lambda (l) (cdr l)))

; --- predicates ---
(def not  (lambda (x) (if x nil true)))
(def zero?     (lambda (n) (= n 0)))
(def positive? (lambda (n) (> n 0)))
(def negative? (lambda (n) (< n 0)))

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
(def inc (lambda (n) (+ n 1)))
(def dec (lambda (n) (- n 1)))

; --- list algorithms ---
(def reverse
  (lambda (l)
          (if (nil? l)
              nil
              (append (reverse (cdr l)) (cons (car l) nil)))))

(def append
  (lambda (a b)
          (if (nil? a)
              b
              (cons (car a) (append (cdr a) b)))))

(def map
  (lambda (f l)
          (if (nil? l)
              nil
              (cons (f (car l)) (map f (cdr l))))))

(def filter
  (lambda (pred l)
          (if (nil? l)
              nil
              (if (pred (car l))
                  (cons (car l) (filter pred (cdr l)))
                  (filter pred (cdr l))))))

(def foldl
  (lambda (f acc l)
          (if (nil? l)
              acc
              (foldl f (f acc (car l)) (cdr l)))))

; (nth n list): element n of list, counting from 0; nil past the end.
; (Argument order as in Common Lisp; R7RS's list-ref takes the list first.)
(def nth (lambda (n l) (if (= n 0) (car l) (nth (- n 1) (cdr l)))))
; (Trimmed from the prelude to save heap: list-ref, member, cadddr, foldr.
;  Re-add if needed — they cost ~15-40 heap blocks each.)
(def even? (lambda (n) (zero? (remainder n 2))))
(def odd? (lambda (n) (not (even? n))))
(def fib (lambda (n)
                 (if (< n 0)
                     (if (even? n) (- (fib (- n))) (fib (- n)))
                     (if (< n 2) n
                         (+ (fib (- n 1)) (fib (- n 2)))))))

(def poweroff (lambda () (sys $FEC9 $00 $42 $01)))
(def cls (lambda () (void (sys $FFD2 147))))
