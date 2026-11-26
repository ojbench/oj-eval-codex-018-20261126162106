"""Run semantic regressions and smoke-test the supplied Scheme programs."""
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[1]
binary = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else root / "build/code").resolve()
cases = [
    ("(+) (*) (- 3) (/ 2) (+ 1/2 1/3) (/ 2 3 4)", "0\n1\n-3\n1/2\n5/6\n1/6\n"),
    ("(< 1 2 3) (>= 3 3 1) (= 1 2) (/ 1 0) (car 1)", "#t\n#t\n#f\nRuntimeError\nRuntimeError\n"),
    ("'(a b . c) '(a . b . c) (list? '(1 2)) (list? '(1 . 2))", "(a b . c)\nRuntimeError\n#t\n#f\n"),
    ("(and #f undefined) (or 7 undefined) (if #f undefined 8) (cond (#f 1) (else 2 3))", "#f\n7\n8\n3\n"),
    ("(define (fact n) (if (= n 0) 1 (* n (fact (- n 1))))) (fact 10)", "3628800\n"),
    ("(define (even n) (if (= n 0) #t (odd (- n 1)))) (define (odd n) (if (= n 0) #f (even (- n 1)))) (even 10000)", "#t\n"),
    ("(define (account b) (lambda (x) (set! b (+ b x)) b)) (define a (account 10)) (a 20) (a -25)", "30\n5\n"),
    ("(letrec ((a 1) (b a)) b) (letrec ((a 1) (b (lambda () a))) (b))", "RuntimeError\n1\n"),
    ("(let ((x 2)) (let ((f (lambda () x))) (let ((x 1)) (f)))) (((lambda (+) +) *) 2 3)", "2\n6\n"),
    ("(define x (list 1 2)) (define y x) (set-car! y 3) x (eq? x y) (eq? x (list 3 2))", "(3 2)\n#t\n#f\n"),
    ("(begin) (void) (display \"hello\") (display \" world\") (begin (void) 2)", "#<void>\nhello world2\n"),
    ("(let ([x 1] [y 2]) (+ x y)) ' (1 2) (exit) 99", "3\n(1 2)\n"),
]
for index, (source, expected) in enumerate(cases, 1):
    result = subprocess.run([binary], input=source, text=True, capture_output=True, timeout=5)
    assert result.returncode == 0 and result.stdout == expected, (index, result.stdout, expected, result.stderr)
files = sorted((root / "score/data").glob("*.in")) + sorted((root / "score/more-tests").glob("*.in"))
for path in files:
    with path.open() as source:
        result = subprocess.run([binary], stdin=source, capture_output=True, text=True, timeout=5)
    assert result.returncode == 0, (path, result.stderr)
    assert "RuntimeError" not in result.stdout, (path, result.stdout)
print(f"Passed {len(cases)} semantic regressions and {len(files)} supplied-input smoke tests.")
