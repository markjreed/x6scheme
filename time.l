(define (current-date)
    (sys $ff50)
    (list (+ 1900 (peek $02)) (peek $03) (peek $04)
          (peek $05) (peek $06) (peek $07)))

