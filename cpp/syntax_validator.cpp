#include "syntax_validator.hpp"
#include "dot_style.hpp"

#include <cctype>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace flat_engine {

using flat_json::JsonArray;
using flat_json::JsonObject;
using flat_json::JsonValue;

namespace {

enum class TokType {
    KEYWORD,
    IDENTIFIER,
    INT_LITERAL,
    FLOAT_LITERAL,
    CHAR_LITERAL,
    ASSIGN,
    PLUS,
    MINUS,
    MUL,
    DIV,
    LPAREN,
    RPAREN,
    SEMICOLON,
    UNKNOWN,
    END_OF_INPUT
};

std::string tok_type_name(TokType t) {
    switch (t) {
        case TokType::KEYWORD: return "KEYWORD";
        case TokType::IDENTIFIER: return "IDENTIFIER";
        case TokType::INT_LITERAL: return "INT_LITERAL";
        case TokType::FLOAT_LITERAL: return "FLOAT_LITERAL";
        case TokType::CHAR_LITERAL: return "CHAR_LITERAL";
        case TokType::ASSIGN: return "ASSIGN_OP";
        case TokType::PLUS: return "ARITH_OP (+)";
        case TokType::MINUS: return "ARITH_OP (-)";
        case TokType::MUL: return "ARITH_OP (*)";
        case TokType::DIV: return "ARITH_OP (/)";
        case TokType::LPAREN: return "DELIMITER '('";
        case TokType::RPAREN: return "DELIMITER ')'";
        case TokType::SEMICOLON: return "DELIMITER ';'";
        case TokType::UNKNOWN: return "INVALID_TOKEN";
        case TokType::END_OF_INPUT: return "EOF";
    }
    return "UNKNOWN";
}

struct Token {
    TokType type;
    std::string lexeme;
    int line;
    int col;
    std::string note;
};

struct ParseError : public std::runtime_error {
    int line;
    int col;
    std::string expected;
    std::string found;
    std::string hint;

    ParseError(int l, int c, std::string exp, std::string fnd, std::string msg, std::string h)
        : std::runtime_error(std::move(msg)),
          line(l),
          col(c),
          expected(std::move(exp)),
          found(std::move(fnd)),
          hint(std::move(h)) {}
};

struct AstNode {
    std::string label;
    bool terminal = false;
    std::vector<std::shared_ptr<AstNode>> children;
};

using AstPtr = std::shared_ptr<AstNode>;

AstPtr mk(const std::string& lbl, bool term = false) {
    auto n = std::make_shared<AstNode>();
    n->label = lbl;
    n->terminal = term;
    return n;
}

std::vector<Token> tokenize(const std::string& src) {
    static const std::set<std::string> supported_keywords = {"int", "float", "char"};
    static const std::set<std::string> unsupported_keywords = {
        "for", "while", "do", "if", "else", "switch", "case", "return",
        "class", "struct", "void", "double", "bool", "string", "include"
    };

    std::vector<Token> tokens;
    size_t i = 0;
    int line = 1;
    int col = 1;

    while (i < src.size()) {
        char c = src[i];
        if (c == '\n') {
            ++line;
            col = 1;
            ++i;
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(c))) {
            ++col;
            ++i;
            continue;
        }
        // Single-line comment support //
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
            continue;
        }

        int start_col = col;
        unsigned char uc = static_cast<unsigned char>(c);

