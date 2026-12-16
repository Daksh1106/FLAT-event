#include "automata.hpp"
#include "dot_style.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace flat_engine {

using flat_json::JsonArray;
using flat_json::JsonObject;
using flat_json::JsonValue;

namespace {

std::string format_set(const std::set<std::string>& s) {
    if (s.empty()) return "{}";
    std::ostringstream oss;
    oss << "{";
    bool first = true;
    for (const auto& item : s) {
        if (!first) oss << ", ";
        first = false;
        oss << item;
    }
    oss << "}";
    return oss.str();
}

JsonValue simulate_dfa_identifier(const std::string& input) {
    std::string state = "q0";
    JsonArray trace;
    bool rejected_early = false;

    for (size_t i = 0; i < input.size(); ++i) {
        unsigned char uc = static_cast<unsigned char>(input[i]);
        std::string cls;
        std::string next_state;
        if (std::isalpha(uc) || uc == '_') {
            cls = "letter | '_'";
            next_state = (state == "q_dead") ? "q_dead" : "q1";
        } else if (std::isdigit(uc)) {
            cls = "digit";
            next_state = (state == "q1") ? "q1" : "q_dead";
        } else {
            cls = "other";
            next_state = "q_dead";
        }
        if (next_state == "q_dead") rejected_early = true;

        JsonObject step;
        step["step"] = static_cast<int>(i + 1);
        step["char"] = std::string(1, input[i]);
        step["char_class"] = cls;
        step["from"] = state;
        step["to"] = next_state;
        trace.push_back(step);
        state = next_state;
    }

    bool accepted = (state == "q1");
    std::string reason;
    if (input.empty()) {
        reason = "Empty string ε is rejected because an identifier must contain at least one letter or underscore.";
    } else if (accepted) {
        reason = "Accepted: starts with a letter or underscore (q0 -> q1) and continues only with letters, digits, or underscores.";
    } else if (rejected_early && !std::isalpha(static_cast<unsigned char>(input[0])) && input[0] != '_') {
        reason = "Rejected: first character '" + std::string(1, input[0]) + "' is not a letter or underscore, entering trap state q_dead.";
    } else {
        reason = "Rejected: encountered an invalid symbol outside [a-zA-Z0-9_], transitioning into trap state q_dead.";
    }

    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    auto style_state = [&](const std::string& name, bool accepting) {
        std::string fill = "#1f2229";
        std::string color = "#5b6273";
        if (state == name) {
            fill = accepted ? "#1c3829" : "#3a1e22";
            color = accepted ? "#3db87a" : "#e05a5a";
        }
        dot << "  " << name << " [shape=" << (accepting ? "doublecircle" : "circle")
            << ", fillcolor=\"" << fill << "\", color=\"" << color << "\"];\n";
    };
    style_state("q0", false);
    style_state("q1", true);
    style_state("q_dead", false);
    dot << "  start -> q0 [color=\"#e59a3c\"];\n";
    dot << "  q0 -> q1 [label=\"[a-zA-Z_]\"];\n";
    dot << "  q0 -> q_dead [label=\"[0-9] / other\"];\n";
    dot << "  q1 -> q1 [label=\"[a-zA-Z0-9_]\"];\n";
    dot << "  q1 -> q_dead [label=\"other\"];\n";
    dot << "  q_dead -> q_dead [label=\"any\"];\n";
    dot << "}\n";

    JsonArray states = {"q0", "q1", "q_dead"};
    JsonArray accepting = {"q1"};
    JsonArray table;
    table.push_back(JsonObject{{"state", "q0 (Start)"}, {"letter_underscore", "q1"}, {"digit", "q_dead"}, {"other", "q_dead"}});
    table.push_back(JsonObject{{"state", "q1 (Accept)"}, {"letter_underscore", "q1"}, {"digit", "q1"}, {"other", "q_dead"}});
    table.push_back(JsonObject{{"state", "q_dead (Trap)"}, {"letter_underscore", "q_dead"}, {"digit", "q_dead"}, {"other", "q_dead"}});

    JsonObject res;
    res["ok"] = true;
    res["mode"] = "dfa_identifier";
    res["input"] = input;
    res["accepted"] = accepted;
    res["final_state"] = state;
    res["states"] = states;
    res["accepting_states"] = accepting;
    res["trace"] = trace;
    res["transition_table"] = table;
    res["reason"] = reason;
    res["dot"] = dot.str();
    return res;
}

JsonValue simulate_nfa_ends_ab(const std::string& input) {
    for (char c : input) {
        if (c != 'a' && c != 'b') {
            return JsonObject{
                {"ok", false},
                {"error", "NFA alphabet is {a, b}. Invalid character: '" + std::string(1, c) + "'."}
            };
        }
    }

    std::set<std::string> current = {"q0"};
    JsonArray trace;
    trace.push_back(JsonObject{
        {"step", 0},
        {"char", "start"},
        {"active_states", format_set(current)},
        {"detail", "Initial state {q0}"}
    });

    for (size_t i = 0; i < input.size(); ++i) {
        char ch = input[i];
        std::set<std::string> next;
        for (const auto& st : current) {
            if (st == "q0") {
                if (ch == 'a') {
                    next.insert("q0");
                    next.insert("q1");
                } else {
                    next.insert("q0");
                }
            } else if (st == "q1") {
                if (ch == 'b') {
                    next.insert("q2");
                }
            }
        }
        std::string detail = "From " + format_set(current) + " on '" + std::string(1, ch) + "' -> " + format_set(next);
        current = next;
        trace.push_back(JsonObject{
            {"step", static_cast<int>(i + 1)},
            {"char", std::string(1, ch)},
            {"active_states", format_set(current)},
            {"detail", detail}
        });
    }

    bool accepted = current.count("q2") > 0;
    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    for (const auto& s : {std::string("q0"), std::string("q1"), std::string("q2")}) {
        bool is_active = current.count(s) > 0;
        bool is_acc = (s == "q2");
        std::string fill = is_active ? (accepted && is_acc ? "#1c3829" : "#2d2518") : "#1f2229";
        std::string color = is_active ? (accepted && is_acc ? "#3db87a" : "#e59a3c") : "#5b6273";
        dot << "  " << s << " [shape=" << (is_acc ? "doublecircle" : "circle")
            << ", fillcolor=\"" << fill << "\", color=\"" << color << "\"];\n";
    }
    dot << "  start -> q0 [color=\"#e59a3c\"];\n";
    dot << "  q0 -> q0 [label=\"a, b\"];\n";
    dot << "  q0 -> q1 [label=\"a\"];\n";
    dot << "  q1 -> q2 [label=\"b\"];\n";
    dot << "}\n";

    return JsonObject{
        {"ok", true},
        {"mode", "nfa_ends_ab"},
        {"input", input},
        {"accepted", accepted},
        {"final_states", format_set(current)},
        {"trace", trace},
        {"reason", accepted
            ? "Accepted: at least one nondeterministic branch reached accepting state q2 (input ends with \"ab\")."
            : "Rejected: accepting state q2 is not among the active states after consuming the input."},
        {"dot", dot.str()}
    };
}

struct ENFA {
    std::vector<std::string> states;
    std::vector<std::string> alphabet;
    std::string start;
    std::set<std::string> accepting;
    std::map<std::string, std::map<std::string, std::set<std::string>>> transitions;
};

ENFA build_enfa(const std::string& preset) {
    ENFA m;
    if (preset == "signed_digits") {
        // Optional sign (+/-/eps) followed by digits (represented abstractly with 's' for sign, 'd' for digit)
        m.states = {"q0", "q1", "q2"};
        m.alphabet = {"+", "d"};
        m.start = "q0";
        m.accepting = {"q2"};
        m.transitions["q0"]["+"] = {"q1"};
        m.transitions["q0"]["eps"] = {"q1"};
        m.transitions["q1"]["d"] = {"q2"};
        m.transitions["q2"]["d"] = {"q2"};
        return m;
    }
    // Default: a* b+ over {a, b}
    m.states = {"q0", "q1", "q2"};
    m.alphabet = {"a", "b"};
    m.start = "q0";
    m.accepting = {"q2"};
    m.transitions["q0"]["a"] = {"q0"};
    m.transitions["q0"]["eps"] = {"q1"};
    m.transitions["q1"]["b"] = {"q2"};
    m.transitions["q2"]["b"] = {"q2"};
    return m;
}

std::set<std::string> epsilon_closure(const ENFA& m, const std::set<std::string>& seed) {
    std::set<std::string> closure = seed;
    std::queue<std::string> q;
    for (const auto& s : seed) q.push(s);
    while (!q.empty()) {
        std::string cur = q.front();
        q.pop();
        auto it_state = m.transitions.find(cur);
        if (it_state == m.transitions.end()) continue;
        auto it_eps = it_state->second.find("eps");
        if (it_eps == it_state->second.end()) continue;
        for (const auto& nxt : it_eps->second) {
            if (closure.insert(nxt).second) {
                q.push(nxt);
            }
        }
    }
    return closure;
}

std::set<std::string> move_set(const ENFA& m, const std::set<std::string>& states, const std::string& sym) {
    std::set<std::string> out;
    for (const auto& st : states) {
        auto it_state = m.transitions.find(st);
        if (it_state == m.transitions.end()) continue;
        auto it_sym = it_state->second.find(sym);
        if (it_sym == it_state->second.end()) continue;
        out.insert(it_sym->second.begin(), it_sym->second.end());
    }
    return out;
}

std::string render_enfa_dot(const ENFA& m, const std::set<std::string>& active, bool accepted) {
    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    for (const auto& s : m.states) {
        bool is_acc = m.accepting.count(s) > 0;
        bool is_act = active.count(s) > 0;
        std::string fill = is_act ? (accepted && is_acc ? "#1c3829" : "#2d2518") : "#1f2229";
        std::string color = is_act ? (accepted && is_acc ? "#3db87a" : "#e59a3c") : "#5b6273";
        dot << "  " << s << " [shape=" << (is_acc ? "doublecircle" : "circle")
            << ", fillcolor=\"" << fill << "\", color=\"" << color << "\"];\n";
    }
    dot << "  start -> " << m.start << " [color=\"#e59a3c\"];\n";
    for (const auto& [from, mp] : m.transitions) {
        for (const auto& [sym, targets] : mp) {
            std::string lbl = (sym == "eps") ? "ε" : sym;
            for (const auto& to : targets) {
                dot << "  " << from << " -> " << to << " [label=\"" << dot_escape(lbl) << "\"";
                if (sym == "eps") dot << ", style=dashed, color=\"#e59a3c\"";
                dot << "];\n";
            }
        }
    }
    dot << "}\n";
    return dot.str();
}

JsonValue simulate_enfa_and_convert(const std::string& preset, const std::string& input, bool include_conversion) {
    ENFA m = build_enfa(preset);
    for (char c : input) {
        std::string s(1, c);
        if (std::find(m.alphabet.begin(), m.alphabet.end(), s) == m.alphabet.end()) {
            return JsonObject{
                {"ok", false},
                {"error", "Invalid character '" + s + "' for alphabet " +
                              format_set(std::set<std::string>(m.alphabet.begin(), m.alphabet.end())) + "."}
            };
        }
    }

    // 1. Simulate ε-NFA
    std::set<std::string> cur = epsilon_closure(m, {m.start});
    JsonArray enfa_trace;
    enfa_trace.push_back(JsonObject{
        {"step", 0},
        {"char", "ε-closure(" + m.start + ")"},
        {"active_states", format_set(cur)},
        {"detail", "Initial ε-closure from " + m.start + " -> " + format_set(cur)}
    });
    for (size_t i = 0; i < input.size(); ++i) {
        std::string sym(1, input[i]);
        auto moved = move_set(m, cur, sym);
        auto closed = epsilon_closure(m, moved);
        std::string detail = "move(" + format_set(cur) + ", '" + sym + "') = " + format_set(moved) +
                             " -> ε-closure = " + format_set(closed);
        cur = closed;
        enfa_trace.push_back(JsonObject{
            {"step", static_cast<int>(i + 1)},
            {"char", sym},
            {"active_states", format_set(cur)},
            {"detail", detail}
        });
    }
    bool enfa_accepted = false;
    for (const auto& s : cur) {
        if (m.accepting.count(s)) enfa_accepted = true;
    }

    JsonObject out;
    out["ok"] = true;
    out["mode"] = include_conversion ? "enfa_to_dfa" : "enfa_demo";
    out["preset"] = preset;
    out["input"] = input;
    out["accepted"] = enfa_accepted;
    out["final_states"] = format_set(cur);
    out["trace"] = enfa_trace;
    out["enfa_dot"] = render_enfa_dot(m, cur, enfa_accepted);

    // 2. Subset construction: ε-NFA -> DFA
    std::map<std::set<std::string>, std::string> subset_names;
    std::vector<std::set<std::string>> subsets;
    std::queue<std::set<std::string>> pending;

    auto get_name = [&](const std::set<std::string>& st) -> std::string {
        auto it = subset_names.find(st);
        if (it != subset_names.end()) return it->second;
        std::string name = st.empty() ? "D_dead" : ("D" + std::to_string(subsets.size()));
        subset_names[st] = name;
        subsets.push_back(st);
        pending.push(st);
        return name;
    };

    std::set<std::string> dfa_start_set = epsilon_closure(m, {m.start});
    std::string dfa_start = get_name(dfa_start_set);

    std::map<std::string, std::map<std::string, std::string>> dfa_trans;
    std::set<std::string> dfa_accepting;
    JsonArray conversion_rows;

    while (!pending.empty()) {
        auto S = pending.front();
        pending.pop();
        std::string s_name = subset_names[S];
        bool is_acc = false;
        for (const auto& x : S) {
            if (m.accepting.count(x)) is_acc = true;
        }
        if (is_acc) dfa_accepting.insert(s_name);

        JsonObject row;
        row["dfa_state"] = s_name;
        row["nfa_subset"] = format_set(S);
        row["accepting"] = is_acc;
        JsonObject trans_obj;

        for (const auto& sym : m.alphabet) {
            auto mv = move_set(m, S, sym);
            auto next_sub = epsilon_closure(m, mv);
            std::string next_name = get_name(next_sub);
            dfa_trans[s_name][sym] = next_name;
            trans_obj[sym] = next_name + " " + format_set(next_sub);
        }
        row["transitions"] = trans_obj;
        conversion_rows.push_back(row);
    }

    // Simulate converted DFA on same input
    std::string dfa_cur = dfa_start;
    JsonArray dfa_trace;
    for (size_t i = 0; i < input.size(); ++i) {
        std::string sym(1, input[i]);
        std::string nxt = dfa_trans[dfa_cur][sym];
        dfa_trace.push_back(JsonObject{
            {"step", static_cast<int>(i + 1)},
            {"char", sym},
            {"from", dfa_cur},
            {"to", nxt}
        });
        dfa_cur = nxt;
    }
    bool dfa_accepted = dfa_accepting.count(dfa_cur) > 0;

    std::ostringstream dfa_dot;
    dfa_dot << dot_header("LR");
    dfa_dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    for (const auto& sub : subsets) {
        std::string name = subset_names[sub];
        bool is_acc = dfa_accepting.count(name) > 0;
        bool is_act = (name == dfa_cur);
        std::string fill = is_act ? (dfa_accepted ? "#1c3829" : "#3a1e22") : "#1f2229";
        std::string color = is_act ? (dfa_accepted ? "#3db87a" : "#e05a5a") : "#5b6273";
        dfa_dot << "  " << name << " [label=\"" << name << "\\n" << dot_escape(format_set(sub))
                << "\", shape=" << (is_acc ? "doublecircle" : "circle")
                << ", fillcolor=\"" << fill << "\", color=\"" << color << "\"];\n";
    }
    dfa_dot << "  start -> " << dfa_start << " [color=\"#e59a3c\"];\n";
    for (const auto& [from, mp] : dfa_trans) {
        std::map<std::string, std::vector<std::string>> grouped;
        for (const auto& [sym, to] : mp) grouped[to].push_back(sym);
        for (const auto& [to, syms] : grouped) {
            std::ostringstream lbl;
            for (size_t i = 0; i < syms.size(); ++i) {
                if (i > 0) lbl << ", ";
                lbl << syms[i];
            }
            dfa_dot << "  " << from << " -> " << to << " [label=\"" << dot_escape(lbl.str()) << "\"];\n";
        }
    }
    dfa_dot << "}\n";

    out["dfa_dot"] = dfa_dot.str();
    out["dfa_accepted"] = dfa_accepted;
    out["dfa_final_state"] = dfa_cur;
    out["dfa_trace"] = dfa_trace;
    out["conversion_table"] = conversion_rows;
    out["reason"] = enfa_accepted
        ? "Accepted by ε-NFA (" + format_set(cur) + ") and identically accepted by the subset-constructed DFA (" + dfa_cur + ")."
        : "Rejected by ε-NFA (" + format_set(cur) + ") and identically rejected by the subset-constructed DFA (" + dfa_cur + ").";
    return out;
}

}  // namespace

JsonValue handle_automata(const JsonValue& req) {
    std::string action = req.get("action").as_string("dfa_identifier");
    std::string input = req.get("input").as_string("");
    std::string preset = req.get("preset").as_string("a_star_b_plus");

    if (action == "dfa_identifier") {
        return simulate_dfa_identifier(input);
    }
    if (action == "nfa_ends_ab") {
        return simulate_nfa_ends_ab(input);
    }
    if (action == "enfa_demo") {
        return simulate_enfa_and_convert(preset, input, false);
    }
    if (action == "enfa_to_dfa") {
        return simulate_enfa_and_convert(preset, input, true);
    }
    return JsonObject{{"ok", false}, {"error", "Unknown automata action: " + action}};
}

}  // namespace flat_engine
