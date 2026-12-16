#include "normal_forms.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <queue>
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

struct Sym {
    std::string name;
    bool is_nonterminal = false;
    bool operator<(const Sym& o) const {
        if (is_nonterminal != o.is_nonterminal) return is_nonterminal < o.is_nonterminal;
        return name < o.name;
    }
    bool operator==(const Sym& o) const {
        return is_nonterminal == o.is_nonterminal && name == o.name;
    }
};

using RHS = std::vector<Sym>;
using GrammarMap = std::map<std::string, std::vector<RHS>>;

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

bool is_upper_nt(char c) {
    return c >= 'A' && c <= 'Z';
}

struct ParsedGrammar {
    std::string start;
    std::vector<std::string> order;
    GrammarMap rules;
};

void add_unique_rhs(std::vector<RHS>& list, const RHS& rhs) {
    if (std::find(list.begin(), list.end(), rhs) == list.end()) {
        list.push_back(rhs);
    }
}

ParsedGrammar parse_cfg(const std::string& text) {
    ParsedGrammar g;
    std::istringstream iss(text);
    std::string line;
    int line_no = 0;
    while (std::getline(iss, line)) {
        ++line_no;
        line = trim(line);
        if (line.empty()) continue;

        size_t arrow = line.find("->");
        if (arrow == std::string::npos) {
            throw std::runtime_error("Line " + std::to_string(line_no) + ": missing '->' in production '" + line + "'.");
        }
        std::string lhs = trim(line.substr(0, arrow));
        if (lhs.size() != 1 || !is_upper_nt(lhs[0])) {
            throw std::runtime_error("Line " + std::to_string(line_no) +
                                     ": LHS must be a single uppercase nonterminal (A-Z), got '" + lhs + "'.");
        }
        if (g.start.empty()) g.start = lhs;
        if (std::find(g.order.begin(), g.order.end(), lhs) == g.order.end()) {
            g.order.push_back(lhs);
        }

        std::string rest = line.substr(arrow + 2);
        std::stringstream rstream(rest);
        std::string alt;
        while (std::getline(rstream, alt, '|')) {
            alt = trim(alt);
            if (alt.empty()) {
                throw std::runtime_error("Line " + std::to_string(line_no) + ": empty alternative after '|'.");
            }
            RHS rhs;
            if (alt == "eps" || alt == "ε" || alt == "#") {
                // empty RHS represents epsilon
            } else {
                for (char c : alt) {
                    if (std::isspace(static_cast<unsigned char>(c))) continue;
                    if (is_upper_nt(c)) {
                        std::string nt(1, c);
                        rhs.push_back({nt, true});
                        if (std::find(g.order.begin(), g.order.end(), nt) == g.order.end()) {
                            g.order.push_back(nt);
                        }
                    } else {
                        rhs.push_back({std::string(1, c), false});
                    }
                }
            }
            add_unique_rhs(g.rules[lhs], rhs);
        }
    }
    if (g.start.empty()) {
        throw std::runtime_error("Grammar is empty. Enter productions such as 'S -> AB | a'.");
    }
    if (g.order.size() > 10) {
        throw std::runtime_error("Supported custom grammars are limited to at most 10 nonterminals.");
    }
    return g;
}

std::string format_rhs(const RHS& rhs) {
    if (rhs.empty()) return "ε";
    std::ostringstream oss;
    for (size_t i = 0; i < rhs.size(); ++i) {
        if (i > 0 && rhs[i].name.size() > 1) oss << " ";
        else if (i > 0 && rhs[i - 1].name.size() > 1) oss << " ";
        oss << rhs[i].name;
    }
    return oss.str();
}

JsonArray format_grammar_lines(const ParsedGrammar& g) {
    JsonArray lines;
    for (const auto& lhs : g.order) {
        auto it = g.rules.find(lhs);
        if (it == g.rules.end() || it->second.empty()) continue;
        std::ostringstream oss;
        oss << lhs << " -> ";
        for (size_t i = 0; i < it->second.size(); ++i) {
            if (i > 0) oss << " | ";
            oss << format_rhs(it->second[i]);
        }
        lines.push_back(oss.str());
    }
    return lines;
}

std::string fresh_nt(const ParsedGrammar& g, const std::string& prefix, int& counter) {
    while (true) {
        std::string cand = prefix + std::to_string(counter++);
        if (g.rules.find(cand) == g.rules.end() &&
            std::find(g.order.begin(), g.order.end(), cand) == g.order.end()) {
            return cand;
        }
    }
}

