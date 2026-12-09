#pragma once

// Internal structures of the LuaQ compiler: tokens, AST, the parser and the Luau emitter (LuaQ*.cpp
// only)

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace Conqueror::LuaQ::Detail
{
    struct CompileError
    {
        int Line = 0, Col = 0;
        std::string Message;
    };

    // ───────────────────────────── Tokens
    enum class Tok { Eof, Name, Number, String, Interp, Op };

    struct Token
    {
        Tok Type = Tok::Eof;
        std::string Text;          // name, raw number, raw string (with its quotes), operator
        int Line = 1, Col = 1;
    };

    std::vector<Token> Lex(const std::string& source);

    // ───────────────────────────── AST
    struct Expr;
    struct Stat;
    struct Block;
    using ExprP = std::unique_ptr<Expr>;
    using StatP = std::unique_ptr<Stat>;

    struct Param
    {
        std::string Name;
        ExprP Default;             // LuaQ: default value
    };

    struct FuncBody
    {
        std::vector<Param> Params;
        bool Vararg = false;
        bool Async = false;
        bool ImplicitSelf = false; // class methods and a:b() declarations
        std::unique_ptr<Block> Body;
        int Line = 0;
    };

    enum class EK
    {
        Nil, True, False, Number, String, Vararg, Function, Table, Binary, Unary, Name,
        Field, Index, Call, Method, Paren, IfElse, Interp, Coalesce, Super, Spread, Await
    };

    struct TableItem
    {
        enum Kind { Positional, Named, Keyed, SpreadItem } K = Positional;
        std::string Name;
        ExprP Key, Value;
    };

    struct Expr
    {
        EK Kind = EK::Nil;
        int Line = 0, Col = 0;
        std::string Text;          // name / number / string / operator / field or method name
        ExprP A, B;                // binary (A op B), unary (A), field (A.Text), index (A[B]), call (A(...)), paren, ??
        std::vector<ExprP> List;   // call arguments; if-expression: [c1, v1, c2, v2, ..., else]; interp expressions
        std::vector<TableItem> Items;
        std::unique_ptr<FuncBody> Func;
        std::vector<std::string> Parts;  // interp: raw text pieces (List.size() + 1)
        bool Optional = false;     // ?. ?[ ?: ?( : if the object is nil the rest of the chain is nil
    };

    enum class SK
    {
        Local, Assign, Compound, CallStat, Do, While, Repeat, If, NumFor, GenFor, Function, LocalFunction,
        Return, Break, Continue, Goto, Label, Class, Match, Defer, Enum, Destructure, Empty
    };

    struct ClassMember
    {
        enum Kind { Method, StaticMethod, Field, StaticField } K = Method;
        std::string Name;
        std::unique_ptr<FuncBody> Func;
        ExprP Value;
        int Line = 0;
        std::vector<std::string> Attributes;
    };

    struct MatchCase
    {
        std::vector<ExprP> Patterns;
        bool Wildcard = false;
        ExprP Guard;
        std::unique_ptr<Block> Body;
        int Line = 0;
    };

    struct Stat
    {
        SK Kind = SK::Empty;
        int Line = 0, Col = 0;
        std::vector<std::string> Names;      // local / for / destructure / enum names
        std::vector<std::string> Attribs;    // local: "", "const", "close"
        std::vector<ExprP> Targets, Values;  // assignment targets / values; return; for bounds; if conditions
        std::string Op;                      // compound operator; goto / label name
        std::vector<std::string> FuncPath;   // function a.b.c:d
        bool FuncMethod = false;
        std::unique_ptr<FuncBody> Func;
        std::unique_ptr<Block> Body, Else;
        std::vector<std::unique_ptr<Block>> Blocks;  // if branches
        ExprP Cond;                          // while / repeat condition, match subject
        std::string ClassName;
        ExprP Base;
        std::vector<ClassMember> Members;
        std::vector<MatchCase> Cases;
        std::vector<ExprP> EnumValues;       // parallel to Names (nullptr = automatic)
        StatP Inner;                         // the deferred statement
        bool ArrayPattern = false;           // local [a, b] = ...
        std::vector<std::string> Attributes; // @native vb.
    };

    struct Block
    {
        std::vector<StatP> Stats;
        int EndLine = 0;
    };

    struct Chunk
    {
        std::unique_ptr<Block> Body;
    };

    Chunk Parse(const std::vector<Token>& tokens);

    struct EmitOptions
    {
        std::string AutoReturnClass;
    };
    std::string Emit(const Chunk& chunk, const EmitOptions& options);
}
