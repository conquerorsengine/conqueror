#include "JSON.h"
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace Conqueror::JSON {
    std::string Stringify(const Value& val) {
        if (val.Type == ValueType::Null) return "null";
        if (val.Type == ValueType::Bool) return val.BoolVal ? "true" : "false";
        if (val.Type == ValueType::Number) {
            const double n = val.NumberVal;
            if (!std::isfinite(n)) return "null";   // JSON has no NaN and no infinity
            if (n == std::floor(n) && std::fabs(n) < 9.0e15) return std::to_string((long long)n);
            // The shortest text that reads back as the same number (six decimals made 0.0000001 a 0)
            char buffer[40];
            for (int precision = 6; precision <= 17; ++precision)
            {
                std::snprintf(buffer, sizeof(buffer), "%.*g", precision, n);
                if (std::strtod(buffer, nullptr) == n) break;
            }
            return buffer;
        }
        if (val.Type == ValueType::String) {
            std::string res = "\"";
            for (char c : val.StringVal) {
                if (c == '"') res += "\\\"";
                else if (c == '\\') res += "\\\\";
                else if (c == '\n') res += "\\n";
                else if (c == '\r') res += "\\r";
                else if (c == '\t') res += "\\t";
                else if ((unsigned char)c < 0x20) { char code[8]; std::snprintf(code, sizeof(code), "\\u%04x", (unsigned)c); res += code; }
                else res += c;
            }
            res += "\"";
            return res;
        }
        if (val.Type == ValueType::List) {
            std::string res = "[";
            for (size_t i = 0; i < val.ListVal.size(); ++i) {
                res += Stringify(val.ListVal[i]);
                if (i < val.ListVal.size() - 1) res += ", ";
            }
            res += "]";
            return res;
        }
        if (val.Type == ValueType::Map) {
            std::string res = "{";
            size_t count = 0;
            for (const auto& pair : val.MapVal) {
                res += "\"" + pair.first + "\": " + Stringify(pair.second);
                if (count < val.MapVal.size() - 1) res += ", ";
                count++;
            }
            res += "}";
            return res;
        }
        return "null";
    }

    Value Parse(const std::string& json) {
        size_t pos = 0;
        int depth = 0;
        constexpr int kMaxDepth = 512;   // a text of thousands of brackets must not use up the stack
        
        auto skipWhitespace = [&]() {
            while (pos < json.length() && std::isspace((unsigned char)json[pos])) pos++;
        };
        // The four hexadecimal digits after \u (pos stands on the u); -1 if they are not there
        auto hexCode = [&]() -> int {
            if (pos + 4 >= json.length()) return -1;
            int code = 0;
            for (size_t i = pos + 1; i <= pos + 4; ++i)
            {
                const char c = json[i];
                const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (digit < 0) return -1;
                code = code * 16 + digit;
            }
            return code;
        };
        auto appendUTF8 = [](std::string& out, unsigned code) {
            if (code < 0x80) out += (char)code;
            else if (code < 0x800) { out += (char)(0xC0 | (code >> 6)); out += (char)(0x80 | (code & 0x3F)); }
            else if (code < 0x10000) { out += (char)(0xE0 | (code >> 12)); out += (char)(0x80 | ((code >> 6) & 0x3F)); out += (char)(0x80 | (code & 0x3F)); }
            else { out += (char)(0xF0 | (code >> 18)); out += (char)(0x80 | ((code >> 12) & 0x3F)); out += (char)(0x80 | ((code >> 6) & 0x3F)); out += (char)(0x80 | (code & 0x3F)); }
        };
        
        std::function<Value()> parseValue;
        
        auto parseString = [&]() -> std::string {
            pos++; // skip "
            std::string res = "";
            while (pos < json.length() && json[pos] != '"') {
                if (json[pos] == '\\' && pos + 1 < json.length()) {
                    pos++;
                    if (json[pos] == 'n') res += '\n';
                    else if (json[pos] == 'r') res += '\r';
                    else if (json[pos] == 't') res += '\t';
                    else if (json[pos] == '"') res += '"';
                    else if (json[pos] == '\\') res += '\\';
                    else if (json[pos] == 'b') res += '\b';
                    else if (json[pos] == 'f') res += '\f';
                    else if (json[pos] == 'u' && hexCode() >= 0) {
                        unsigned code = (unsigned)hexCode();
                        pos += 4;
                        // Letters beyond U+FFFF (emoji) come as two codes
                        if (code >= 0xD800 && code < 0xDC00 && pos + 2 < json.length() && json[pos + 1] == '\\' && json[pos + 2] == 'u') {
                            pos += 2;
                            const int low = hexCode();
                            if (low >= 0xDC00 && low < 0xE000) { code = 0x10000 + ((code - 0xD800) << 10) + ((unsigned)low - 0xDC00); pos += 4; }
                            else pos -= 2;
                        }
                        appendUTF8(res, code >= 0xD800 && code < 0xE000 ? 0xFFFD : code);
                    }
                    else res += json[pos];
                } else {
                    res += json[pos];
                }
                pos++;
            }
            if (pos < json.length()) pos++; // skip "
            return res;
        };
        
        auto parseNumber = [&]() -> double {
            size_t start = pos;
            while (pos < json.length() && (std::isdigit((unsigned char)json[pos]) || json[pos] == '.' || json[pos] == '-' || json[pos] == '+'
                                           || json[pos] == 'e' || json[pos] == 'E')) pos++;   // also 1e5 and 2.5E-3
            try { return std::stod(json.substr(start, pos - start)); } catch (...) { return 0.0; }
        };
        
        auto parseList = [&]() -> Value {
            pos++; // skip [
            std::vector<Value> list;
            skipWhitespace();
            while (pos < json.length() && json[pos] != ']') {
                list.push_back(parseValue());
                skipWhitespace();
                if (pos < json.length() && json[pos] == ',') pos++;
                skipWhitespace();
            }
            if (pos < json.length()) pos++; // skip ]
            return Value::MakeList(list);
        };
        
        auto parseMap = [&]() -> Value {
            pos++; // skip {
            std::unordered_map<std::string, Value> map;
            skipWhitespace();
            while (pos < json.length() && json[pos] != '}') {
                if (json[pos] == '"') {
                    std::string key = parseString();
                    skipWhitespace();
                    if (pos < json.length() && json[pos] == ':') pos++;
                    skipWhitespace();
                    map[key] = parseValue();
                } else pos++;
                skipWhitespace();
                if (pos < json.length() && json[pos] == ',') pos++;
                skipWhitespace();
            }
            if (pos < json.length()) pos++; // skip }
            return Value::MakeMap(map);
        };
        
        parseValue = [&]() -> Value {
            skipWhitespace();
            if (pos >= json.length()) return Value::MakeNull();
            char c = json[pos];
            if (c == '"') return Value::MakeString(parseString());
            if (c == '[' || c == '{') {
                if (depth >= kMaxDepth) { pos = json.length(); return Value::MakeNull(); }
                ++depth;
                Value nested = c == '[' ? parseList() : parseMap();
                --depth;
                return nested;
            }
            if (std::isdigit((unsigned char)c) || c == '-') return Value::MakeNumber(parseNumber());
            if (pos + 4 <= json.length() && json.substr(pos, 4) == "true") { pos += 4; return Value::MakeBool(true); }
            if (pos + 5 <= json.length() && json.substr(pos, 5) == "false") { pos += 5; return Value::MakeBool(false); }
            if (pos + 4 <= json.length() && json.substr(pos, 4) == "null") { pos += 4; return Value::MakeNull(); }
            pos++;
            return Value::MakeNull();
        };
        
        return parseValue();
    }
}
