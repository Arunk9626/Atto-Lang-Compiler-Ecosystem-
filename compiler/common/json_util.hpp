#pragma once
#include <string>
#include <sstream>
#include <iomanip>

namespace atto {

inline std::string json_escape(const std::string& s) {
    std::ostringstream o;
    for (unsigned char c : s) {
        switch (c) {
            case '"':  o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\b': o << "\\b";  break;
            case '\f': o << "\\f";  break;
            case '\n': o << "\\n";  break;
            case '\r': o << "\\r";  break;
            case '\t': o << "\\t";  break;
            default:
                if (c < 0x20) {
                    o << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
                } else {
                    o << static_cast<char>(c);
                }
        }
    }
    return o.str();
}

inline std::string json_str(const std::string& s) {
    return "\"" + json_escape(s) + "\"";
}

inline std::string json_bool(bool b) {
    return b ? "true" : "false";
}

} // namespace atto
