#include "regex_module.hpp"
#include "dot_style.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <string>
#include <vector>

namespace flat_engine {

using flat_json::JsonArray;
using flat_json::JsonObject;
using flat_json::JsonValue;

namespace {

// --- Minimal Thompson NFA Regex Engine for Theoretical REs over {a, b, 0, 1, e} ---
struct NfaTransition {
    char symbol;  // '\0' represents epsilon
    int to;
};

struct ThompsonNFA {
    int start = 0;
    int accept = 0;
    std::vector<std::vector<NfaTransition>> adj;

    int new_state() {
        adj.emplace_back();
        return static_cast<int>(adj.size()) - 1;
    }
};

struct Frag {
    int start;
    int accept;
};

bool is_literal(char c) {
    return c == 'a' || c == 'b' || c == '0' || c == '1' || c == 'e';
}

std::string preprocess_regex(const std::string& raw) {
    std::string cleaned;
    for (char c : raw) {
        if (std::isspace(static_cast<unsigned char>(c))) continue;
        if (c == '+') c = '|';  // Allow '+' as union in theoretical notation
        cleaned += c;
    }
    if (cleaned.empty()) return cleaned;

    // Validate balanced parens and allowed characters
    int depth = 0;
    for (char c : cleaned) {
        if (c == '(') ++depth;
        else if (c == ')') {
            --depth;
            if (depth < 0) throw std::runtime_error("Unmatched ')' in regular expression.");
        } else if (!is_literal(c) && c != '|' && c != '*') {
            throw std::runtime_error(std::string("Unsupported symbol '") + c +
                                     "'. Theoretical tester supports {a, b, 0, 1}, 'e' (ε), '+', '|', '*', '(', ')'.");
        }
    }
    if (depth != 0) throw std::runtime_error("Unclosed '(' in regular expression.");

    // Insert explicit concatenation operator '.'
    std::string out;
    for (size_t i = 0; i < cleaned.size(); ++i) {
        char c1 = cleaned[i];
        out += c1;
        if (i + 1 < cleaned.size()) {
            char c2 = cleaned[i + 1];
            bool c1_ends = is_literal(c1) || c1 == ')' || c1 == '*';
            bool c2_starts = is_literal(c2) || c2 == '(';
            if (c1_ends && c2_starts) out += '.';
        }
    }
    return out;
}

int precedence(char op) {
    if (op == '*') return 3;
    if (op == '.') return 2;
    if (op == '|') return 1;
    return 0;
}

std::string to_postfix(const std::string& regex) {
    std::string explicit_re = preprocess_regex(regex);
    if (explicit_re.empty()) return "";
    std::string postfix;
    std::stack<char> ops;
    for (char c : explicit_re) {
        if (is_literal(c)) {
            postfix += c;
        } else if (c == '(') {
            ops.push(c);
        } else if (c == ')') {
            while (!ops.empty() && ops.top() != '(') {
                postfix += ops.top();
                ops.pop();
            }
            if (ops.empty()) throw std::runtime_error("Mismatched parentheses.");
            ops.pop();
        } else {
            while (!ops.empty() && ops.top() != '(' && precedence(ops.top()) >= precedence(c)) {
                postfix += ops.top();
                ops.pop();
            }
            ops.push(c);
        }
    }
    while (!ops.empty()) {
        if (ops.top() == '(') throw std::runtime_error("Mismatched parentheses.");
        postfix += ops.top();
        ops.pop();
    }
    return postfix;
}

ThompsonNFA compile_thompson(const std::string& regex) {
    ThompsonNFA nfa;
    std::string pf = to_postfix(regex);
    if (pf.empty()) {
        int s = nfa.new_state();
        nfa.start = s;
        nfa.accept = s;
        return nfa;
    }

    std::stack<Frag> st;
    for (char c : pf) {
        if (is_literal(c)) {
            int s = nfa.new_state();
            int a = nfa.new_state();
            nfa.adj[s].push_back({c == 'e' ? '\0' : c, a});
            st.push({s, a});
        } else if (c == '.') {
            if (st.size() < 2) throw std::runtime_error("Invalid concatenation syntax.");
            Frag f2 = st.top(); st.pop();
            Frag f1 = st.top(); st.pop();
            nfa.adj[f1.accept].push_back({'\0', f2.start});
            st.push({f1.start, f2.accept});
        } else if (c == '|') {
            if (st.size() < 2) throw std::runtime_error("Invalid union syntax.");
            Frag f2 = st.top(); st.pop();
            Frag f1 = st.top(); st.pop();
            int s = nfa.new_state();
            int a = nfa.new_state();
            nfa.adj[s].push_back({'\0', f1.start});
            nfa.adj[s].push_back({'\0', f2.start});
            nfa.adj[f1.accept].push_back({'\0', a});
            nfa.adj[f2.accept].push_back({'\0', a});
            st.push({s, a});
        } else if (c == '*') {
            if (st.empty()) throw std::runtime_error("Invalid Kleene star syntax.");
            Frag f = st.top(); st.pop();
            int s = nfa.new_state();
            int a = nfa.new_state();
            nfa.adj[s].push_back({'\0', f.start});
            nfa.adj[s].push_back({'\0', a});
            nfa.adj[f.accept].push_back({'\0', f.start});
            nfa.adj[f.accept].push_back({'\0', a});
            st.push({s, a});
        }
    }
    if (st.size() != 1) throw std::runtime_error("Malformed regular expression.");
    nfa.start = st.top().start;
    nfa.accept = st.top().accept;
    return nfa;
}

std::set<int> eps_closure(const ThompsonNFA& nfa, const std::set<int>& seed) {
    std::set<int> res = seed;
    std::queue<int> q;
    for (int s : seed) q.push(s);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (const auto& edge : nfa.adj[u]) {
            if (edge.symbol == '\0' && res.insert(edge.to).second) {
                q.push(edge.to);
            }
        }
    }
    return res;
}

bool match_thompson(const ThompsonNFA& nfa, const std::string& input) {
    std::set<int> cur = eps_closure(nfa, {nfa.start});
    for (char c : input) {
        std::set<int> moved;
        for (int u : cur) {
            for (const auto& edge : nfa.adj[u]) {
                if (edge.symbol == c) moved.insert(edge.to);
            }
        }
        cur = eps_closure(nfa, moved);
        if (cur.empty()) return false;
    }
    return cur.count(nfa.accept) > 0;
}

std::string render_thompson_dot(const ThompsonNFA& nfa, bool matched) {
    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    for (size_t i = 0; i < nfa.adj.size(); ++i) {
        bool is_acc = (static_cast<int>(i) == nfa.accept);
        std::string fill = is_acc ? (matched ? "#1c3829" : "#1f2229") : "#1f2229";
        std::string color = is_acc ? (matched ? "#3db87a" : "#e59a3c") : "#5b6273";
        dot << "  s" << i << " [shape=" << (is_acc ? "doublecircle" : "circle")
            << ", fillcolor=\"" << fill << "\", color=\"" << color << "\"];\n";
    }
    dot << "  start -> s" << nfa.start << " [color=\"#e59a3c\"];\n";
    for (size_t u = 0; u < nfa.adj.size(); ++u) {
        for (const auto& e : nfa.adj[u]) {
            std::string lbl = (e.symbol == '\0') ? "ε" : std::string(1, e.symbol);
            dot << "  s" << u << " -> s" << e.to << " [label=\"" << lbl << "\"";
            if (e.symbol == '\0') dot << ", style=dashed, color=\"#e59a3c\"";
            dot << "];\n";
        }
    }
    dot << "}\n";
    return dot.str();
}

// --- Lexical Pattern Classifiers ---
bool is_identifier(const std::string& s) {
    if (s.empty()) return false;
    unsigned char c0 = static_cast<unsigned char>(s[0]);
    if (!std::isalpha(c0) && c0 != '_') return false;
    for (size_t i = 1; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (!std::isalnum(c) && c != '_') return false;
    }
    return true;
}

bool is_integer(const std::string& s) {
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') {
        if (s.size() == 1) return false;
        i = 1;
    }
    for (; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

bool is_decimal(const std::string& s) {
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') i = 1;
    size_t digits_before = 0, digits_after = 0;
    bool seen_dot = false;
    for (; i < s.size(); ++i) {
        if (s[i] == '.') {
            if (seen_dot) return false;
            seen_dot = true;
        } else if (std::isdigit(static_cast<unsigned char>(s[i]))) {
            if (seen_dot) ++digits_after;
            else ++digits_before;
        } else {
            return false;
        }
    }
    return seen_dot && digits_before > 0 && digits_after > 0;
}

std::string classify_operator(const std::string& s) {
    static const std::map<std::string, std::string> ops = {
        {"+", "Arithmetic Addition"}, {"-", "Arithmetic Subtraction"},
        {"*", "Arithmetic Multiplication"}, {"/", "Arithmetic Division"},
        {"%", "Arithmetic Modulo"}, {"=", "Assignment"},
        {"==", "Relational Equal"}, {"!=", "Relational Not Equal"},
        {"<", "Relational Less Than"}, {">", "Relational Greater Than"},
        {"<=", "Relational Less or Equal"}, {">=", "Relational Greater or Equal"},
        {"&&", "Logical AND"}, {"||", "Logical OR"}, {"!", "Logical NOT"},
        {"++", "Increment"}, {"--", "Decrement"}
    };
    auto it = ops.find(s);
    return it != ops.end() ? it->second : "";
}

JsonValue handle_test_patterns(const JsonValue& req) {
    std::string token = req.get("token").as_string("");
    std::string custom_re = req.get("regex").as_string("(a|b)*abb");
    std::string test_str = req.get("test_string").as_string("aabb");

    bool id_ok = is_identifier(token);
    bool int_ok = is_integer(token);
    bool dec_ok = is_decimal(token);
    std::string op_kind = classify_operator(token);
    bool op_ok = !op_kind.empty();

    std::string primary_class = "Unrecognized Token";
    if (op_ok) primary_class = "Operator (" + op_kind + ")";
    else if (id_ok) primary_class = "Identifier";
    else if (int_ok) primary_class = "Integer Constant";
    else if (dec_ok) primary_class = "Decimal Constant";

    JsonObject res;
    res["ok"] = true;
    res["mode"] = "test_patterns";
    res["token"] = token;
    res["primary_classification"] = primary_class;
    res["checks"] = JsonArray{
        JsonObject{{"name", "Identifier"}, {"pattern", "[a-zA-Z_][a-zA-Z0-9_]*"}, {"matched", id_ok}},
        JsonObject{{"name", "Integer Constant"}, {"pattern", "[+-]?[0-9]+"}, {"matched", int_ok}},
        JsonObject{{"name", "Decimal Constant"}, {"pattern", "[+-]?[0-9]+\\.[0-9]+"}, {"matched", dec_ok}},
        JsonObject{{"name", "Programming Operator"}, {"pattern", "+|-|*|/|%|==|!=|<=|>=|&&||||="}, {"matched", op_ok}}
    };

    try {
        ThompsonNFA nfa = compile_thompson(custom_re);
        bool re_match = match_thompson(nfa, test_str);
        res["regex_ok"] = true;
        res["regex"] = custom_re;
        res["test_string"] = test_str;
        res["regex_matched"] = re_match;
        res["nfa_states"] = static_cast<int>(nfa.adj.size());
        res["dot"] = render_thompson_dot(nfa, re_match);
    } catch (const std::exception& ex) {
        res["regex_ok"] = false;
        res["regex_error"] = ex.what();
    }
    return res;
}

void generate_strings(int max_len, std::vector<std::string>& out) {
    out.push_back("");
    std::vector<std::string> prev = {""};
    for (int len = 1; len <= max_len; ++len) {
        std::vector<std::string> next;
        for (const auto& s : prev) {
            next.push_back(s + "a");
            next.push_back(s + "b");
        }
        out.insert(out.end(), next.begin(), next.end());
        prev = std::move(next);
    }
}

JsonValue handle_algebraic_laws(const JsonValue& req) {
    std::string law_id = req.get("law").as_string("sum_star");
    struct LawDef {
        std::string title;
        std::string lhs;
        std::string rhs;
        std::string explanation;
    };
    static const std::map<std::string, LawDef> laws = {
        {"commutativity", {"Commutativity of Union", "a|b", "b|a", "L + M = M + L: union order does not alter the recognized language."}},
        {"idempotence", {"Idempotence of Union", "a|a", "a", "L + L = L: repeating the same regular expression under union adds no new strings."}},
        {"star_idempotence", {"Idempotence of Kleene Star", "(a*)*", "a*", "(L*)* = L*: taking the Kleene closure of an already closed language adds nothing new."}},
        {"sum_star", {"Denesting Sum-Star Identity", "(a|b)*", "(a*b*)*", "(L + M)* = (L* M*)*: arbitrary interleavings of a and b match both expressions."}},
        {"distributivity", {"Left Distributivity", "a(a|b)", "aa|ab", "L(M + N) = LM + LN: concatenation distributes over union."}},
        {"epsilon_identity", {"Identity for Concatenation", "e(a|b)", "a|b", "εL = L: concatenating the empty-string language ε leaves L unchanged."}}
    };
    auto it = laws.find(law_id);
    if (it == laws.end()) it = laws.find("sum_star");

    const auto& law = it->second;
    ThompsonNFA nfa_lhs = compile_thompson(law.lhs);
    ThompsonNFA nfa_rhs = compile_thompson(law.rhs);

    std::vector<std::string> corpus;
    generate_strings(4, corpus);  // 31 strings of length 0..4

    JsonArray samples;
    bool all_equal = true;
    for (const auto& w : corpus) {
        bool l = match_thompson(nfa_lhs, w);
        bool r = match_thompson(nfa_rhs, w);
        if (l != r) all_equal = false;
        if (l || r || w.size() <= 2) {
            samples.push_back(JsonObject{
                {"string", w.empty() ? "ε" : w},
                {"lhs_match", l},
                {"rhs_match", r},
                {"agree", l == r}
            });
        }
    }

    return JsonObject{
        {"ok", true},
        {"mode", "algebraic_laws"},
        {"law_id", it->first},
        {"title", law.title},
        {"lhs", law.lhs},
        {"rhs", law.rhs},
        {"explanation", law.explanation},
        {"tested_count", static_cast<int>(corpus.size())},
        {"equivalent_on_corpus", all_equal},
        {"samples", samples}
    };
}

JsonValue handle_minimize_dfa(const JsonValue& req) {
    std::string test_input = req.get("input").as_string("ba");
    for (char c : test_input) {
        if (c != 'a' && c != 'b') {
            return JsonObject{{"ok", false}, {"error", "Input string must use alphabet {a, b}."}};
        }
    }

    // 5-state DFA where q1≡q2 and q3≡q4 -> minimizes to 3 states
    const int N = 5;
    std::vector<std::string> names = {"q0", "q1", "q2", "q3", "q4"};
    std::vector<int> acc = {0, 0, 0, 1, 1};
    // trans[state][sym]: 0='a', 1='b'
    int trans[5][2] = {
        {1, 2},  // q0: a->q1, b->q2
        {3, 1},  // q1: a->q3, b->q1
        {4, 2},  // q2: a->q4, b->q2
        {3, 3},  // q3: a->q3, b->q3
        {4, 4}   // q4: a->q4, b->q4
    };

    // Table-filling algorithm storing shortest distinguishing witness string
    std::vector<std::vector<int>> dist(N, std::vector<int>(N, 0));
    std::vector<std::vector<std::string>> witness(N, std::vector<std::string>(N, ""));

    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < i; ++j) {
            if (acc[i] != acc[j]) {
                dist[i][j] = dist[j][i] = 1;
                witness[i][j] = witness[j][i] = "ε";
            }
        }
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j < i; ++j) {
                if (dist[i][j]) continue;
                for (int sym = 0; sym < 2; ++sym) {
                    int ni = trans[i][sym];
                    int nj = trans[j][sym];
                    if (ni != nj && dist[ni][nj]) {
                        dist[i][j] = dist[j][i] = 1;
                        std::string w = std::string(1, sym == 0 ? 'a' : 'b') +
                                        (witness[ni][nj] == "ε" ? "" : witness[ni][nj]);
                        witness[i][j] = witness[j][i] = w;
                        changed = true;
                        break;
                    }
                }
            }
        }
    }

    // Build equivalence classes (Myhill-Nerode partitions)
    std::vector<int> rep(N, -1);
    std::vector<std::vector<int>> classes;
    for (int i = 0; i < N; ++i) {
        if (rep[i] != -1) continue;
        int cid = static_cast<int>(classes.size());
        classes.emplace_back();
        for (int j = i; j < N; ++j) {
            if (!dist[i][j]) {
                rep[j] = cid;
                classes.back().push_back(j);
            }
        }
    }

    JsonArray pair_table;
    for (int i = 1; i < N; ++i) {
        for (int j = 0; j < i; ++j) {
            pair_table.push_back(JsonObject{
                {"pair", "(" + names[j] + ", " + names[i] + ")"},
                {"distinguishable", dist[i][j] != 0},
                {"witness", dist[i][j] ? witness[i][j] : "≡ (Indistinguishable)"}
            });
        }
    }

    JsonArray eq_classes;
    std::vector<std::string> min_names;
    for (size_t cid = 0; cid < classes.size(); ++cid) {
        std::ostringstream oss;
        oss << "{";
        for (size_t k = 0; k < classes[cid].size(); ++k) {
            if (k > 0) oss << ", ";
            oss << names[classes[cid][k]];
        }
        oss << "}";
        std::string mname = "M" + std::to_string(cid);
        min_names.push_back(mname);
        eq_classes.push_back(JsonObject{
            {"min_state", mname},
            {"original_states", oss.str()},
            {"accepting", acc[classes[cid][0]] != 0}
        });
    }

    // Simulate test_input on original & minimized DFA
    int orig_state = 0;
    int min_state = rep[0];
    for (char c : test_input) {
        int sym = (c == 'a') ? 0 : 1;
        orig_state = trans[orig_state][sym];
        min_state = rep[trans[classes[min_state][0]][sym]];
    }

    // Original DFA DOT
    std::ostringstream orig_dot;
    orig_dot << dot_header("LR");
    orig_dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    for (int i = 0; i < N; ++i) {
        bool act = (i == orig_state);
        orig_dot << "  " << names[i] << " [shape=" << (acc[i] ? "doublecircle" : "circle")
                 << ", fillcolor=\"" << (act ? (acc[i] ? "#1c3829" : "#3a1e22") : "#1f2229")
                 << "\", color=\"" << (act ? (acc[i] ? "#3db87a" : "#e05a5a") : "#5b6273") << "\"];\n";
    }
    orig_dot << "  start -> q0 [color=\"#e59a3c\"];\n";
    for (int i = 0; i < N; ++i) {
        if (trans[i][0] == trans[i][1]) {
            orig_dot << "  " << names[i] << " -> " << names[trans[i][0]] << " [label=\"a, b\"];\n";
        } else {
            orig_dot << "  " << names[i] << " -> " << names[trans[i][0]] << " [label=\"a\"];\n";
            orig_dot << "  " << names[i] << " -> " << names[trans[i][1]] << " [label=\"b\"];\n";
        }
    }
    orig_dot << "}\n";

    // Minimized DFA DOT
    std::ostringstream min_dot;
    min_dot << dot_header("LR");
    min_dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    for (size_t cid = 0; cid < classes.size(); ++cid) {
        bool is_acc = acc[classes[cid][0]];
        bool act = (static_cast<int>(cid) == min_state);
        std::ostringstream lbl;
        lbl << min_names[cid] << "\\n{";
        for (size_t k = 0; k < classes[cid].size(); ++k) {
            if (k > 0) lbl << ",";
            lbl << names[classes[cid][k]];
        }
        lbl << "}";
        min_dot << "  " << min_names[cid] << " [label=\"" << lbl.str()
                << "\", shape=" << (is_acc ? "doublecircle" : "circle")
                << ", fillcolor=\"" << (act ? (is_acc ? "#1c3829" : "#3a1e22") : "#1f2229")
                << "\", color=\"" << (act ? (is_acc ? "#3db87a" : "#e05a5a") : "#5b6273") << "\"];\n";
    }
    min_dot << "  start -> " << min_names[rep[0]] << " [color=\"#e59a3c\"];\n";
    for (size_t cid = 0; cid < classes.size(); ++cid) {
        int sample = classes[cid][0];
        int ta = rep[trans[sample][0]];
        int tb = rep[trans[sample][1]];
        if (ta == tb) {
            min_dot << "  " << min_names[cid] << " -> " << min_names[ta] << " [label=\"a, b\"];\n";
        } else {
            min_dot << "  " << min_names[cid] << " -> " << min_names[ta] << " [label=\"a\"];\n";
            min_dot << "  " << min_names[cid] << " -> " << min_names[tb] << " [label=\"b\"];\n";
        }
    }
    min_dot << "}\n";

    return JsonObject{
        {"ok", true},
        {"mode", "minimize_dfa"},
        {"input", test_input},
        {"original_states", N},
        {"minimized_states", static_cast<int>(classes.size())},
        {"original_accepted", acc[orig_state] != 0},
        {"minimized_accepted", acc[classes[min_state][0]] != 0},
        {"pair_table", pair_table},
        {"equivalence_classes", eq_classes},
        {"original_dot", orig_dot.str()},
        {"minimized_dot", min_dot.str()}
    };
}

