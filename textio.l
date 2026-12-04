; Text I/O and Screen routines for the CommanderX16
; All routines work with Screencode character encoding, except `print`, `chrout` and `input_chars`,
; these work with ISO encoding instead (or PETSCII if you switch to that mode)

(define *default-width* 80)
(define *default-height* 60)
(define *color-to-charcode* 
    '($90 $05 $1c $9f $9c $1e $1f $9e $81 $95 $96 $97 $98 $99 $9a $9b))
(define bell (lambda () (write-char 7)))
(define plot (lambda (col row) (sys $FFF0 0 row col 0)))
; (get-cursor) => (row column); PLOT with carry set returns them in X, Y
(define get-cursor (lambda ()
    (let ((r (sys $FFF0 0 0 0 1))) (list (cadr r) (caddr r)))))
(define get-row (lambda () (car (get-cursor))))
(define get-column (lambda () (cadr (get-cursor))))
(define set-column (lambda (col) (sys $FFF0 0 (get-row) col 0)))
(define set-row (lambda (row) (sys $FFF0 0 row (get-column) 0)))
(define color (lambda (color) (write-char (nth color *color-to-charcode*))))
(define color2 (lambda (fg bg) 
    (write-char (nth bg *color-to-charcode*)) 
    (write-char 1)
    (write-char (nth fg *color-to-charcode*))))
(define petscii (lambda () (write-char $8f)))
(define petscii-graphics (lambda() (petscii) (write-char $8e)))
(define petscii-text (lambda() (petscii) (write-char $0e)))
(define iso (lambda() (write-char $0f)))
; (screen-size) => (columns rows); SCREEN returns them in X, Y
(define screen-size (lambda()
    (let ((r (sys $FFED))) (list (cadr r) (caddr r)))))
(define width (lambda() (cadr (sys $FFED))))
(define height (lambda() (caddr (sys $FFED))))
(define waitkey (lambda() 
    ((lambda(a) (if (zero? a) (waitkey) a))(car (sys $FFE4)))))
(define write-literal-char (lambda (a) (write-char $80) (write-char a)))
