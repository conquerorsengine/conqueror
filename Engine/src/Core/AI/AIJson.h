#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <vector>

namespace Conqueror::AI
{
    // Small JSON reader / writer helpers (for the AI providers' responses and the MCP server's JSON-RPC messages)
    struct CQ_API JsonValue
    {
        enum class Type { Null, Bool, Number, String, Array, Object };
        Type Kind = Type::Null;
        bool Bool = false;
        double Number = 0.0;
        std::string String;
        std::vector<JsonValue> Array;
        // Object: keys and values in separate arrays (std::pair<string, JsonValue> gives an incomplete type error
        // in clang)
        std::vector<std::string> ObjectKeys;
        std::vector<JsonValue> ObjectValues;

        bool IsNull() const { return Kind == Type::Null; }
        bool IsString() const { return Kind == Type::String; }
        bool IsObject() const { return Kind == Type::Object; }
        bool IsArray() const { return Kind == Type::Array; }
        // A key in an object (nullptr if missing)
        const JsonValue* Get(const std::string& key) const;
        // A path like "a.b.0.c" (a number = array index)
        const JsonValue* Path(const std::string& path) const;
        std::string GetString(const std::string& key, const std::string& fallback = "") const;
    };

    class CQ_API Json
    {
    public:
        // False on failure; error is where the first error is
        static bool Parse(const std::string& text, JsonValue& out, std::string* error = nullptr);
        static std::string Escape(const std::string& s);       // escaped content without the quotes
        static std::string Quote(const std::string& s) { return "\"" + Escape(s) + "\""; }
        static std::string Serialize(const JsonValue& v);
    };
}
