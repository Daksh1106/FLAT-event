#include "grammar.hpp"
#include "dot_style.hpp"

#include <cctype>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace flat_engine {

using flat_json::JsonArray;
using flat_json::JsonObject;
using flat_json::JsonValue;

namespace {

struct ExprTok {
    enum Kind { ID, NUM, PLUS, MINUS, MUL, DIV, LPAREN, RPAREN, END } kind;
    std::string lexeme;
    size_t pos;
};

std::vector<ExprTok> tokenize_expr(const std::string& input) {
    std::vector<ExprTok> toks;
    size_t i = 0;
    while (i < input.size()) {
        unsigned char uc = static_cast<unsigned char>(input[i]);
        if (std::isspace(uc)) {
            ++i;
            continue;
        }
        if (std::isalpha(uc) || uc == '_') {
            size_t start = i;
            while (i < input.size() && (std::isalnum(static_cast<unsigned char>(input[i])) || input[i] == '_')) {
                ++i;
            }
            toks.push_back({ExprTok::ID, input.substr(start, i - start), start});
        } else if (std::isdigit(uc)) {
            size_t start = i;
            while (i < input.size() && std::isdigit(static_cast<unsigned char>(input[i]))) ++i;
            if (i < input.size() && input[i] == '.' && i + 1 < input.size() &&
                std::isdigit(static_cast<unsigned char>(input[i + 1]))) {
                ++i;
                while (i < input.size() && std::isdigit(static_cast<unsigned char>(input[i]))) ++i;
            }
            toks.push_back({ExprTok::NUM, input.substr(start, i - start), start});
        } else {
            switch (input[i]) {
                case '+': toks.push_back({ExprTok::PLUS, "+", i}); break;
                case '-': toks.push_back({ExprTok::MINUS, "-", i}); break;
                case '*': toks.push_back({ExprTok::MUL, "*", i}); break;
                case '/': toks.push_back({ExprTok::DIV, "/", i}); break;
                case '(': toks.push_back({ExprTok::LPAREN, "(", i}); break;
                case ')': toks.push_back({ExprTok::RPAREN, ")", i}); break;
                default:
                    throw std::runtime_error("Unexpected character '" + std::string(1, input[i]) +
                                             "' at position " + std::to_string(i + 1) + ".");
            }
            ++i;
        }
    }
    toks.push_back({ExprTok::END, "", input.size()});
    return toks;
}

struct TreeNode {
    std::string label;
    bool is_terminal = false;
    std::vector<std::shared_ptr<TreeNode>> children;
};

using TreePtr = std::shared_ptr<TreeNode>;

TreePtr make_node(const std::string& lbl, bool term = false) {
    auto n = std::make_shared<TreeNode>();
    n->label = lbl;
    n->is_terminal = term;
    return n;
}

std::string tree_to_dot(const TreePtr& root) {
    std::ostringstream oss;
    oss << dot_header("TB");
    oss << "  node [shape=box, style=\"rounded,filled\", margin=\"0.12,0.06\"];\n";
    int next_id = 0;
    auto emit = [&](auto& self, const TreePtr& node) -> int {
        int id = next_id++;
        if (node->is_terminal) {
            oss << "  n" << id << " [label=\"" << dot_escape(node->label)
                << "\", fillcolor=\"#25231b\", color=\"#e59a3c\", fontcolor=\"#f5c57a\"];\n";
        } else {
            oss << "  n" << id << " [label=\"" << dot_escape(node->label)
                << "\", fillcolor=\"#1f2229\", color=\"#5b6273\", fontcolor=\"#ecebe6\"];\n";
        }
        for (const auto& ch : node->children) {
            int cid = self(self, ch);
            oss << "  n" << id << " -> n" << cid << ";\n";
        }
        return id;
    };
    if (root) emit(emit, root);
    oss << "}\n";
    return oss.str();
}

JsonValue tree_to_json(const TreePtr& root) {
    JsonObject obj;
    obj["label"] = root->label;
    obj["terminal"] = root->is_terminal;
    JsonArray ch;
    for (const auto& c : root->children) ch.push_back(tree_to_json(c));
    obj["children"] = ch;
    return obj;
}

// --- Unambiguous Precedence Grammar Parser ---
class UnambiguousParser {
    const std::vector<ExprTok>& toks_;
    size_t idx_ = 0;
    std::vector<std::string> rules_used_;

