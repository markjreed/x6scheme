; Text I/O and Screen routines for the CommanderX16
; All routines work with Screencode character encoding, except `print`, `chrout` and `input_chars`,
; these work with ISO encoding instead (or PETSCII if you switch to that mode)

(define *default-width* 80)
(define *default-height* 60)
(define *color-to-charcode* 
    '($90 $05 $1c $9f $9c $1e $1f $9e $81 $95 $96 $97 $98 $99 $9a $9b))
(define (bell) (write-char 7))
(define (plot col row) (sys $FFF0 0 row col 0))
; (get-cursor) => (row column); PLOT with carry set returns them in X, Y
(define (get-cursor)
    (let ((r (sys $FFF0 0 0 0 1))) (list (cadr r) (caddr r))))
(define (get-row) (car (get-cursor)))
(define (get-column) (cadr (get-cursor)))
(define (set-column col) (sys $FFF0 0 (get-row) col 0))
(define (set-row row) (sys $FFF0 0 row (get-column) 0))
(define (color color) (write-char (nth color *color-to-charcode*)))
(define (color2 fg bg) 
    (write-char (nth bg *color-to-charcode*)) 
    (write-char 1)
    (write-char (nth fg *color-to-charcode*)))
(define (petscii) (write-char $8f))
(define (petscii-graphics) (petscii) (write-char $8e))
(define (petscii-text) (petscii) (write-char $0e))
(define (iso) (write-char $0f))
; (screen-size) => (columns rows); SCREEN returns them in X, Y
(define (screen-size)
    (let ((r (sys $FFED))) (list (cadr r) (caddr r))))
(define (width) (cadr (sys $FFED)))
(define (height) (caddr (sys $FFED)))
(define (waitkey) 
    ((lambda(a) (if (zero? a) (waitkey) a))(car (sys $FFE4))))
(define (write-literal-char a) (write-char $80) (write-char a))
