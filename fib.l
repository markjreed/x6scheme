(def fib (lambda (n)
    (if (< n 0)
        (- (fib (+ n 2)) (fib (+ n 1)))
        (if (< n 2) 
            n
            (+ (fib (- n 2)) (fib (- n 1)))))))