JsonValue handle_non_regular(const JsonValue& req) {
    int p = std::clamp(req.get("p").as_int(3), 1, 8);
    int x_len = std::clamp(req.get("x_len").as_int(1), 0, p - 1);
    int y_len = std::clamp(req.get("y_len").as_int(2), 1, p - x_len);
    int i_pump = std::clamp(req.get("i").as_int(2), 0, 5);

    std::string s = std::string(p, 'a') + std::string(p, 'b');
    std::string x = s.substr(0, x_len);
    std::string y = s.substr(x_len, y_len);
    std::string z = s.substr(x_len + y_len);

    std::string pumped = x;
    for (int k = 0; k < i_pump; ++k) pumped += y;
    pumped += z;

    int a_count = static_cast<int>(std::count(pumped.begin(), pumped.end(), 'a'));
    int b_count = static_cast<int>(std::count(pumped.begin(), pumped.end(), 'b'));
    bool in_language = (a_count == b_count);

    return JsonObject{
        {"ok", true},
        {"mode", "non_regular"},
        {"language", "L = { a^n b^n | n >= 0 }"},
        {"p", p},
        {"s", s},
        {"x", x.empty() ? "ε" : x},
        {"y", y},
        {"z", z},
        {"i", i_pump},
        {"pumped", pumped.empty() ? "ε" : pumped},
        {"a_count", a_count},
        {"b_count", b_count},
        {"in_language", in_language},
        {"proof", "Since |xy| <= p = " + std::to_string(p) + " and |y| = " + std::to_string(y_len) +
                      " >= 1, y consists solely of 'a's. Pumping y with i = " + std::to_string(i_pump) +
                      " yields " + std::to_string(a_count) + " 'a's and " + std::to_string(b_count) +
                      " 'b's. Because " + std::to_string(a_count) + " != " + std::to_string(b_count) +
                      ", xy^i z is NOT in L, contradicting the Pumping Lemma. Therefore L is not regular."}
    };
}

}  // namespace

JsonValue handle_regex(const JsonValue& req) {
    std::string action = req.get("action").as_string("test_patterns");
    if (action == "test_patterns") return handle_test_patterns(req);
    if (action == "algebraic_laws") return handle_algebraic_laws(req);
    if (action == "minimize_dfa") return handle_minimize_dfa(req);
    if (action == "non_regular") return handle_non_regular(req);
    return JsonObject{{"ok", false}, {"error", "Unknown regex action: " + action}};
}

}  // namespace flat_engine
