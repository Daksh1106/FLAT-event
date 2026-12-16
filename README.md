# FLAT Syntax Lab

**Design and Development of a Programming Language Syntax and Validation System Using Formal Language and Automata Theory**

An educational web application for second-year B.Tech Computer Science students demonstrating how Formal Language and Automata Theory (FLAT) powers lexical analysis, pattern matching, parsing, stack-based delimiter checking, Turing computation, and grammar normalization.

## Technology Stack
- **Frontend:** HTML5, CSS3, Vanilla JavaScript
- **Backend:** Python 3.14 + Flask 3.1
- **Core FLAT Processing Engine:** C++17 (invoked via Python `subprocess` using JSON stdin/stdout)
- **Visualization:** Graphviz (`dot -Tsvg`)
- **Database / Cloud Services:** None (local execution only)

## Project Structure
```text
FLAT-Syntax-Lab/
├── app.py                  # Flask server, page routes, and API endpoints
├── engine.py               # Python-to-C++ JSON subprocess bridge
├── graphviz_helper.py      # Graphviz DOT-to-SVG rendering helper
├── requirements.txt        # Python package dependencies
├── cpp/
│   ├── main.cpp            # JSON dispatcher entrypoint
│   ├── json_util.hpp       # Standalone C++17 JSON parser and serializer
│   ├── dot_style.hpp       # Shared Graphviz DOT styling helpers
│   ├── automata.cpp/.hpp   # Unit I: DFA, NFA, ε-NFA, Subset Construction
│   ├── regex_module.cpp/.hpp # Unit II: Patterns, Thompson NFA, Laws, Minimization, Pumping
│   ├── grammar.cpp/.hpp    # Unit III: Ambiguous & Unambiguous Arithmetic CFG Parsers
│   ├── pda.cpp/.hpp        # Unit IV: Balanced Parentheses PDA & DPDA (a^n b^n)
│   ├── turing.cpp/.hpp     # Unit IV: Unary Addition Turing Machine Simulator
│   ├── normal_forms.cpp/.hpp # Unit V: CFG->CNF, CFG->GNF, CFL Pumping Lemma
│   └── syntax_validator.cpp/.hpp # Central C++-style Lexer & Recursive-Descent Parser
├── templates/              # Jinja2 HTML templates (index, validator, unit1..unit5)
├── static/                 # Stylesheets, client JS, and report assets
├── build/                  # Compiled C++ executable (flat_engine.exe)
├── tests/                  # Automated pytest API & engine test suite
└── docs/                   # Architecture, test cases, and academic report
```

## Prerequisites
1. **Python 3.10+** with packages from `requirements.txt`
2. **C++17 compiler** (`g++`, e.g., MinGW-w64 or GCC)
3. **Graphviz** (`dot` CLI installed and accessible on PATH or `C:\Program Files\Graphviz\bin\dot.exe`)

## Setup & Execution
1. **Install Python dependencies:**
   ```powershell
   pip install -r requirements.txt
   ```
2. **Compile the C++ processing engine:**
   ```powershell
   g++ -std=c++17 -O2 -Wall -Wextra cpp/main.cpp cpp/automata.cpp cpp/regex_module.cpp cpp/grammar.cpp cpp/pda.cpp cpp/turing.cpp cpp/normal_forms.cpp cpp/syntax_validator.cpp -o build/flat_engine.exe
   ```
3. **Run automated tests:**
   ```powershell
   python -m pytest -v
   ```
4. **Start the local web application:**
   ```powershell
   python app.py
   ```
   Open `http://127.0.0.1:5050` in your browser.
