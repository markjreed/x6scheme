; x6scheme prelude — library functions written in Scheme, baked into the
; interpreter and evaluated at startup (see prelude.c, generated from this
; file by the Makefile).
;
; NOTE: every definition here lives in the node heap for the whole session,
; so keep the prelude lean. Things that need short-circuit evaluation
; (and, or, cond, when, unless) are NOT here — a plain lambda evaluates all
; its arguments eagerly, so they would need to be special forms or macros.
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

; --- small arithmetic helpers ---
(def inc (lambda (n) (+ n 1)))
(def dec (lambda (n) (- n 1)))
(def abs (lambda (n) (if (< n 0) (- 0 n) n)))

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

; (Trimmed from the prelude to save heap: list-ref, member, cadddr, foldr.
;  Re-add if needed — they cost ~15-40 heap blocks each.)

; NOTE: the register-access (r, r@, r!), call machinery (call, callsys),
; and graphics routines (screen, gr, frame, rect, ring, oval, line) used to
; live here but are now zero-heap C builtins (see builtins.c). They poke the
; KERNAL parameter words at zero-page 2,4,6,... and invoke the routine
; directly — far cheaper than the old arg! per-element recursion.
