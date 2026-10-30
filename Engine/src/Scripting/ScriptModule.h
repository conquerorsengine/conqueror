#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <memory>
#include <vector>

namespace Conqueror
{
    class ScriptableEntity;

    // Interface for DLL / SO module management
    class ScriptModule
    {
    public:
        virtual ~ScriptModule() = default;

        // Load the module
        virtual bool Load(const std::string& path) = 0;
        
        // Unload the module
        virtual void Unload() = 0;
        
        // Is the module loaded?
        virtual bool IsLoaded() const = 0;
        
        // Get a function pointer
        virtual void* GetFunction(const std::string& name) = 0;

        // Return the class names of the exported Create* functions
        virtual std::vector<std::string> GetExportedClassNames() = 0;

        // Create a platform-specific module
        static std::unique_ptr<ScriptModule> Create();
    };
}