        if (std::isalpha(uc) || c == '_') {
            size_t start = i;
            while (i < src.size() && (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) {
                ++i;
                ++col;
            }
            std::string word = src.substr(start, i - start);
            if (supported_keywords.count(word)) {
                tokens.push_back({TokType::KEYWORD, word, line, start_col, "Supported type keyword"});
            } else if (unsupported_keywords.count(word)) {
                tokens.push_back({TokType::UNKNOWN, word, line, start_col,
                                  "Keyword '" + word + "' is outside the educational validator subset"});
            } else {
                tokens.push_back({TokType::IDENTIFIER, word, line, start_col, "Valid identifier"});
            }
        } else if (std::isdigit(uc)) {
            size_t start = i;
            while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                ++i;
                ++col;
            }
            // Check for invalid identifier starting with digit like 12abc
            if (i < src.size() && (std::isalpha(static_cast<unsigned char>(src[i])) || src[i] == '_')) {
                while (i < src.size() && (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) {
                    ++i;
                    ++col;
                }
                tokens.push_back({TokType::UNKNOWN, src.substr(start, i - start), line, start_col,
                                  "Invalid identifier: cannot start with a digit"});
            } else if (i < src.size() && src[i] == '.') {
                ++i;
                ++col;
                if (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                    while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                        ++i;
                        ++col;
                    }
                    if (i < src.size() && src[i] == '.') {
                        while (i < src.size() && (std::isdigit(static_cast<unsigned char>(src[i])) || src[i] == '.')) {
                            ++i;
                            ++col;
                        }
                        tokens.push_back({TokType::UNKNOWN, src.substr(start, i - start), line, start_col,
                                          "Malformed decimal literal (multiple decimal points)"});
                    } else {
                        tokens.push_back({TokType::FLOAT_LITERAL, src.substr(start, i - start), line, start_col,
                                          "Decimal constant"});
                    }
                } else {
                    tokens.push_back({TokType::UNKNOWN, src.substr(start, i - start), line, start_col,
                                      "Malformed decimal literal (digits required after '.')"});
                }
            } else {
                tokens.push_back({TokType::INT_LITERAL, src.substr(start, i - start), line, start_col,
                                  "Integer constant"});
            }
        } else if (c == '\'') {
            size_t start = i;
            ++i;
            ++col;
            if (i + 1 < src.size() && src[i] != '\'' && src[i] != '\n' && src[i + 1] == '\'') {
                i += 2;
                col += 2;
                tokens.push_back({TokType::CHAR_LITERAL, src.substr(start, i - start), line, start_col,
                                  "Character constant"});
            } else {
                while (i < src.size() && src[i] != '\'' && src[i] != '\n' && src[i] != ';') {
                    ++i;
                    ++col;
                }
                if (i < src.size() && src[i] == '\'') {
                    ++i;
                    ++col;
                }
                tokens.push_back({TokType::UNKNOWN, src.substr(start, i - start), line, start_col,
                                  "Malformed character constant (expected single character like 'A')"});
            }
        } else {
            ++i;
            ++col;
            switch (c) {
                case '=': tokens.push_back({TokType::ASSIGN, "=", line, start_col, "Assignment operator"}); break;
                case '+': tokens.push_back({TokType::PLUS, "+", line, start_col, "Addition operator"}); break;
                case '-': tokens.push_back({TokType::MINUS, "-", line, start_col, "Subtraction operator"}); break;
                case '*': tokens.push_back({TokType::MUL, "*", line, start_col, "Multiplication operator"}); break;
                case '/': tokens.push_back({TokType::DIV, "/", line, start_col, "Division operator"}); break;
                case '(': tokens.push_back({TokType::LPAREN, "(", line, start_col, "Opening parenthesis"}); break;
                case ')': tokens.push_back({TokType::RPAREN, ")", line, start_col, "Closing parenthesis"}); break;
                case ';': tokens.push_back({TokType::SEMICOLON, ";", line, start_col, "Statement terminator"}); break;
                default:
                    tokens.push_back({TokType::UNKNOWN, std::string(1, c), line, start_col,
                                      "Unexpected character '" + std::string(1, c) + "'"});
                    break;
            }
        }
    }

    tokens.push_back({TokType::END_OF_INPUT, "EOF", line, col, "End of input"});
    return tokens;
}

class StatementParser {
    const std::vector<Token>& toks_;
    size_t idx_ = 0;
    std::vector<std::string> trace_;

    const Token& cur() const { return toks_[idx_]; }

    void advance() {
        if (idx_ + 1 < toks_.size()) ++idx_;
    }

    void sync_to_next_statement() {
        while (cur().type != TokType::SEMICOLON && cur().type != TokType::END_OF_INPUT) {
            advance();
        }
        if (cur().type == TokType::SEMICOLON) advance();
    }

