#include "pda.hpp"
#include "dot_style.hpp"

#include <sstream>
#include <string>
#include <vector>

namespace flat_engine {

using flat_json::JsonArray;
using flat_json::JsonObject;
using flat_json::JsonValue;

namespace {

std::string stack_to_string(const std::vector<char>& st) {
    // Top-of-stack on the left (standard FLAT Instantaneous Description notation)
    std::string s;
    for (auto it = st.rbegin(); it != st.rend(); ++it) {
        s += *it;
    }
    return s.empty() ? "ε" : s;
}

JsonArray stack_to_array(const std::vector<char>& st) {
    JsonArray arr;
    for (char c : st) arr.push_back(std::string(1, c));
    return arr;
}

bool is_open(char c) { return c == '(' || c == '[' || c == '{'; }
bool is_close(char c) { return c == ')' || c == ']' || c == '}'; }
char matching_open(char close_ch) {
    if (close_ch == ')') return '(';
    if (close_ch == ']') return '[';
    if (close_ch == '}') return '{';
    return '\0';
}

JsonValue simulate_balanced_parens(const std::string& input) {
    std::vector<char> st = {'$'};
    std::string state = "q0";
    JsonArray steps;
    bool rejected = false;
    std::string reason;

    auto record = [&](int idx, const std::string& ch_lbl, const std::string& rem,
                      const std::string& action, const std::string& detail) {
        std::string id_str = "(" + state + ", " + (rem.empty() ? "ε" : rem) + ", " + stack_to_string(st) + ")";
        steps.push_back(JsonObject{
            {"step", idx},
            {"state", state},
            {"input_char", ch_lbl},
            {"remaining", rem.empty() ? "ε" : rem},
            {"action", action},
            {"detail", detail},
            {"stack", stack_to_array(st)},
            {"stack_str", stack_to_string(st)},
            {"id", id_str}
        });
    };

    record(0, "start", input, "INIT", "Push bottom marker $ onto stack");

    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        std::string rem = input.substr(i + 1);
        if (is_open(c)) {
            st.push_back(c);
            record(static_cast<int>(i + 1), std::string(1, c), rem, "PUSH " + std::string(1, c),
                   "Opening delimiter '" + std::string(1, c) + "' pushed onto stack.");
        } else if (is_close(c)) {
            char need = matching_open(c);
            char top = st.back();
            if (top != need) {
                rejected = true;
                state = "q_reject";
                reason = (top == '$')
                    ? "Rejected at index " + std::to_string(i + 1) + ": unexpected closing '" +
                          std::string(1, c) + "' when stack has only bottom marker '$'."
                    : "Rejected at index " + std::to_string(i + 1) + ": closing '" + std::string(1, c) +
                          "' does not match stack top '" + std::string(1, top) + "'.";
                record(static_cast<int>(i + 1), std::string(1, c), rem, "REJECT", reason);
                break;
            }
            st.pop_back();
            record(static_cast<int>(i + 1), std::string(1, c), rem, "POP " + std::string(1, need),
                   "Matched '" + std::string(1, c) + "' with stack top '" + std::string(1, need) + "'.");
        } else {
            record(static_cast<int>(i + 1), std::string(1, c), rem, "NO-OP",
                   "Non-delimiter character '" + std::string(1, c) + "' leaves stack unchanged.");
        }
    }

    bool accepted = false;
    if (!rejected) {
        if (st.size() == 1 && st.back() == '$') {
            state = "q_accept";
            accepted = true;
            reason = "Accepted: input exhausted and stack returned to bottom marker '$'.";
            record(static_cast<int>(input.size() + 1), "ε", "", "ACCEPT", reason);
        } else {
            state = "q_reject";
            reason = "Rejected: input exhausted with unclosed delimiter '" + std::string(1, st.back()) +
                     "' remaining on the stack.";
            record(static_cast<int>(input.size() + 1), "ε", "", "REJECT", reason);
        }
    }

    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    dot << "  q0 [shape=circle, fillcolor=\"#1f2229\", color=\"#e59a3c\"];\n";
    dot << "  q_accept [shape=doublecircle, fillcolor=\"" << (accepted ? "#1c3829" : "#1f2229")
        << "\", color=\"" << (accepted ? "#3db87a" : "#5b6273") << "\"];\n";
    dot << "  start -> q0 [color=\"#e59a3c\"];\n";
    dot << "  q0 -> q0 [label=\"(, any / push(\\n[, any / push[\\n{, any / push{\\n), ( / pop\\n], [ / pop\\n}, { / pop\"];\n";
    dot << "  q0 -> q_accept [label=\"ε, $ / $ (Accept)\", style=dashed, color=\"#3db87a\"];\n";
    dot << "}\n";

