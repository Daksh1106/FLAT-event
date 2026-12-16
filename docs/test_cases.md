# FLAT Syntax Lab — Test Cases and Observed Results

All automated test cases below were executed against the compiled C++17 engine (`build/flat_engine.exe`) through the Flask test client (`tests/test_engine_and_api.py`) using `pytest`, plus interactive browser verification on `http://127.0.0.1:5050`.

## 1. Central Programming Syntax Validator (`/api/validator`)

| ID | Input Statement | Expected Result | Actual Observed Output | Status |
|---|---|---|---|---|
| SV-01 | `int age = 20;` | Valid Declaration; 5 tokens; Parse Tree SVG | `valid: true`, 5 tokens, 0 errors, SVG generated | PASS |
| SV-02 | `float price = 25.5;` | Valid Declaration with `FLOAT_LITERAL` | `valid: true`, 5 tokens, 0 errors, SVG generated | PASS |
| SV-03 | `char grade = 'A';` | Valid Declaration with `CHAR_LITERAL` | `valid: true`, 5 tokens, 0 errors, SVG generated | PASS |
| SV-04 | `int sum = a + b;` | Valid Declaration with binary addition `Expr` | `valid: true`, 7 tokens, 0 errors, SVG generated | PASS |
| SV-05 | `age = 25;` | Valid Assignment statement | `valid: true`, 4 tokens, 0 errors, SVG generated | PASS |
| SV-06 | `int res = (a + b) * 2;` | Valid Parenthesized arithmetic expression | `valid: true`, 11 tokens, 0 errors, SVG generated | PASS |
| SV-07 | `int age = 20` | Invalid: missing semicolon `;` | `valid: false`, error at L1: missing `;` | PASS |
| SV-08 | `int 9age = 20;` | Invalid: identifier starting with digit | `valid: false`, `INVALID_TOKEN` (`9age`) detected | PASS |
| SV-09 | `int = 20;` | Invalid: missing identifier after type | `valid: false`, expected identifier, found `=` | PASS |
| SV-10 | `int sum = a + * b;` | Invalid: malformed expression (`*` after `+`) | `valid: false`, malformed expression diagnostic | PASS |
| SV-11 | `int sum = (a + b;` | Invalid: unclosed parenthesis `(` | `valid: false`, missing closing `)` diagnostic | PASS |
| SV-12 | `char g = 'AB';` | Invalid: malformed multi-char literal | `valid: false`, malformed char constant error | PASS |

## 2. Unit I — Finite Automata (`/api/unit1`)

| ID | Feature | Input | Expected Output | Actual Observed Output | Status |
|---|---|---|---|---|---|
| U1-01 | DFA Identifier | `count_1` | Accepted in `q1` | `accepted: true`, `final_state: "q1"`, SVG rendered | PASS |
| U1-02 | DFA Identifier | `9lives` | Rejected in `q_dead` | `accepted: false`, `final_state: "q_dead"` | PASS |
| U1-03 | NFA (`ends in ab`) | `aaab` | Accepted (`q2` in active set) | `accepted: true`, `{q0, q2}` active | PASS |
| U1-04 | NFA (`ends in ab`) | `aba` | Rejected | `accepted: false` | PASS |
| U1-05 | ε-NFA → DFA Conversion | `aab` (`a*b+`) | Both ε-NFA & converted DFA accept | `accepted: true`, `dfa_accepted: true`, both SVGs | PASS |

## 3. Unit II — Regular Expressions & Languages (`/api/unit2`)

| ID | Feature | Input | Expected Output | Actual Observed Output | Status |
|---|---|---|---|---|---|
| U2-01 | Token & Thompson NFA | `25.5`, `(a\|b)*abb` on `aabb` | `Decimal Constant` & NFA accepts | `Decimal Constant`, `regex_matched: true`, SVG | PASS |
| U2-02 | Algebraic Law | `(a\|b)* = (a*b*)*` | Equivalent on `{a, b}^<=4` | `equivalent_on_corpus: true` (31 strings) | PASS |
| U2-03 | DFA Minimization | `ba` on 5-state DFA | Minimizes 5 → 3 states; both accept | `original_states: 5`, `minimized_states: 3`, both accept | PASS |
| U2-04 | Non-Regularity ($a^nb^n$) | `p=3, |x|=1, |y|=2, i=2` | Pumped string $xy^2z \notin L$ | `in_language: false` (`a=5, b=3`) | PASS |

## 4. Unit III — Context-Free Grammars (`/api/unit3`)

| ID | Grammar Mode | Input | Expected Output | Actual Observed Output | Status |
|---|---|---|---|---|---|
| U3-01 | Unambiguous (E/T/F) | `a + b * c` | Unique tree `(a + (b * c))` | `valid: true`, `is_ambiguous: false`, `grouping: "(a + (b * c))"` | PASS |
| U3-02 | Ambiguous (`E->E+E\|E*E`) | `a + b * c` | 2 distinct parse trees | `valid: true`, `is_ambiguous: true`, `tree_count: 2` | PASS |
| U3-03 | Unambiguous (E/T/F) | `a + * b` | Syntax error | `valid: false`, error reported | PASS |

## 5. Unit IV — PDA & Turing Machines (`/api/unit4`)

| ID | Simulator | Input | Expected Output | Actual Observed Output | Status |
|---|---|---|---|---|---|
| U4-01 | PDA Balanced Parens | `({[]})` | Accepted; stack ends at `$` | `accepted: true`, SVG rendered | PASS |
| U4-02 | PDA Balanced Parens | `([)]` | Rejected (mismatch) | `accepted: false` | PASS |
| U4-03 | DPDA ($a^nb^n$) | `aaabbb` | Accepted | `accepted: true` | PASS |
| U4-04 | DPDA ($a^nb^n$) | `aba` | Rejected | `accepted: false` | PASS |
| U4-05 | TM Unary Addition | `111011` ($3+2$) | Halts in `q_accept` with `11111` (5) | `accepted: true`, `result_decimal: 5`, SVG rendered | PASS |
| U4-06 | TM Unary Addition | `111` (no `0`) | Halts in `q_reject` | `accepted: false`, `final_state: "q_reject"` | PASS |

## 6. Unit V — Properties of CFLs (`/api/unit5`)

| ID | Feature | Input | Expected Output | Actual Observed Output | Status |
|---|---|---|---|---|---|
| U5-01 | CFG → CNF | `S->ASA\|aB`, `A->B\|S`, `B->b\|eps` | Verified CNF output | `ok: true`, `verified: true` | PASS |
| U5-02 | CFG → CNF | `E->E+T\|T`, `T->T*F\|F`, `F->a` | Verified CNF output | `ok: true`, `verified: true` | PASS |
| U5-03 | CFG → GNF | `S->AB\|a`, `A->BS\|b`, `B->SA\|a` | Verified GNF (`A -> aα`) | `ok: true`, `verified: true` | PASS |
| U5-04 | CFG → GNF | `E->E+T\|T`, `T->T*F\|F`, `F->a` | Verified GNF (`A -> aα`) | `ok: true`, `verified: true` | PASS |
| U5-05 | CFL Pumping ($a^nb^nc^n$) | `p=3, start=1, |v|=1, |x|=1, |y|=1, i=2` | $uv^2xy^2z \notin L$ | `ok: true`, `in_language: false` | PASS |