    AstPtr parse_factor() {
        auto f = mk("Factor");
        if (cur().type == TokType::UNKNOWN) {
            throw ParseError(cur().line, cur().col, "operand", cur().lexeme,
                             cur().note + " ('" + cur().lexeme + "').",
                             "Use a valid identifier (e.g., age), number (20, 25.5), or char ('A').");
        }
        if (cur().type == TokType::IDENTIFIER) {
            trace_.push_back("Factor -> IDENTIFIER (" + cur().lexeme + ")");
            f->children.push_back(mk(cur().lexeme, true));
            advance();
            return f;
        }
        if (cur().type == TokType::INT_LITERAL) {
            trace_.push_back("Factor -> INT_LITERAL (" + cur().lexeme + ")");
            f->children.push_back(mk(cur().lexeme, true));
            advance();
            return f;
        }
        if (cur().type == TokType::FLOAT_LITERAL) {
            trace_.push_back("Factor -> FLOAT_LITERAL (" + cur().lexeme + ")");
            f->children.push_back(mk(cur().lexeme, true));
            advance();
            return f;
        }
        if (cur().type == TokType::CHAR_LITERAL) {
            trace_.push_back("Factor -> CHAR_LITERAL (" + cur().lexeme + ")");
            f->children.push_back(mk(cur().lexeme, true));
            advance();
            return f;
        }
        if (cur().type == TokType::LPAREN) {
            trace_.push_back("Factor -> '(' Expr ')'");
            f->children.push_back(mk("(", true));
            advance();
            f->children.push_back(parse_expr());
            if (cur().type != TokType::RPAREN) {
                throw ParseError(cur().line, cur().col, "')'", cur().lexeme,
                                 "Missing closing parenthesis ')' before '" + cur().lexeme + "'.",
                                 "Ensure every '(' has a matching ')' before ';'.");
            }
            f->children.push_back(mk(")", true));
            advance();
            return f;
        }
        if (cur().type == TokType::SEMICOLON || cur().type == TokType::END_OF_INPUT) {
            throw ParseError(cur().line, cur().col, "expression operand", cur().lexeme,
                             "Malformed expression: expected an identifier, constant, or '(' before '" +
                                 cur().lexeme + "'.",
                             "Provide a value on the right-hand side of the operator or '='.");
        }
        throw ParseError(cur().line, cur().col, "expression operand", cur().lexeme,
                         "Malformed expression: unexpected token '" + cur().lexeme + "'.",
                         "Check for consecutive operators or invalid tokens inside the expression.");
    }

    AstPtr parse_term() {
        AstPtr left = mk("Term");
        left->children.push_back(parse_factor());
        trace_.push_back("Term -> Factor");
        while (cur().type == TokType::MUL || cur().type == TokType::DIV) {
            Token op = cur();
            advance();
            AstPtr right = parse_factor();
            auto parent = mk("Term");
            parent->children.push_back(left);
            parent->children.push_back(mk(op.lexeme, true));
            parent->children.push_back(right);
            trace_.push_back("Term -> Term '" + op.lexeme + "' Factor");
            left = parent;
        }
        return left;
    }

    AstPtr parse_expr() {
        AstPtr left = mk("Expr");
        left->children.push_back(parse_term());
        trace_.push_back("Expr -> Term");
        while (cur().type == TokType::PLUS || cur().type == TokType::MINUS) {
            Token op = cur();
            advance();
            AstPtr right = parse_term();
            auto parent = mk("Expr");
            parent->children.push_back(left);
            parent->children.push_back(mk(op.lexeme, true));
            parent->children.push_back(right);
            trace_.push_back("Expr -> Expr '" + op.lexeme + "' Term");
            left = parent;
        }
        return left;
    }