void eliminate_epsilon(ParsedGrammar& g, bool keep_start_eps) {
    std::set<std::string> nullable;
    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& [lhs, rhss] : g.rules) {
            if (nullable.count(lhs)) continue;
            for (const auto& rhs : rhss) {
                bool all_null = true;
                for (const auto& s : rhs) {
                    if (!s.is_nonterminal || !nullable.count(s.name)) {
                        all_null = false;
                        break;
                    }
                }
                if (all_null) {
                    nullable.insert(lhs);
                    changed = true;
                    break;
                }
            }
        }
    }

    bool start_nullable = nullable.count(g.start) > 0;
    GrammarMap next_rules;
    for (const auto& [lhs, rhss] : g.rules) {
        for (const auto& rhs : rhss) {
            if (rhs.empty()) continue;
            std::vector<size_t> null_pos;
            for (size_t i = 0; i < rhs.size(); ++i) {
                if (rhs[i].is_nonterminal && nullable.count(rhs[i].name)) {
                    null_pos.push_back(i);
                }
            }
            if (null_pos.size() > 8) {
                throw std::runtime_error("Too many nullable symbols in one production.");
            }
            size_t combos = 1ULL << null_pos.size();
            for (size_t mask = 0; mask < combos; ++mask) {
                std::set<size_t> omit;
                for (size_t bit = 0; bit < null_pos.size(); ++bit) {
                    if (mask & (1ULL << bit)) omit.insert(null_pos[bit]);
                }
                RHS cand;
                for (size_t i = 0; i < rhs.size(); ++i) {
                    if (!omit.count(i)) cand.push_back(rhs[i]);
                }
                if (!cand.empty()) {
                    add_unique_rhs(next_rules[lhs], cand);
                }
            }
        }
    }
    if (keep_start_eps && start_nullable) {
        // Introduce S0 -> S | eps if S appears on any RHS
        bool s_on_rhs = false;
        for (const auto& [lhs, rhss] : next_rules) {
            for (const auto& rhs : rhss) {
                for (const auto& sym : rhs) {
                    if (sym.is_nonterminal && sym.name == g.start) s_on_rhs = true;
                }
            }
        }
        if (s_on_rhs) {
            std::string s0 = "S0";
            next_rules[s0].push_back({{g.start, true}});
            next_rules[s0].push_back(RHS{});
            g.order.insert(g.order.begin(), s0);
            g.start = s0;
        } else {
            add_unique_rhs(next_rules[g.start], RHS{});
        }
    }
    g.rules = std::move(next_rules);
}

void eliminate_unit_productions(ParsedGrammar& g) {
    GrammarMap next_rules;
    for (const auto& A : g.order) {
        std::set<std::string> unit_reach = {A};
        std::queue<std::string> q;
        q.push(A);
        while (!q.empty()) {
            std::string u = q.front();
            q.pop();
            auto it = g.rules.find(u);
            if (it == g.rules.end()) continue;
            for (const auto& rhs : it->second) {
                if (rhs.size() == 1 && rhs[0].is_nonterminal) {
                    if (unit_reach.insert(rhs[0].name).second) {
                        q.push(rhs[0].name);
                    }
                }
            }
        }
        for (const auto& B : unit_reach) {
            auto it = g.rules.find(B);
            if (it == g.rules.end()) continue;
            for (const auto& rhs : it->second) {
                if (!(rhs.size() == 1 && rhs[0].is_nonterminal)) {
                    add_unique_rhs(next_rules[A], rhs);
                }
            }
        }
    }
    g.rules = std::move(next_rules);
}

bool verify_cnf(const ParsedGrammar& g) {
    for (const auto& [lhs, rhss] : g.rules) {
        for (const auto& rhs : rhss) {
            if (rhs.empty()) {
                if (lhs != g.start) return false;
            } else if (rhs.size() == 1) {
                if (rhs[0].is_nonterminal) return false;
            } else if (rhs.size() == 2) {
                if (!rhs[0].is_nonterminal || !rhs[1].is_nonterminal) return false;
            } else {
                return false;
            }
        }
    }
    return true;
}

bool verify_gnf(const ParsedGrammar& g) {
    for (const auto& [lhs, rhss] : g.rules) {
        for (const auto& rhs : rhss) {
            if (rhs.empty()) return false;
            if (rhs[0].is_nonterminal) return false;
            for (size_t i = 1; i < rhs.size(); ++i) {
                if (!rhs[i].is_nonterminal) return false;
            }
        }
    }
    return true;
}

