(define (current-date)
    (sys $ff50)
    (list (+ 1900 (peek $02)) (peek $03) (peek $04)
          (peek $05) (peek $06) (peek $07)))

; (time thunk): calls thunk and returns how many jiffies it took. current-jiffy
; is only the low 15 bits of the clock, so the count wraps every 32,768 jiffies
; (about 9 minutes); masking the difference to 15 bits corrects one wrap.
; (modulo d 32768) can't do it: 32768 reads as a float, too big for modulo.
(define (time thunk)
    (let ((t0 (current-jiffy)))
        (thunk)
        (bitwise-and (- (current-jiffy) t0) $7fff)))