    AstPtr parse_statement(std::string& kind_out, int& stmt_line) {
        stmt_line = cur().line;
        if (cur().type == TokType::UNKNOWN) {
            throw ParseError(cur().line, cur().col, "type keyword or identifier", cur().lexeme,
                             cur().note + ".",
                             "Start statements with 'int', 'float', 'char', or a valid identifier.");
        }

        if (cur().type == TokType::KEYWORD) {
            kind_out = "Declaration";
            auto stmt = mk("DeclStmt");
            trace_.push_back("Stmt -> DeclStmt");
            trace_.push_back("Type -> '" + cur().lexeme + "'");
            stmt->children.push_back(mk(cur().lexeme, true));
            advance();

            if (cur().type == TokType::UNKNOWN) {
                throw ParseError(cur().line, cur().col, "identifier", cur().lexeme,
                                 "Invalid identifier '" + cur().lexeme + "': " + cur().note + ".",
                                 "Identifiers must start with [a-zA-Z_] followed by [a-zA-Z0-9_].");
            }
            if (cur().type != TokType::IDENTIFIER) {
                throw ParseError(cur().line, cur().col, "identifier", cur().lexeme,
                                 "Missing or invalid identifier after type keyword; found '" + cur().lexeme + "'.",
                                 "Write a variable name such as 'age', 'price', or 'grade' after the type.");
            }
            stmt->children.push_back(mk(cur().lexeme, true));
            advance();

            if (cur().type == TokType::ASSIGN) {
                stmt->children.push_back(mk("=", true));
                advance();
                stmt->children.push_back(parse_expr());
            } else if (cur().type != TokType::SEMICOLON) {
                if (cur().type == TokType::END_OF_INPUT || cur().line > stmt_line) {
                    throw ParseError(stmt_line, cur().col, "';'", cur().lexeme,
                                     "Missing semicolon ';' at the end of declaration.",
                                     "Terminate every C++-style statement with ';'.");
                }
                throw ParseError(cur().line, cur().col, "'=' or ';'", cur().lexeme,
                                 "Unexpected token '" + cur().lexeme + "' in declaration.",
                                 "Expected '=' for initialization or ';' to finish declaration.");
            }

            if (cur().type != TokType::SEMICOLON) {
                throw ParseError(stmt_line, cur().col, "';'", cur().lexeme,
                                 "Missing semicolon ';' after expression (found '" + cur().lexeme + "').",
                                 "Add ';' at the end of the statement.");
            }
            stmt->children.push_back(mk(";", true));
            advance();
            return stmt;
        }

        if (cur().type == TokType::IDENTIFIER) {
            kind_out = "Assignment";
            auto stmt = mk("AssignStmt");
            trace_.push_back("Stmt -> AssignStmt");
            stmt->children.push_back(mk(cur().lexeme, true));
            advance();

            if (cur().type != TokType::ASSIGN) {
                throw ParseError(cur().line, cur().col, "'='", cur().lexeme,
                                 "Expected '=' after identifier in assignment statement; found '" + cur().lexeme + "'.",
                                 "If declaring a variable, include a type ('int', 'float', 'char'); otherwise use '='.");
            }
            stmt->children.push_back(mk("=", true));
            advance();
            stmt->children.push_back(parse_expr());

            if (cur().type != TokType::SEMICOLON) {
                throw ParseError(stmt_line, cur().col, "';'", cur().lexeme,
                                 "Missing semicolon ';' at the end of assignment statement.",
                                 "Terminate the assignment statement with ';'.");
            }
            stmt->children.push_back(mk(";", true));
            advance();
            return stmt;
        }

        throw ParseError(cur().line, cur().col, "statement", cur().lexeme,
                         "Invalid statement start '" + cur().lexeme + "'.",
                         "Supported statements start with 'int', 'float', 'char', or an identifier.");
    }

public:
    explicit StatementParser(const std::vector<Token>& toks) : toks_(toks) {}

    struct Result {
        bool valid = true;
        AstPtr root;
        JsonArray statements;
        JsonArray errors;
        JsonArray trace;
    };