    return JsonObject{
        {"ok", true},
        {"mode", "balanced_parens"},
        {"input", input},
        {"accepted", accepted},
        {"final_state", state},
        {"reason", reason},
        {"steps", steps},
        {"dot", dot.str()}
    };
}

JsonValue simulate_dpda_anbn(const std::string& input) {
    std::vector<char> st = {'$'};
    std::string state = "q0";
    JsonArray steps;
    bool rejected = false;
    std::string reason;

    auto record = [&](int idx, const std::string& ch_lbl, const std::string& rem,
                      const std::string& action, const std::string& detail) {
        std::string id_str = "(" + state + ", " + (rem.empty() ? "ε" : rem) + ", " + stack_to_string(st) + ")";
        steps.push_back(JsonObject{
            {"step", idx},
            {"state", state},
            {"input_char", ch_lbl},
            {"remaining", rem.empty() ? "ε" : rem},
            {"action", action},
            {"detail", detail},
            {"stack", stack_to_array(st)},
            {"stack_str", stack_to_string(st)},
            {"id", id_str}
        });
    };

    record(0, "start", input, "INIT", "DPDA starts in q0 with bottom marker $");

    if (input.empty()) {
        rejected = true;
        state = "q_reject";
        reason = "Rejected: L = { a^n b^n | n >= 1 } requires at least one 'a' followed by one 'b'.";
        record(1, "ε", "", "REJECT", reason);
    }

    for (size_t i = 0; i < input.size() && !rejected; ++i) {
        char c = input[i];
        std::string rem = input.substr(i + 1);
        if (c != 'a' && c != 'b') {
            rejected = true;
            state = "q_reject";
            reason = "Rejected: symbol '" + std::string(1, c) + "' is not in alphabet {a, b}.";
            record(static_cast<int>(i + 1), std::string(1, c), rem, "REJECT", reason);
            break;
        }
        if (state == "q0") {
            if (c == 'a') {
                st.push_back('A');
                record(static_cast<int>(i + 1), "a", rem, "PUSH A",
                       "Read 'a' in q0: push 'A' onto stack, remain in q0.");
            } else {  // c == 'b'
                if (st.back() != 'A') {
                    rejected = true;
                    state = "q_reject";
                    reason = "Rejected: encountered 'b' before any 'a' was pushed.";
                    record(static_cast<int>(i + 1), "b", rem, "REJECT", reason);
                    break;
                }
                state = "q1";
                st.pop_back();
                record(static_cast<int>(i + 1), "b", rem, "POP A, q0->q1",
                       "First 'b' transitions DPDA deterministically from q0 to q1 and pops 'A'.");
            }
        } else if (state == "q1") {
            if (c == 'a') {
                rejected = true;
                state = "q_reject";
                reason = "Rejected: 'a' cannot appear after 'b' in a^n b^n.";
                record(static_cast<int>(i + 1), "a", rem, "REJECT", reason);
                break;
            }
            if (st.back() != 'A') {
                rejected = true;
                state = "q_reject";
                reason = "Rejected: more 'b's than 'a's (stack underflow on $).";
                record(static_cast<int>(i + 1), "b", rem, "REJECT", reason);
                break;
            }
            st.pop_back();
            record(static_cast<int>(i + 1), "b", rem, "POP A",
                   "Read 'b' in q1: pop matching 'A'.");
        }
    }

    bool accepted = false;
    if (!rejected) {
        if (state == "q1" && st.size() == 1 && st.back() == '$') {
            state = "q2";
            accepted = true;
            reason = "Accepted: every 'a' pushed an 'A' and every 'b' popped one 'A', leaving only '$'.";
            record(static_cast<int>(input.size() + 1), "ε", "", "ACCEPT (q1->q2)", reason);
        } else {
            state = "q_reject";
            reason = (state == "q0")
                ? "Rejected: no 'b's read after 'a's."
                : "Rejected: more 'a's than 'b's (" + std::to_string(st.size() - 1) + " 'A's left on stack).";
            record(static_cast<int>(input.size() + 1), "ε", "", "REJECT", reason);
        }
    }

    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    dot << "  q0 [shape=circle, fillcolor=\"#1f2229\", color=\"#e59a3c\"];\n";
    dot << "  q1 [shape=circle, fillcolor=\"#1f2229\", color=\"#5b6273\"];\n";
    dot << "  q2 [shape=doublecircle, fillcolor=\"" << (accepted ? "#1c3829" : "#1f2229")
        << "\", color=\"" << (accepted ? "#3db87a" : "#5b6273") << "\"];\n";
    dot << "  start -> q0 [color=\"#e59a3c\"];\n";
    dot << "  q0 -> q0 [label=\"a, $ / A$\\na, A / AA\"];\n";
    dot << "  q0 -> q1 [label=\"b, A / ε\"];\n";
    dot << "  q1 -> q1 [label=\"b, A / ε\"];\n";
    dot << "  q1 -> q2 [label=\"ε, $ / $\", style=dashed, color=\"#3db87a\"];\n";
    dot << "}\n";

    return JsonObject{
        {"ok", true},
        {"mode", "dpda_anbn"},
        {"input", input},
        {"accepted", accepted},
        {"final_state", state},
        {"reason", reason},
        {"steps", steps},
        {"dot", dot.str()}
    };
}

}  // namespace

JsonValue handle_pda(const JsonValue& req) {
    std::string mode = req.get("mode").as_string("balanced_parens");
    std::string input = req.get("input").as_string("");
    if (mode == "dpda_anbn") return simulate_dpda_anbn(input);
    if (mode == "balanced_parens") return simulate_balanced_parens(input);
    return JsonObject{{"ok", false}, {"error", "Unknown PDA mode: " + mode}};
}

}  // namespace flat_engine
