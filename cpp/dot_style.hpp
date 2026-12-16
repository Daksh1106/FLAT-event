#pragma once

#include <sstream>
#include <string>

namespace flat_engine {

inline std::string dot_header(const std::string& rankdir = "LR") {
    std::ostringstream oss;
    oss << "digraph G {\n"
        << "  rankdir=" << rankdir << ";\n"
        << "  bgcolor=\"transparent\";\n"
        << "  pad=\"0.2\";\n"
        << "  nodesep=\"0.55\";\n"
        << "  ranksep=\"0.65\";\n"
        << "  node [shape=circle, style=\"filled\", fillcolor=\"#1f2229\", color=\"#5b6273\", "
        << "fontcolor=\"#ecebe6\", fontname=\"Consolas,monospace\", fontsize=12, penwidth=1.6];\n"
        << "  edge [color=\"#8b92a3\", fontcolor=\"#d7dae2\", fontname=\"Consolas,monospace\", fontsize=11, arrowsize=0.8];\n";
    return oss.str();
}

inline std::string dot_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

}  // namespace flat_engine
