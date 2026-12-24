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

; Routines for calculating the Rata Die: day count from RD 1 = 1 Jan 1 CE
; proleptic Gregorian date 

; The RD of the last day of the year
(define (rd-31-dec year)
    (+ (* 365 year) (quotient year 4) (- (quotient year 100)) (quotient year 400)))

; True if a year is leap in the Gregorian calendar
(define (leap? year)
    (and (= 0 (modulo year 4))
         (or (< 0 (modulo year 100))
             (= 0 (modulo year 400)))))

; The ordinal day of the year from 1 Jan = 1 through 31 Dec = 365 or 366
(define (day-of-year year month day)
    (+ (quotient (- (* 367 month) 362) 12)
       (cond ((<= month 2) 0) 
             ((leap? year) -1)
             (#t -2))
       day))

; And finally the RD for an arbitrary date
(define (rd year month day)
    (+ (rd-31-dec (dec year)) (day-of-year year month day)))

; which can be today
(define (today) (apply rd (take (current-date) 3)))
