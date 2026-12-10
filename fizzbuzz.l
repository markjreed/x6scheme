(load 'textio.l)

(define (fizz-or-buzz n) 
    (let ((result '||)) 
        (when (zero? (remainder n 3)) 
            (set! result '|Fizz|))
        (when (zero? (remainder n 5)) 
            (set! result (implode (list result '|Buzz|))))
        (if (eq? result '||) (set! result n))
        result))

(define (fizzbuzz) 
    (do ((i 1 (+ i 1)))
        ((> i 100) (void))
      (display (fizz-or-buzz i))
        (newline)))

; FizzBuzz 1-100 as a table of 10-character columns across the screen,
; numbered down the columns (col-major) or along the rows. Integer division
; throughout: (/ 100 8) would be the float 12.5.
(define (fizzbuzz-table col-major)
    (let* ((start-row (get-row))
           (columns (quotient (width) 10))
           (rows (quotient (+ 100 columns -1) columns)))   ; rounded up
        (do ((i 0 (+ i 1))) ((>= i rows))
            (do ((j 0 (+ j 1))) ((>= j columns))
                (let ((n (if col-major (+ (* j rows) i 1) (+ (* i columns) j 1))))
                    (when (<= n 100)
                        (plot (* j 10) (+ start-row i))
                        (display (fizz-or-buzz n))))))))
(define (fizzbuzz-col) (fizzbuzz-table #t))
(define (fizzbuzz-row) (fizzbuzz-table #f))