JsonValue convert_to_cnf(const std::string& grammar_text) {
    ParsedGrammar g = parse_cfg(grammar_text);
    JsonArray steps;
    steps.push_back(JsonObject{
        {"title", "Original CFG"},
        {"detail", "Parsed start symbol " + g.start + " and " + std::to_string(g.order.size()) + " nonterminal(s)."},
        {"rules", format_grammar_lines(g)}
    });

    eliminate_epsilon(g, true);
    steps.push_back(JsonObject{
        {"title", "Step 1: Eliminate ε-productions"},
        {"detail", "Removed nullable productions except ε at the start symbol if applicable."},
        {"rules", format_grammar_lines(g)}
    });

    eliminate_unit_productions(g);
    steps.push_back(JsonObject{
        {"title", "Step 2: Eliminate Unit Productions (A -> B)"},
        {"detail", "Replaced single-nonterminal chains with direct terminal/multi-symbol bodies."},
        {"rules", format_grammar_lines(g)}
    });

    // Step 3: Replace terminals in rules of length >= 2
    std::map<std::string, std::string> term_proxies;
    int t_counter = 1;
    std::vector<std::string> added_proxies;
    for (const auto& lhs : g.order) {
        for (auto& rhs : g.rules[lhs]) {
            if (rhs.size() >= 2) {
                for (auto& sym : rhs) {
                    if (!sym.is_nonterminal) {
                        auto it = term_proxies.find(sym.name);
                        std::string proxy;
                        if (it == term_proxies.end()) {
                            proxy = fresh_nt(g, "T", t_counter);
                            term_proxies[sym.name] = proxy;
                            g.rules[proxy] = {{{sym.name, false}}};
                            added_proxies.push_back(proxy);
                        } else {
                            proxy = it->second;
                        }
                        sym = {proxy, true};
                    }
                }
            }
        }
    }
    for (const auto& p : added_proxies) g.order.push_back(p);

    steps.push_back(JsonObject{
        {"title", "Step 3: Introduce Terminal Proxies"},
        {"detail", "Replaced terminals inside length >= 2 productions with unit proxy rules T_i -> terminal."},
        {"rules", format_grammar_lines(g)}
    });

    // Step 4: Binarize productions of length >= 3
    int b_counter = 1;
    std::vector<std::string> orig_order = g.order;
    std::vector<std::string> added_bin;
    for (const auto& lhs : orig_order) {
        std::vector<RHS> new_list;
        for (const auto& rhs : g.rules[lhs]) {
            if (rhs.size() <= 2) {
                add_unique_rhs(new_list, rhs);
            } else {
                RHS cur = rhs;
                std::string cur_lhs = lhs;
                while (cur.size() > 2) {
                    std::string k = fresh_nt(g, "K", b_counter);
                    added_bin.push_back(k);
                    RHS first_two = {cur[0], {k, true}};
                    if (cur_lhs == lhs) add_unique_rhs(new_list, first_two);
                    else add_unique_rhs(g.rules[cur_lhs], first_two);
                    cur.erase(cur.begin());
                    cur_lhs = k;
                }
                add_unique_rhs(g.rules[cur_lhs], cur);
            }
        }
        g.rules[lhs] = std::move(new_list);
    }
    for (const auto& b : added_bin) g.order.push_back(b);

    steps.push_back(JsonObject{
        {"title", "Step 4: Binarize Long Productions"},
        {"detail", "Split RHS of length > 2 into strictly binary nonterminal pairs A -> B K_i."},
        {"rules", format_grammar_lines(g)}
    });

    bool valid_cnf = verify_cnf(g);
    return JsonObject{
        {"ok", true},
        {"mode", "to_cnf"},
        {"verified", valid_cnf},
        {"before", steps[0].get("rules")},
        {"after", format_grammar_lines(g)},
        {"steps", steps},
        {"limitation_note", "Supports CFGs with single-letter uppercase nonterminals (A-Z) and single-character terminals. Unreachable symbols are not pruned."}
    };
}

