#include "turing.hpp"
#include "dot_style.hpp"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace flat_engine {

using flat_json::JsonArray;
using flat_json::JsonObject;
using flat_json::JsonValue;

namespace {

std::string tape_to_string(const std::vector<char>& tape) {
    std::string s;
    for (char c : tape) s += c;
    return s;
}

JsonArray tape_to_array(const std::vector<char>& tape) {
    JsonArray arr;
    for (char c : tape) arr.push_back(std::string(1, c));
    return arr;
}

}  // namespace

JsonValue handle_turing(const JsonValue& req) {
    std::string input = req.get("input").as_string("111011");

    // Validate input alphabet {0, 1} and single separator format
    for (char c : input) {
        if (c != '0' && c != '1') {
            return JsonObject{
                {"ok", false},
                {"error", "Unary addition TM uses alphabet {0, 1} (e.g., 111011 for 3 + 2). Invalid symbol: '" +
                              std::string(1, c) + "'."}
            };
        }
    }
    if (input.size() > 30) {
        return JsonObject{{"ok", false}, {"error", "Please limit tape input to 30 symbols for clear visualization."}};
    }

    // Pad tape with blanks '_' for comfortable visual inspection
    std::vector<char> tape;
    tape.push_back('_');
    for (char c : input) tape.push_back(c);
    tape.push_back('_');
    tape.push_back('_');

    int head = 1;
    std::string state = "q0";
    JsonArray steps;
    const int MAX_STEPS = 200;
    int step_num = 0;

    auto record = [&](const std::string& rule, const std::string& note) {
        steps.push_back(JsonObject{
            {"step", step_num},
            {"state", state},
            {"head", head},
            {"tape", tape_to_array(tape)},
            {"tape_str", tape_to_string(tape)},
            {"rule", rule},
            {"note", note}
        });
    };

    record("INIT", "Head placed at first tape symbol; machine starts in q0.");

    while (state != "q_accept" && state != "q_reject" && step_num < MAX_STEPS) {
        if (head < 0) {
            tape.insert(tape.begin(), '_');
            head = 0;
        } else if (head >= static_cast<int>(tape.size())) {
            tape.push_back('_');
        }

        char read_sym = tape[head];
        ++step_num;

        if (state == "q0") {
            if (read_sym == '1') {
                tape[head] = '1';
                ++head;
                record("δ(q0, 1) = (q0, 1, R)", "Keep '1' from first operand and move Right.");
            } else if (read_sym == '0') {
                tape[head] = '1';
                ++head;
                state = "q1";
                record("δ(q0, 0) = (q1, 1, R)", "Overwrite separator '0' with '1' and move Right to q1.");
            } else {  // '_'
                state = "q_reject";
                record("δ(q0, _) = (q_reject, _, R)", "No '0' separator found; input is not valid m + n unary form.");
            }
        } else if (state == "q1") {
            if (read_sym == '1') {
                tape[head] = '1';
                ++head;
                record("δ(q1, 1) = (q1, 1, R)", "Scan past second operand '1's toward right blank.");
            } else if (read_sym == '_') {
                --head;
                state = "q2";
                record("δ(q1, _) = (q2, _, L)", "Reached right blank _; step Left to q2 to trim extra '1'.");
            } else {  // second '0'
                state = "q_reject";
                record("δ(q1, 0) = (q_reject, 0, R)", "Encountered unexpected second '0'; rejecting malformed input.");
            }
        } else if (state == "q2") {
            if (read_sym == '1') {
                tape[head] = '_';
                --head;
                state = "q_accept";
                record("δ(q2, 1) = (q_accept, _, L)", "Erase extra trailing '1' -> unary sum complete, halt in q_accept.");
            } else {
                state = "q_reject";
                record("δ(q2, " + std::string(1, read_sym) + ") = (q_reject, _, L)", "Unexpected symbol in q2.");
            }
        }
    }

    bool accepted = (state == "q_accept");
    // Compute operand counts and final unary result
    size_t zero_pos = input.find('0');
    int op1 = (zero_pos == std::string::npos) ? 0 : static_cast<int>(zero_pos);
    int op2 = (zero_pos == std::string::npos) ? 0 : static_cast<int>(input.size() - zero_pos - 1);
    int result_ones = static_cast<int>(std::count(tape.begin(), tape.end(), '1'));

    std::ostringstream dot;
    dot << dot_header("LR");
    dot << "  start [shape=point, width=0.1, color=\"#e59a3c\"];\n";
    dot << "  q0 [shape=circle, fillcolor=\"#1f2229\", color=\"#e59a3c\"];\n";
    dot << "  q1 [shape=circle, fillcolor=\"#1f2229\", color=\"#5b6273\"];\n";
    dot << "  q2 [shape=circle, fillcolor=\"#1f2229\", color=\"#5b6273\"];\n";
    dot << "  q_accept [shape=doublecircle, fillcolor=\"" << (accepted ? "#1c3829" : "#1f2229")
        << "\", color=\"" << (accepted ? "#3db87a" : "#5b6273") << "\"];\n";
    dot << "  start -> q0 [color=\"#e59a3c\"];\n";
    dot << "  q0 -> q0 [label=\"1 / 1, R\"];\n";
    dot << "  q0 -> q1 [label=\"0 / 1, R\"];\n";
    dot << "  q1 -> q1 [label=\"1 / 1, R\"];\n";
    dot << "  q1 -> q2 [label=\"_ / _, L\"];\n";
    dot << "  q2 -> q_accept [label=\"1 / _, L\"];\n";
    dot << "}\n";

    std::string final_tape;
    for (char c : tape) {
        if (c != '_') final_tape += c;
    }

    return JsonObject{
        {"ok", true},
        {"mode", "unary_add"},
        {"input", input},
        {"accepted", accepted},
        {"final_state", state},
        {"operand_1", op1},
        {"operand_2", op2},
        {"result_unary", final_tape.empty() ? "ε (0)" : final_tape},
        {"result_decimal", result_ones},
        {"steps", steps},
        {"dot", dot.str()}
    };
}

}  // namespace flat_engine
