; For the smoke test: the reader stops nested input with "Recursion too
; deep" (around 50 levels on the X16) instead of overflowing a stack.
(define nest40 (quote (((((((((((((((((((((((((((((((((((((((())))))))
))))))))))))))))))))))))))))))))))
(define nest60 (quote ((((((((((((((((((((((((((((((((((((((((((((((((
(((((((((((())))))))))))))))))))))))))))))))))))))))))))))))))))))))))
))))
(define after-nest 1)