JsonValue convert_to_gnf(const std::string& grammar_text) {
    ParsedGrammar g = parse_cfg(grammar_text);
    JsonArray steps;
    steps.push_back(JsonObject{
        {"title", "Original CFG"},
        {"detail", "Parsed grammar with start symbol " + g.start + "."},
        {"rules", format_grammar_lines(g)}
    });

    eliminate_epsilon(g, false);
    eliminate_unit_productions(g);
    steps.push_back(JsonObject{
        {"title", "Step 1: ε-Free & Unit-Free Normalization"},
        {"detail", "Greibach Normal Form characterizes ε-free languages; removed ε-productions and unit chains."},
        {"rules", format_grammar_lines(g)}
    });

    // Ensure every RHS beyond index 0 has only nonterminals (create terminal proxies first)
    std::map<std::string, std::string> term_proxies;
    int t_counter = 1;
    std::vector<std::string> added_proxies;
    for (const auto& lhs : g.order) {
        for (auto& rhs : g.rules[lhs]) {
            for (size_t idx = 1; idx < rhs.size(); ++idx) {
                if (!rhs[idx].is_nonterminal) {
                    auto it = term_proxies.find(rhs[idx].name);
                    std::string proxy;
                    if (it == term_proxies.end()) {
                        proxy = fresh_nt(g, "T", t_counter);
                        term_proxies[rhs[idx].name] = proxy;
                        g.rules[proxy] = {{{rhs[idx].name, false}}};
                        added_proxies.push_back(proxy);
                    } else {
                        proxy = it->second;
                    }
                    rhs[idx] = {proxy, true};
                }
            }
        }
    }
    for (const auto& p : added_proxies) g.order.push_back(p);

    // Order A1..Ak (originals first, proxies at end)
    std::vector<std::string> A = g.order;
    std::map<std::string, int> rank;
    for (size_t i = 0; i < A.size(); ++i) rank[A[i]] = static_cast<int>(i);

    int z_counter = 1;
    std::vector<std::string> z_vars;

    // Forward pass: eliminate A_i -> A_j gamma for j < i, then eliminate immediate left recursion
    for (size_t i = 0; i < A.size(); ++i) {
        std::string Ai = A[i];
        // Substitute earlier nonterminals j < i
        for (size_t j = 0; j < i; ++j) {
            std::string Aj = A[j];
            std::vector<RHS> updated;
            for (const auto& rhs : g.rules[Ai]) {
                if (!rhs.empty() && rhs[0].is_nonterminal && rhs[0].name == Aj) {
                    RHS tail(rhs.begin() + 1, rhs.end());
                    for (const auto& aj_rhs : g.rules[Aj]) {
                        RHS combined = aj_rhs;
                        combined.insert(combined.end(), tail.begin(), tail.end());
                        add_unique_rhs(updated, combined);
                        if (updated.size() > 64) {
                            throw std::runtime_error("Grammar expansion exceeded 64 productions during GNF substitution.");
                        }
                    }
                } else {
                    add_unique_rhs(updated, rhs);
                }
            }
            g.rules[Ai] = std::move(updated);
        }

        // Eliminate immediate left recursion on Ai
        std::vector<RHS> alphas;
        std::vector<RHS> betas;
        for (const auto& rhs : g.rules[Ai]) {
            if (!rhs.empty() && rhs[0].is_nonterminal && rhs[0].name == Ai) {
                RHS alpha(rhs.begin() + 1, rhs.end());
                if (alpha.empty()) {
                    throw std::runtime_error("Direct cycle " + Ai + " -> " + Ai + " cannot be converted to GNF.");
                }
                alphas.push_back(alpha);
            } else {
                betas.push_back(rhs);
            }
        }
        if (!alphas.empty()) {
            if (betas.empty()) {
                throw std::runtime_error("Nonterminal " + Ai + " has no non-left-recursive base production.");
            }
            std::string Zi = fresh_nt(g, "Z", z_counter);
            z_vars.push_back(Zi);
            std::vector<RHS> new_ai;
            for (const auto& b : betas) {
                add_unique_rhs(new_ai, b);
                RHS bz = b;
                bz.push_back({Zi, true});
                add_unique_rhs(new_ai, bz);
            }
            std::vector<RHS> new_zi;
            for (const auto& al : alphas) {
                add_unique_rhs(new_zi, al);
                RHS alz = al;
                alz.push_back({Zi, true});
                add_unique_rhs(new_zi, alz);
            }
            g.rules[Ai] = std::move(new_ai);
            g.rules[Zi] = std::move(new_zi);
        }
    }

    for (const auto& z : z_vars) g.order.push_back(z);
    steps.push_back(JsonObject{
        {"title", "Step 2: Left-Recursion Removal & Ordering"},
        {"detail", "Ordered nonterminals A_i so any leading nonterminal satisfies A_i -> A_j γ with j > i, introducing Z_k helpers where needed."},
        {"rules", format_grammar_lines(g)}
    });

    // Backward substitution on A_k .. A_1 so every A_i starts with a terminal
    for (int i = static_cast<int>(A.size()) - 1; i >= 0; --i) {
        std::string Ai = A[i];
        bool changed = true;
        int guard = 0;
        while (changed && guard++ < 20) {
            changed = false;
            std::vector<RHS> next_list;
            for (const auto& rhs : g.rules[Ai]) {
                if (!rhs.empty() && rhs[0].is_nonterminal) {
                    std::string B = rhs[0].name;
                    RHS tail(rhs.begin() + 1, rhs.end());
                    for (const auto& b_rhs : g.rules[B]) {
                        RHS comb = b_rhs;
                        comb.insert(comb.end(), tail.begin(), tail.end());
                        add_unique_rhs(next_list, comb);
                        if (next_list.size() > 64) {
                            throw std::runtime_error("Grammar exceeded GNF production cap during backward substitution.");
                        }
                    }
                    changed = true;
                } else {
                    add_unique_rhs(next_list, rhs);
                }
            }
            g.rules[Ai] = std::move(next_list);
        }
    }

    // Substitute leading nonterminals in Z_k helpers (each A_i now starts with a terminal)
    for (const auto& Zk : z_vars) {
        bool changed = true;
        int guard = 0;
        while (changed && guard++ < 20) {
            changed = false;
            std::vector<RHS> next_list;
            for (const auto& rhs : g.rules[Zk]) {
                if (!rhs.empty() && rhs[0].is_nonterminal) {
                    std::string B = rhs[0].name;
                    RHS tail(rhs.begin() + 1, rhs.end());
                    for (const auto& b_rhs : g.rules[B]) {
                        RHS comb = b_rhs;
                        comb.insert(comb.end(), tail.begin(), tail.end());
                        add_unique_rhs(next_list, comb);
                        if (next_list.size() > 64) {
                            throw std::runtime_error("Helper nonterminal exceeded GNF production cap.");
                        }
                    }
                    changed = true;
                } else {
                    add_unique_rhs(next_list, rhs);
                }
            }
            g.rules[Zk] = std::move(next_list);
        }
    }

    // Final proxy check for any terminal beyond position 0 created by substitution
    for (const auto& lhs : g.order) {
        for (auto& rhs : g.rules[lhs]) {
            for (size_t idx = 1; idx < rhs.size(); ++idx) {
                if (!rhs[idx].is_nonterminal) {
                    auto it = term_proxies.find(rhs[idx].name);
                    std::string proxy;
                    if (it == term_proxies.end()) {
                        proxy = fresh_nt(g, "T", t_counter);
                        term_proxies[rhs[idx].name] = proxy;
                        g.rules[proxy] = {{{rhs[idx].name, false}}};
                        g.order.push_back(proxy);
                    } else {
                        proxy = it->second;
                    }
                    rhs[idx] = {proxy, true};
                }
            }
        }
    }

    steps.push_back(JsonObject{
        {"title", "Step 3: Backward Substitution to A -> a α"},
        {"detail", "Substituted leading nonterminals until every production begins with a terminal followed by zero or more nonterminals."},
        {"rules", format_grammar_lines(g)}
    });

    bool valid_gnf = verify_gnf(g);
    return JsonObject{
        {"ok", true},
        {"mode", "to_gnf"},
        {"verified", valid_gnf},
        {"before", steps[0].get("rules")},
        {"after", format_grammar_lines(g)},
        {"steps", steps},
        {"limitation_note", "Supports ε-free (after nullable expansion) non-cyclic CFGs with up to 10 single-letter nonterminals and 64 productions per variable."}
    };
}

