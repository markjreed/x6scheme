(define (current-date)
    (sys $ff50)
    (list (+ 1900 (peek $02)) (peek $03) (peek $04)
          (peek $05) (peek $06) (peek $07)))

; (time thunk): calls thunk and returns how many jiffies it took. The clock
; is 24 bits and wraps to 0 after 16777215 (about every 3.2 days), so a
; negative difference means one wrap: add 2^24. Past 32767 jiffies the
; result is a whole float, as current-jiffy's readings are.
(define (time thunk)
    (let* ((t0 (current-jiffy))
           (d (begin (thunk) (- (current-jiffy) t0))))
        (if (< d 0) (+ d 16777216) d)))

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
; (current-second): R7RS, an inexact number of seconds since the start of
; 1970 TAI. The X16's clock keeps a local time with no zone, so it is taken
; as UTC; TAI is 37 seconds ahead of UTC (since 2017). 719163 is the RD of
; 1 Jan 1970. Whole seconds only: the clock has no finer reading.
(define (current-second)
    (let ((d (current-date)))
      (+ (* 86400 (- (apply rd (take d 3)) 719163))
         (* 3600 (list-ref d 3)) (* 60 (list-ref d 4)) (list-ref d 5)
         37)))
