#pragma once

#include "Core/Base/Base.h"
#include "CQSVM.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Conqueror::CQS
{
    // A field of a script class shown in the Inspector
    struct CQSScriptField
    {
        std::string Name;
        std::string TypeName;
        Value       DefaultValue;        // primitive types only (null / bool / int / float)
        std::string DefaultString;       // text default (copied from a temporary VM)
        bool        IsStringDefault = false;
        bool        HasDefault = false;
        std::vector<std::string> Attributes;
    };

    // ConquerorScript runtime: the only interface through which the engine talks to CQS.
    class CQ_API CQSEngine
    {
    public:
        static void Init();
        static void Shutdown();

        // At the start / end of game mode: a clean VM (static state does not carry over between
        // sessions)
        static void ResetRuntime();

        // Load a script file (the same content is not run again in the same VM)
        static bool LoadScript(const std::string& path, std::string* error = nullptr);
        static bool ExecuteFile(const std::string& path) { return LoadScript(path); }
        // Reload a script saved during the game: running instances move to the new class, the field values are kept by
        // name
        static int HotReload(const std::string& path, std::string* error = nullptr);
        static bool ExecuteString(const std::string& source, const std::string& name = "<string>");
        // Console: evaluate an expression / statement; the result as text
        static bool Evaluate(const std::string& source, std::string& output);

        // A class instance (pinned); the first script class in the file if className is empty
        static void* Instantiate(const std::string& className, uint32_t entityHandle);
        static void  DestroyInstance(void* instance);
        static bool  HasMethod(void* instance, const std::string& method);
        // Old interface: a single float argument (ts)
        static void  Invoke(void* instance, const std::string& methodName, float ts, void* scene = nullptr);
        static bool  InvokeMethod(void* instance, const std::string& methodName, const Value* args, int argc, Value* result = nullptr);
        static bool  SetField(void* instance, const std::string& field, const Value& value);
        static bool  GetField(void* instance, const std::string& field, Value& value);

        // End of frame: garbage collection if needed
        static void EndFrame();

        // The classes in the file and their inspector fields (by compiling without running)
        static bool GetScriptClasses(const std::string& path, std::vector<std::string>& classes, std::string* error = nullptr);
        static bool GetScriptFields(const std::string& path, const std::string& className, std::vector<CQSScriptField>& fields, std::string* error = nullptr);
        // Only compile the source (syntax check / editor)
        static bool CheckSyntax(const std::string& source, const std::string& name, std::vector<std::string>& errors,
                                std::vector<std::string>* warnings = nullptr);

        static CQSVM* GetVM() { return s_VM.get(); }
        static void*  GetActiveScene();
        static std::string GetFirstScriptClass(const std::string& path);

        // The total number of script errors reported and the last one (compile + run; automation tests)
        static uint64_t GetErrorCount();
        static std::string GetLastError();

        static void SetJitEnabled(bool enabled);
        static bool IsJitEnabled() { return s_JitEnabled; }

    private:
        static void CreateVM();
        static void OnScriptError(const std::string& message);

        static std::unique_ptr<CQSVM> s_VM;
        static inline std::unordered_map<std::string, std::string> s_LoadedHashes;    // path -> content digest (this VM)
        static inline std::unordered_map<std::string, std::vector<std::string>> s_FileClasses;
        static inline std::unordered_map<void*, uint32_t> s_Pins;
        static inline std::unordered_map<std::string, double> s_LastErrorTime;
        static inline bool s_JitEnabled = true;
        static void CountError(const std::string& message);
    };
}