JsonValue handle_pumping_cfl(const JsonValue& req) {
    int p = std::clamp(req.get("p").as_int(3), 1, 6);
    int vxy_start = std::clamp(req.get("vxy_start").as_int(1), 0, 3 * p - 1);
    int v_len = std::clamp(req.get("v_len").as_int(1), 0, p);
    int x_len = std::clamp(req.get("x_len").as_int(1), 0, p);
    int y_len = std::clamp(req.get("y_len").as_int(1), 0, p);
    int i_pump = std::clamp(req.get("i").as_int(2), 0, 4);

    if (v_len + x_len + y_len > p) {
        return JsonObject{{"ok", false}, {"error", "Constraint violated: |vxy| must be <= p (" + std::to_string(p) + ")."}};
    }
    if (v_len + y_len < 1) {
        return JsonObject{{"ok", false}, {"error", "Constraint violated: |vy| must be >= 1."}};
    }
    if (vxy_start + v_len + x_len + y_len > 3 * p) {
        return JsonObject{{"ok", false}, {"error", "Window vxy exceeds length of s = a^p b^p c^p."}};
    }

    std::string s = std::string(p, 'a') + std::string(p, 'b') + std::string(p, 'c');
    std::string u = s.substr(0, vxy_start);
    std::string v = s.substr(vxy_start, v_len);
    std::string x = s.substr(vxy_start + v_len, x_len);
    std::string y = s.substr(vxy_start + v_len + x_len, y_len);
    std::string z = s.substr(vxy_start + v_len + x_len + y_len);

    std::string pumped = u;
    for (int k = 0; k < i_pump; ++k) pumped += v;
    pumped += x;
    for (int k = 0; k < i_pump; ++k) pumped += y;
    pumped += z;

    int ca = static_cast<int>(std::count(pumped.begin(), pumped.end(), 'a'));
    int cb = static_cast<int>(std::count(pumped.begin(), pumped.end(), 'b'));
    int cc = static_cast<int>(std::count(pumped.begin(), pumped.end(), 'c'));

    // Also check monotonic order a*b*c*
    bool ordered = true;
    int phase = 0;
    for (char ch : pumped) {
        int cphase = (ch == 'a') ? 0 : (ch == 'b' ? 1 : 2);
        if (cphase < phase) ordered = false;
        phase = cphase;
    }
    bool in_lang = ordered && (ca == cb) && (cb == cc) && (ca >= 1);

    std::string vxy = v + x + y;
    bool has_a = vxy.find('a') != std::string::npos;
    bool has_b = vxy.find('b') != std::string::npos;
    bool has_c = vxy.find('c') != std::string::npos;

    return JsonObject{
        {"ok", true},
        {"mode", "pumping_cfl"},
        {"language", "L = { a^n b^n c^n | n >= 1 }"},
        {"p", p},
        {"s", s},
        {"u", u.empty() ? "ε" : u},
        {"v", v.empty() ? "ε" : v},
        {"x", x.empty() ? "ε" : x},
        {"y", y.empty() ? "ε" : y},
        {"z", z.empty() ? "ε" : z},
        {"i", i_pump},
        {"pumped", pumped.empty() ? "ε" : pumped},
        {"counts", JsonObject{{"a", ca}, {"b", cb}, {"c", cc}}},
        {"ordered", ordered},
        {"in_language", in_lang},
        {"vxy_contains", JsonObject{{"a", has_a}, {"b", has_b}, {"c", has_c}}},
        {"proof", "Because |vxy| = " + std::to_string(vxy.size()) + " <= p = " + std::to_string(p) +
                      ", the substring vxy cannot simultaneously contain both 'a' and 'c' (which are separated by p 'b's). "
                      "Pumping vy with i = " + std::to_string(i_pump) + " alters at most two symbol counts "
                      "(a=" + std::to_string(ca) + ", b=" + std::to_string(cb) + ", c=" + std::to_string(cc) +
                      "), breaking equality or order. Hence L is not context-free."}
    };
}

}  // namespace

JsonValue handle_normal_forms(const JsonValue& req) {
    std::string action = req.get("action").as_string("to_cnf");
    std::string grammar = req.get("grammar").as_string("S -> ASA | aB\nA -> B | S\nB -> b | eps");
    try {
        if (action == "to_cnf") return convert_to_cnf(grammar);
        if (action == "to_gnf") return convert_to_gnf(grammar);
        if (action == "pumping_cfl") return handle_pumping_cfl(req);
        return JsonObject{{"ok", false}, {"error", "Unknown normal_forms action: " + action}};
    } catch (const std::exception& ex) {
        return JsonObject{
            {"ok", false},
            {"error", ex.what()},
            {"limitation_note", "This educational converter supports simple CFGs with single-uppercase-letter nonterminals (A-Z) and single-character terminals."}
        };
    }
}

}  // namespace flat_engine
