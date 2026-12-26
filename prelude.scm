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
(define (caar l) (car (car l)))
(define (cadr l) (car (cdr l)))
(define (cdar l) (cdr (car l)))
(define (cddr l) (cdr (cdr l)))
(define (caddr l) (car (cdr (cdr l))))

(define first car)
(define second cadr)
(define third caddr)
(define rest cdr)

(define (take lst n) 
  (define (loop n lst acc)
      (if (or (<= n 0) (null? lst))
              (reverse acc)
                      (loop (- n 1) (cdr lst) (cons (car lst) acc))))
                        (loop n lst '()))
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
; (loop-expansion name vars inits body): the code for a loop procedure,
; used by named let and do as they expand:
;   (((lambda () (define (name var ...) body ...) name)) init ...)
; The inner lambda defines the procedure in its own frame and returns it;
; the outer call then evaluates the inits in the caller's environment, so
; (as R7RS requires) they don't see name. The call is a tail call.
(define (loop-expansion name vars inits body)
  `(((lambda () (define (,name ,@vars) ,@body) ,name)) ,@inits))
; (let ((name init) ...) body...) is ((lambda (name ...) body...) init ...):
; the inits are evaluated in the enclosing environment, then the body runs
; with the names bound. Named let, (let loop ((name init) ...) body...),
; binds loop to a procedure of the names, then calls it with the inits.
; Macros are expanded once per use site, so after the first run this is as
; fast as writing the code by hand.
(defmacro let (bindings . body)
  (if (symbol? bindings)
      (loop-expansion bindings (map car (car body)) (map cadr (car body))
                      (cdr body))
      `((lambda ,(map car bindings) ,@body) ,@(map cadr bindings))))
; (let* ((name init) ...) body...): like let, but each init sees the
; bindings before it; nested lets, one per binding. (let* () body...) is
; (begin body...), so a define directly in its body defines in the
; enclosing scope (R7RS would open a new one; this keeps the macro small).
(defmacro let* (b . body)
  (if (null? b) `(begin ,@body) `(let (,(car b)) (let* ,(cdr b) ,@body))))
; (do ((var init step) ...) (test result ...) command ...): start each var
; at its init; while test is false, run the commands and set each var to
; its step (a var without a step keeps its value); then return the results'
; last value (unspecified if there are none). The loop procedure is named
; with a gensym, so it can't collide with the program's own names. Every do
; shares the one name: each loop procedure is defined in its own frame, and
; an outer loop's call to itself is never inside an inner loop's frame. (A
; gensym per expansion would cost a symbol each time paged code containing
; a do is rebuilt and expanded again.)
(define *do-loop* (gensym))
(define (do-step spec) (if (cddr spec) (caddr spec) (car spec)))
(defmacro do (specs test-clause . commands)
  (loop-expansion *do-loop* (map car specs) (map cadr specs)
    `((if ,(car test-clause)
          (begin (void) ,@(cdr test-clause))
          (begin ,@commands (,*do-loop* ,@(map do-step specs)))))))
;
; (equal? a b): R7RS structural equality. Lists and pairs are equal when
; their elements are; everything else compares as eqv? does (numbers by
; type and value, symbols by identity). The cdr comparison is a tail call,
; so a list of any length compares in constant stack; only nesting in the
; car recurses. In Scheme rather than C: paged, it costs about one symbol.
(define (equal? a b)
  (cond ((eqv? a b) #t)
        ((pair? a) (and (pair? b) (equal? (car a) (car b)) (equal? (cdr a) (cdr b))))
        (else nil)))

; (number->string n [radix]): the text of a number as a symbol, as display
; prints it. With a radix of 2, 8 or 16 (any 2-16 works), an integer from
; -32767 to 32767 in that base, lowercase: (number->string 255 16) is ff.
; (A number->string result is a symbol, as there are no strings; explode
; gives its characters.)
(define (number->string n . radix)
  (if (or (null? radix) (= (car radix) 10))
      (symbol-append (+ n 0))
      (let ((r (car radix)))
        (cond ((< n 0) (symbol-append '- (number->string (- n) r)))
              ((= n 0) '|0|)
              (else (implode-symbol (radix-digits n r nil)))))))
(define (radix-digits n r acc)
  (if (= n 0)
      acc
      (radix-digits (quotient n r) r
                    (cons (integer->char (+ (remainder n r)
                                            (if (< (remainder n r) 10) 48 87)))
                          acc))))

; --- small arithmetic helpers ---
(define (inc n) (+ n 1))
(define (dec n) (- n 1))

; --- list algorithms ---
; Loops: each recursive call is a tail call, so none nests once per
; element (on the X16 a recursion that does stops at about 28 levels,
; "Recursion too deep"). map and filter collect their results in reverse
; and reverse them once at the end; reverse and append are C builtins
; (lists.c), so that costs no Scheme call per element. Only nil is false,
; so (if l ...) tests for a non-empty list without calling null?.
(define (foldl f acc l)
  (if l
      (foldl f (f acc (car l)) (cdr l))
      acc))
(define (map-onto f l acc)
  (if l (map-onto f (cdr l) (cons (f (car l)) acc)) (reverse acc)))
(define (map f l) (map-onto f l nil))
(define (filter-onto pred l acc)
  (if l
      (filter-onto pred (cdr l) (if (pred (car l)) (cons (car l) acc) acc))
      (reverse acc)))
(define (filter pred l) (filter-onto pred l nil))
(define (list-ref l n) (if (= n 0) (car l) (list-ref (cdr l) (- n 1))))
; my fingers know common lisp better...
(define (nth n l) (list-ref l n))

; (Trimmed from the prelude to save heap: member, cadddr, foldr.
;  Re-add if needed — they cost ~15-40 heap blocks each.)
(define (even? n) (zero? (remainder n 2)))
(define (odd? n) (not (even? n)))
(define (poweroff) (sys $FEC9 $00 $42 $01))
(define (cls) (void (sys $FFD2 147)))
