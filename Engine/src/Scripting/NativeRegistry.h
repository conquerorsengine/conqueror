#pragma once

#include "Core/Base/Base.h"
#include "ConquerorScript/CQSValue.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::CQS
{
    class CQSVM;
}

namespace Conqueror::Scripting
{
    struct NativeFunctionInfo
    {
        std::string   Name;
        int           Arity = 0;      // -1: variadic
        CQS::NativeFn Function;
    };

    // The "nativebridge" module: all the functions and constants the engine exposes to scripts. One
    // registry table; every language (CQS, Lua, Python, C#, Java, C++) binds to the same table.
    class CQ_API NativeRegistry
    {
    public:
        static constexpr const char* ModuleName = "nativebridge";

        // Registers the engine functions on the first call
        static NativeRegistry& Get();

        void DefineNative(const std::string& name, CQS::NativeFn function, int arity);
        void DefineGlobal(const std::string& name, CQS::Value value);

        const std::vector<NativeFunctionInfo>& GetFunctions() const { return m_Functions; }
        const std::vector<std::pair<std::string, CQS::Value>>& GetConstants() const { return m_Constants; }
        const NativeFunctionInfo* Find(const std::string& name) const;

        // Bind all functions / constants as globals into a CQS VM
        void BindTo(CQS::CQSVM* vm) const;

    private:
        NativeRegistry() = default;

        std::vector<NativeFunctionInfo> m_Functions;
        std::unordered_map<std::string, size_t> m_Index;
        std::vector<std::pair<std::string, CQS::Value>> m_Constants;
    };
}
