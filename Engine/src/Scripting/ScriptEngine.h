#pragma once

#include "ScriptModule.h"
#include "ScriptableEntity.h"
#include <unordered_map>
#include <string>
#include <memory>

namespace Conqueror
{
    // Loads and manages script modules
    class CQ_API ScriptEngine
    {
    public:
        static void Init();
        static void Shutdown();

        // Load a script module
        static bool LoadModule(const std::string& moduleName, const std::string& path);
        
        // Unload a script module
        static void UnloadModule(const std::string& moduleName);
        
        // Is the module loaded?
        static bool IsModuleLoaded(const std::string& moduleName);
        
        // Create a script instance
        static ScriptableEntity* CreateScriptInstance(const std::string& moduleName, const std::string& className);

        // Return the Create* class names the module exports
        static std::vector<std::string> GetModuleClassNames(const std::string& moduleName);

    private:
        static std::unordered_map<std::string, std::unique_ptr<ScriptModule>> s_Modules;
    };
}
