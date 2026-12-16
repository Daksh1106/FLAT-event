#pragma once

#include <cctype>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace flat_json {

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
    using Variant = std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject>;
    Variant data;

    JsonValue() : data(nullptr) {}
    JsonValue(std::nullptr_t) : data(nullptr) {}
    JsonValue(bool b) : data(b) {}
    JsonValue(int i) : data(static_cast<double>(i)) {}
    JsonValue(size_t i) : data(static_cast<double>(i)) {}
    JsonValue(double d) : data(d) {}
    JsonValue(const char* s) : data(std::string(s ? s : "")) {}
    JsonValue(std::string s) : data(std::move(s)) {}
    JsonValue(JsonArray a) : data(std::move(a)) {}
    JsonValue(JsonObject o) : data(std::move(o)) {}

    bool is_null() const { return std::holds_alternative<std::nullptr_t>(data); }
    bool is_bool() const { return std::holds_alternative<bool>(data); }
    bool is_number() const { return std::holds_alternative<double>(data); }
    bool is_string() const { return std::holds_alternative<std::string>(data); }
    bool is_array() const { return std::holds_alternative<JsonArray>(data); }
    bool is_object() const { return std::holds_alternative<JsonObject>(data); }

    std::string as_string(const std::string& fallback = "") const {
        if (is_string()) return std::get<std::string>(data);
        return fallback;
    }

    int as_int(int fallback = 0) const {
        if (is_number()) return static_cast<int>(std::get<double>(data));
        return fallback;
    }

    double as_double(double fallback = 0.0) const {
        if (is_number()) return std::get<double>(data);
        return fallback;
    }

    bool as_bool(bool fallback = false) const {
        if (is_bool()) return std::get<bool>(data);
        return fallback;
    }

    const JsonArray& as_array() const {
        static const JsonArray empty;
        return is_array() ? std::get<JsonArray>(data) : empty;
    }

    const JsonObject& as_object() const {
        static const JsonObject empty;
        return is_object() ? std::get<JsonObject>(data) : empty;
    }

    bool has(const std::string& key) const {
        if (!is_object()) return false;
        const auto& obj = std::get<JsonObject>(data);
        return obj.find(key) != obj.end();
    }

    const JsonValue& get(const std::string& key) const {
        static const JsonValue null_val;
        if (!is_object()) return null_val;
        const auto& obj = std::get<JsonObject>(data);
        auto it = obj.find(key);
        return it == obj.end() ? null_val : it->second;
    }

    static std::string escape_string(const std::string& s) {
        std::ostringstream oss;
        for (unsigned char c : s) {
            switch (c) {
                case '"': oss << "\\\""; break;
                case '\\': oss << "\\\\"; break;
                case '\b': oss << "\\b"; break;
                case '\f': oss << "\\f"; break;
                case '\n': oss << "\\n"; break;
                case '\r': oss << "\\r"; break;
                case '\t': oss << "\\t"; break;
                default:
                    if (c < 0x20) {
                        oss << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                            << static_cast<int>(c) << std::dec;
                    } else {
                        oss << c;
                    }
            }
        }
        return oss.str();
    }

    std::string dump() const {
        if (is_null()) return "null";
        if (is_bool()) return std::get<bool>(data) ? "true" : "false";
        if (is_number()) {
            double v = std::get<double>(data);
            std::ostringstream oss;
            if (v == static_cast<long long>(v)) {
                oss << static_cast<long long>(v);
            } else {
                oss << std::setprecision(10) << v;
            }
            return oss.str();
        }
        if (is_string()) {
            return "\"" + escape_string(std::get<std::string>(data)) + "\"";
        }
        if (is_array()) {
            const auto& arr = std::get<JsonArray>(data);
            std::ostringstream oss;
            oss << "[";
            for (size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) oss << ",";
                oss << arr[i].dump();
            }
            oss << "]";
            return oss.str();
        }
        const auto& obj = std::get<JsonObject>(data);
        std::ostringstream oss;
        oss << "{";
        bool first = true;
        for (const auto& [k, v] : obj) {
            if (!first) oss << ",";
            first = false;
            oss << "\"" << escape_string(k) << "\":" << v.dump();
        }
        oss << "}";
        return oss.str();
    }
};

