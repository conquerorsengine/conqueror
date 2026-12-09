#pragma once

#include "Core/Base/Base.h"

#include <string>
#include <vector>

// LuaQ: Conqueror's Lua-based language. A superset of the Lua 5.4 + Luau syntax; the source is lowered to Luau keeping
// the line numbers and runs on the Luau VM (with native code generation if needed).
//
//  From Lua 5.4 (not in Luau): bit operations & | ~ << >> ~x, goto / ::label::, local x <const>, local f <close>,
//                              hexadecimal floats (0x1p4)
//  From Luau: type annotations (erased), continue, += ..= //=, if-expressions, `text {expression}`, @native
//  LuaQ extensions:
//    class Name [extends Base] ... end   (implicit self in methods, static, super, metamethods like __tostring)
//    enum Color { Red, Green = 5 }, const X = 1, match d case 1, 2 then ... case _ if k then ... else ... end
//    x => x * 2, (a, b) => do ... end, function f(a, b = 10), a?.b?.c(), a ?? b, a ??= b
//    defer expression, local {name, age} = person, local [x, y] = point, f(...list), {...a, ...b, k = 1}
//    async function / await (seconds, a task or a function), spawn, wait; the aliases != ! && ||
namespace Conqueror::LuaQ
{
    struct Diagnostic
    {
        int Line = 0;
        int Column = 0;
        std::string Message;
    };

    struct CompileOptions
    {
        std::string ChunkName = "luaq";
        // If the file has no top-level return and there is a class with this name (or a single
        // one), the module returns it
        std::string AutoReturnClass;
    };

    // Translates LuaQ source into Luau source; false and the diagnostics on errors
    CQ_API bool Compile(const std::string& source, const CompileOptions& options, std::string& luauOut, std::vector<Diagnostic>& errors);

    // The runtime library (Luau source): the __luaq table, class/async/close/spread helpers, the
    // spawn / wait / isinstance / range global functions and the Lua 5.4 compatibility additions
    CQ_API const char* Prelude();
}