    Result parse_program() {
        Result res;
        res.root = mk("Program");

        if (cur().type == TokType::END_OF_INPUT) {
            res.valid = false;
            res.errors.push_back(JsonObject{
                {"line", 1}, {"col", 1}, {"expected", "statement"}, {"found", "empty input"},
                {"message", "No input statements provided."},
                {"hint", "Enter a statement like: int age = 20;"}
            });
            return res;
        }

        int stmt_idx = 0;
        while (cur().type != TokType::END_OF_INPUT) {
            ++stmt_idx;
            std::string kind = "Statement";
            int stmt_line = cur().line;
            size_t start_tok = idx_;
            try {
                AstPtr stmt_node = parse_statement(kind, stmt_line);
                res.root->children.push_back(stmt_node);
                std::ostringstream snippet;
                for (size_t k = start_tok; k < idx_; ++k) {
                    if (k > start_tok && toks_[k].type != TokType::SEMICOLON) snippet << " ";
                    snippet << toks_[k].lexeme;
                }
                res.statements.push_back(JsonObject{
                    {"index", stmt_idx},
                    {"line", stmt_line},
                    {"kind", kind},
                    {"text", snippet.str()},
                    {"valid", true},
                    {"message", "Valid " + kind + " statement."}
                });
            } catch (const ParseError& err) {
                res.valid = false;
                res.errors.push_back(JsonObject{
                    {"line", err.line},
                    {"col", err.col},
                    {"expected", err.expected},
                    {"found", err.found},
                    {"message", err.what()},
                    {"hint", err.hint}
                });
                res.statements.push_back(JsonObject{
                    {"index", stmt_idx},
                    {"line", err.line},
                    {"kind", kind},
                    {"text", ""},
                    {"valid", false},
                    {"message", err.what()}
                });
                sync_to_next_statement();
            }
        }

        for (const auto& t : trace_) res.trace.push_back(t);
        return res;
    }
};

std::string ast_to_dot(const AstPtr& root) {
    std::ostringstream oss;
    oss << dot_header("TB");
    oss << "  node [shape=box, style=\"rounded,filled\", margin=\"0.12,0.06\"];\n";
    int id_gen = 0;
    auto walk = [&](auto& self, const AstPtr& n) -> int {
        int id = id_gen++;
        if (n->terminal) {
            oss << "  v" << id << " [label=\"" << dot_escape(n->label)
                << "\", fillcolor=\"#25231b\", color=\"#e59a3c\", fontcolor=\"#f5c57a\"];\n";
        } else {
            oss << "  v" << id << " [label=\"" << dot_escape(n->label)
                << "\", fillcolor=\"#1f2229\", color=\"#5b6273\", fontcolor=\"#ecebe6\"];\n";
        }
        for (const auto& ch : n->children) {
            int cid = self(self, ch);
            oss << "  v" << id << " -> v" << cid << ";\n";
        }
        return id;
    };
    if (root && !root->children.empty()) walk(walk, root);
    else oss << "  empty [label=\"No valid AST generated\", fillcolor=\"#3a1e22\", color=\"#e05a5a\"];\n";
    oss << "}\n";
    return oss.str();
}

}  // namespace

JsonValue handle_syntax_validator(const JsonValue& req) {
    std::string code = req.get("code").as_string("");
    auto tokens = tokenize(code);

    JsonArray tok_arr;
    int idx = 0;
    for (const auto& t : tokens) {
        if (t.type == TokType::END_OF_INPUT) continue;
        ++idx;
        tok_arr.push_back(JsonObject{
            {"index", idx},
            {"lexeme", t.lexeme},
            {"type", tok_type_name(t.type)},
            {"line", t.line},
            {"col", t.col},
            {"note", t.note},
            {"valid_token", t.type != TokType::UNKNOWN}
        });
    }

    StatementParser parser(tokens);
    auto parsed = parser.parse_program();

    return JsonObject{
        {"ok", true},
        {"valid", parsed.valid},
        {"token_count", idx},
        {"tokens", tok_arr},
        {"statements", parsed.statements},
        {"errors", parsed.errors},
        {"grammar_trace", parsed.trace},
        {"dot", ast_to_dot(parsed.root)},
        {"scope_note", "Educational syntax validator for a C++-style declaration and assignment subset; does not compile or execute code."}
    };
}

}  // namespace flat_engine
