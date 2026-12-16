#include "automata.hpp"
#include "grammar.hpp"
#include "json_util.hpp"
#include "normal_forms.hpp"
#include "pda.hpp"
#include "regex_module.hpp"
#include "syntax_validator.hpp"
#include "turing.hpp"

#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::ostringstream buffer;
    buffer << std::cin.rdbuf();
    std::string input = buffer.str();

    try {
        flat_json::JsonValue req = flat_json::parse(input);
        if (!req.is_object()) {
            flat_json::JsonObject err{{"ok", false}, {"error", "Request JSON must be an object."}};
            std::cout << flat_json::JsonValue(err).dump() << "\n";
            return 0;
        }

        std::string mod = req.get("module").as_string("");
        flat_json::JsonValue res;

        if (mod == "validator") {
            res = flat_engine::handle_syntax_validator(req);
        } else if (mod == "automata") {
            res = flat_engine::handle_automata(req);
        } else if (mod == "regex") {
            res = flat_engine::handle_regex(req);
        } else if (mod == "grammar") {
            res = flat_engine::handle_grammar(req);
        } else if (mod == "pda") {
            res = flat_engine::handle_pda(req);
        } else if (mod == "turing") {
            res = flat_engine::handle_turing(req);
        } else if (mod == "normal_forms") {
            res = flat_engine::handle_normal_forms(req);
        } else {
            res = flat_json::JsonObject{{"ok", false}, {"error", "Unsupported module: " + mod}};
        }

        std::cout << res.dump() << "\n";
    } catch (const std::exception& ex) {
        flat_json::JsonObject err{{"ok", false}, {"error", std::string("Engine error: ") + ex.what()}};
        std::cout << flat_json::JsonValue(err).dump() << "\n";
    }
    return 0;
}
