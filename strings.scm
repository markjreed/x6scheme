; Symbol ("string") utilities. Symbols stand in for strings; a character is
; a one-character symbol, as with explode and integer->char.

; (split sym sep): the pieces of sym's name between occurrences of the
; character sep, in order. A piece that spells an integer is that integer,
; as with implode, so (split (version) '|.|) gives (0 19 5); other pieces,
; including decimal text such as 1.5, are symbols. An empty piece is ||, so
; (split '|a,,b| '|,|) gives (a || b). sym may also be an integer.
(define (split sym sep)
    (let loop ((cs (explode sym)) (piece nil) (out nil))
        (cond ((null? cs) (reverse (cons (split-piece piece) out)))
              ((eq? (car cs) sep) (loop (cdr cs) nil (cons (split-piece piece) out)))
              (else (loop (cdr cs) (cons (car cs) piece) out)))))

; One piece of split, from its characters in reverse order.
(define (split-piece rev) (if (null? rev) '|| (implode (reverse rev))))