class JsonParser {
    const std::string& src_;
    size_t pos_ = 0;

    void skip_ws() {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
    }

    char peek() const { return pos_ < src_.size() ? src_[pos_] : '\0'; }
    char get() { return pos_ < src_.size() ? src_[pos_++] : '\0'; }

    std::string parse_string() {
        if (get() != '"') throw std::runtime_error("Expected '\"'");
        std::string out;
        while (pos_ < src_.size()) {
            char c = get();
            if (c == '"') return out;
            if (c == '\\') {
                if (pos_ >= src_.size()) throw std::runtime_error("Unterminated escape");
                char e = get();
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        if (pos_ + 4 > src_.size()) throw std::runtime_error("Invalid unicode escape");
                        unsigned int cp = std::stoul(src_.substr(pos_, 4), nullptr, 16);
                        pos_ += 4;
                        if (cp < 0x80) {
                            out += static_cast<char>(cp);
                        } else if (cp < 0x800) {
                            out += static_cast<char>(0xC0 | (cp >> 6));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        } else {
                            out += static_cast<char>(0xE0 | (cp >> 12));
                            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                            out += static_cast<char>(0x80 | (cp & 0x3F));
                        }
                        break;
                    }
                    default: throw std::runtime_error("Invalid escape sequence");
                }
            } else {
                out += c;
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    JsonValue parse_number() {
        size_t start = pos_;
        if (peek() == '-') ++pos_;
        if (!std::isdigit(static_cast<unsigned char>(peek()))) {
            throw std::runtime_error("Invalid JSON number");
        }
        while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
        if (peek() == '.') {
            ++pos_;
            if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                throw std::runtime_error("Invalid JSON fraction");
            }
            while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
        }
        if (peek() == 'e' || peek() == 'E') {
            ++pos_;
            if (peek() == '+' || peek() == '-') ++pos_;
            if (!std::isdigit(static_cast<unsigned char>(peek()))) {
                throw std::runtime_error("Invalid JSON exponent");
            }
            while (std::isdigit(static_cast<unsigned char>(peek()))) ++pos_;
        }
        return JsonValue(std::stod(src_.substr(start, pos_ - start)));
    }

    JsonValue parse_value() {
        skip_ws();
        char c = peek();
        if (c == '"') return JsonValue(parse_string());
        if (c == '{') {
            get();
            JsonObject obj;
            skip_ws();
            if (peek() == '}') {
                get();
                return JsonValue(std::move(obj));
            }
            while (true) {
                skip_ws();
                std::string key = parse_string();
                skip_ws();
                if (get() != ':') throw std::runtime_error("Expected ':' in JSON object");
                obj[key] = parse_value();
                skip_ws();
                char next = get();
                if (next == '}') break;
                if (next != ',') throw std::runtime_error("Expected ',' or '}' in JSON object");
            }
            return JsonValue(std::move(obj));
        }
        if (c == '[') {
            get();
            JsonArray arr;
            skip_ws();
            if (peek() == ']') {
                get();
                return JsonValue(std::move(arr));
            }
            while (true) {
                arr.push_back(parse_value());
                skip_ws();
                char next = get();
                if (next == ']') break;
                if (next != ',') throw std::runtime_error("Expected ',' or ']' in JSON array");
            }
            return JsonValue(std::move(arr));
        }
        if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            return JsonValue(true);
        }
        if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            return JsonValue(false);
        }
        if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            return JsonValue(nullptr);
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parse_number();
        }
        throw std::runtime_error("Unexpected character in JSON input");
    }

public:
    explicit JsonParser(const std::string& src) : src_(src) {}
    JsonValue parse() {
        JsonValue val = parse_value();
        skip_ws();
        if (pos_ != src_.size()) throw std::runtime_error("Trailing characters in JSON");
        return val;
    }
};

inline JsonValue parse(const std::string& src) {
    return JsonParser(src).parse();
}

}  // namespace flat_json