    const ExprTok& cur() const { return toks_[idx_]; }

public:
    explicit UnambiguousParser(const std::vector<ExprTok>& toks) : toks_(toks) {}

    const std::vector<std::string>& rules() const { return rules_used_; }

    TreePtr parse() {
        TreePtr root = parse_E();
        if (cur().kind != ExprTok::END) {
            throw std::runtime_error("Unexpected token '" + cur().lexeme + "' at position " +
                                     std::to_string(cur().pos + 1) + ".");
        }
        return root;
    }

    TreePtr parse_E() {
        TreePtr first_t = parse_T();
        auto left = make_node("E");
        left->children.push_back(first_t);
        rules_used_.push_back("E -> T");
        while (cur().kind == ExprTok::PLUS || cur().kind == ExprTok::MINUS) {
            ExprTok op = cur();
            ++idx_;
            TreePtr right = parse_T();
            auto parent = make_node("E");
            parent->children.push_back(left);
            parent->children.push_back(make_node(op.lexeme, true));
            parent->children.push_back(right);
            rules_used_.push_back("E -> E " + op.lexeme + " T");
            left = parent;
        }
        return left;
    }

    TreePtr parse_T() {
        TreePtr first_f = parse_F();
        auto left = make_node("T");
        left->children.push_back(first_f);
        rules_used_.push_back("T -> F");
        while (cur().kind == ExprTok::MUL || cur().kind == ExprTok::DIV) {
            ExprTok op = cur();
            ++idx_;
            TreePtr right = parse_F();
            auto parent = make_node("T");
            parent->children.push_back(left);
            parent->children.push_back(make_node(op.lexeme, true));
            parent->children.push_back(right);
            rules_used_.push_back("T -> T " + op.lexeme + " F");
            left = parent;
        }
        return left;
    }

    TreePtr parse_F() {
        auto f = make_node("F");
        if (cur().kind == ExprTok::ID) {
            rules_used_.push_back("F -> id (" + cur().lexeme + ")");
            f->children.push_back(make_node(cur().lexeme, true));
            ++idx_;
            return f;
        }
        if (cur().kind == ExprTok::NUM) {
            rules_used_.push_back("F -> num (" + cur().lexeme + ")");
            f->children.push_back(make_node(cur().lexeme, true));
            ++idx_;
            return f;
        }
        if (cur().kind == ExprTok::LPAREN) {
            rules_used_.push_back("F -> ( E )");
            f->children.push_back(make_node("(", true));
            ++idx_;
            f->children.push_back(parse_E());
            if (cur().kind != ExprTok::RPAREN) {
                throw std::runtime_error("Missing closing ')' after expression.");
            }
            f->children.push_back(make_node(")", true));
            ++idx_;
            return f;
        }
        throw std::runtime_error("Expected identifier, number, or '(' before '" +
                                 (cur().lexeme.empty() ? "end of input" : cur().lexeme) + "'.");
    }
};

// --- Ambiguous Grammar Parser: E -> E + E | E - E | E * E | E / E | ( E ) | id | num ---
// Generates all distinct parse trees (capped at 4) over token range [l, r)
std::vector<TreePtr> parse_ambiguous_range(const std::vector<ExprTok>& toks, size_t l, size_t r, int max_trees = 4) {
    std::vector<TreePtr> results;
    if (l >= r) return results;

    if (r - l == 1) {
        if (toks[l].kind == ExprTok::ID || toks[l].kind == ExprTok::NUM) {
            auto e = make_node("E");
            e->children.push_back(make_node(toks[l].lexeme, true));
            results.push_back(e);
        }
        return results;
    }

    // Check parenthesized ( E )
    if (toks[l].kind == ExprTok::LPAREN && toks[r - 1].kind == ExprTok::RPAREN) {
        auto inner = parse_ambiguous_range(toks, l + 1, r - 1, max_trees);
        for (const auto& t : inner) {
            auto e = make_node("E");
            e->children.push_back(make_node("(", true));
            e->children.push_back(t);
            e->children.push_back(make_node(")", true));
            results.push_back(e);
            if (static_cast<int>(results.size()) >= max_trees) return results;
        }
    }

    // Split at every top-level binary operator
    for (size_t k = l + 1; k + 1 < r; ++k) {
        auto kd = toks[k].kind;
        if (kd == ExprTok::PLUS || kd == ExprTok::MINUS || kd == ExprTok::MUL || kd == ExprTok::DIV) {
            auto lefts = parse_ambiguous_range(toks, l, k, 2);
            auto rights = parse_ambiguous_range(toks, k + 1, r, 2);
            for (const auto& lt : lefts) {
                for (const auto& rt : rights) {
                    auto e = make_node("E");
                    e->children.push_back(lt);
                    e->children.push_back(make_node(toks[k].lexeme, true));
                    e->children.push_back(rt);
                    results.push_back(e);
                    if (static_cast<int>(results.size()) >= max_trees) return results;
                }
            }
        }
    }
    return results;
}

std::string parenthesize_tree(const TreePtr& node) {
    if (node->is_terminal) return node->label;
    if (node->children.size() == 1) return parenthesize_tree(node->children[0]);
    if (node->children.size() == 3 && node->children[0]->label == "(") {
        return "(" + parenthesize_tree(node->children[1]) + ")";
    }
    if (node->children.size() == 3) {
        return "(" + parenthesize_tree(node->children[0]) + " " +
               node->children[1]->label + " " +
               parenthesize_tree(node->children[2]) + ")";
    }
    return "";
}

}  // namespace

