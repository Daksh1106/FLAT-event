# FLAT Syntax Lab — System Architecture

## 1. Overview
**FLAT Syntax Lab** is a local interactive educational software system built for second-year B.Tech Computer Science students studying Formal Language and Automata Theory (FLAT). It demonstrates how finite automata, regular expressions, context-free grammars, pushdown automata, Turing machines, and normal forms power lexical and syntactic validation of programming language statements.

## 2. Technology Stack
- **Frontend:** Semantic HTML5, modular CSS3 (Graphite Laboratory theme with dark/light color-scheme support), Vanilla ES6+ JavaScript.
- **Backend Web Tier:** Python 3.14 + Flask 3.1 (`app.py`, `engine.py`, `graphviz_helper.py`).
- **Core Algorithmic Engine:** C++17 (`cpp/*.cpp` compiled to `build/flat_engine.exe` via MinGW-w64 `g++`).
- **Diagram Rendering:** Graphviz `dot` CLI (`dot -Tsvg`) generating live SVG state diagrams and parse trees.
- **Persistence / External Services:** None (local, stateless JSON over stdin/stdout subprocesses).

## 3. Data Flow
```
Browser UI (HTML/CSS/JS)
   │  POST /api/<module> (JSON)
   ▼
Flask Route Handler (app.py)
   │  Validates request payload
   ▼
Subprocess Bridge (engine.py) ──stdin JSON──▶ build/flat_engine.exe (C++17)
   │                                              │ Executes FLAT algorithm
   │  ◀──────────stdout JSON──────────────────────┘ (trace, tokens, AST, DOT)
   ▼
Graphviz Helper (graphviz_helper.py)
   │  Passes DOT string via stdin to `dot -Tsvg`
   ▼
JSON Response to Frontend (SVG diagram + traces + diagnostics)
```

## 4. Module Breakdown
1. **Central Syntax Validator (`/validator`):** Lexer + recursive-descent parser for a C++-style subset (`int`, `float`, `char` declarations, assignments, arithmetic expressions, parentheses, semicolon checks).
2. **Unit I — Finite Automata (`/unit1`):** Identifier DFA, ending-in-`ab` NFA, optional-sign integer ε-NFA, and live subset construction (`ε-NFA → DFA`).
3. **Unit II — Regular Expressions & Languages (`/unit2`):** Lexical pattern tester (comparing regex vs theoretical FA), algebraic law verifier, table-filling DFA minimization + Myhill-Nerode distinguishability witnesses, and Pumping Lemma ($a^n b^n$) proof explorer.
4. **Unit III — Context-Free Grammars (`/unit3`):** Ambiguous vs. unambiguous precedence arithmetic CFG parser, leftmost derivations, and live Graphviz parse trees (dual trees on ambiguous expressions like `a + b * c`).
5. **Unit IV — PDA & Turing Machines (`/unit4`):** Balanced parentheses PDA with live stack + Instantaneous Descriptions, DPDA for $a^n b^n$, Single-Tape Turing Machine for unary addition ($1^m 0 1^n \to 1^{m+n}$), and Halting Problem undecidability walkthrough.
6. **Unit V — Properties of CFLs (`/unit5`):** Step-by-step CFG-to-CNF and CFG-to-GNF converters on supported grammar classes, plus CFL Pumping Lemma ($a^n b^n c^n$) adversary simulator.