JsonValue handle_grammar(const JsonValue& req) {
    std::string mode = req.get("mode").as_string("unambiguous");
    std::string expr = req.get("expression").as_string("a + b * c");

    try {
        auto toks = tokenize_expr(expr);
        if (toks.size() <= 1) {
            return JsonObject{{"ok", false}, {"valid", false}, {"error", "Expression cannot be empty."}};
        }

        if (mode == "ambiguous") {
            size_t n = toks.size() - 1;  // exclude END
            if (n > 15) {
                return JsonObject{
                    {"ok", false},
                    {"valid", false},
                    {"error", "For ambiguous enumeration, please keep expressions to at most 15 tokens."}
                };
            }
            auto trees = parse_ambiguous_range(toks, 0, n, 4);
            if (trees.empty()) {
                return JsonObject{
                    {"ok", true},
                    {"valid", false},
                    {"mode", "ambiguous"},
                    {"expression", expr},
                    {"error", "Expression is not generated by E -> E + E | E * E | ( E ) | id | num."}
                };
            }
            JsonArray tree_list;
            for (size_t i = 0; i < trees.size(); ++i) {
                tree_list.push_back(JsonObject{
                    {"index", static_cast<int>(i + 1)},
                    {"grouping", parenthesize_tree(trees[i])},
                    {"dot", tree_to_dot(trees[i])},
                    {"tree", tree_to_json(trees[i])}
                });
            }
            return JsonObject{
                {"ok", true},
                {"valid", true},
                {"mode", "ambiguous"},
                {"expression", expr},
                {"is_ambiguous", trees.size() > 1},
                {"tree_count", static_cast<int>(trees.size())},
                {"trees", tree_list},
                {"explanation", trees.size() > 1
                    ? "Ambiguity detected: " + std::to_string(trees.size()) +
                      " distinct parse trees exist for the same input! The grammar lacks precedence and associativity rules."
                    : "This input happens to have 1 parse tree, though the grammar itself is ambiguous for multi-operator inputs like 'a + b * c'."}
            };
        }

        // Unambiguous precedence grammar
        UnambiguousParser parser(toks);
        TreePtr root = parser.parse();
        JsonArray rules_arr;
        for (const auto& r : parser.rules()) rules_arr.push_back(r);

        return JsonObject{
            {"ok", true},
            {"valid", true},
            {"mode", "unambiguous"},
            {"expression", expr},
            {"is_ambiguous", false},
            {"grouping", parenthesize_tree(root)},
            {"rules_applied", rules_arr},
            {"dot", tree_to_dot(root)},
            {"tree", tree_to_json(root)},
            {"explanation", "Parsed uniquely under E/T/F precedence grammar: * and / bind tighter than + and -, and operators associate left-to-right."}
        };
    } catch (const std::exception& ex) {
        return JsonObject{
            {"ok", true},
            {"valid", false},
            {"mode", mode},
            {"expression", expr},
            {"error", ex.what()}
        };
    }
}

}  // namespace flat_engine
