#pragma once

#include "Core/Base/Base.h"
#include "Scripting/ScriptTypes.h"
#include "Scripting/ConquerorScript/CQSValue.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::Scripting
{
    // The engine side of a scripting language. The scene, the Inspector and the Code Editor use this interface
    // independently of the language. All languages reach the engine API through the same "nativebridge" registration
    // table; arguments are carried as CQS::Value.
    class CQ_API ScriptRuntime
    {
    public:
        virtual ~ScriptRuntime() = default;

        virtual const char* GetName() const = 0;                   // "ConquerorScript", "LuaQ", "Python" ...
        virtual const char* GetLanguageId() const = 0;             // "cqs", "luaq", "py", "cs", "java", "cpp"
        virtual std::vector<std::string> GetExtensions() const = 0; // ".cqs" ...
        virtual bool IsAvailable() const { return true; }
        virtual std::string GetUnavailableReason() const { return ""; }

        // Play mode life cycle
        virtual void OnPlayStart() {}
        virtual void OnPlayStop() {}
        virtual void EndFrame() {}

        virtual bool LoadScript(const std::string& path, std::string* error) = 0;
        virtual std::string GetDefaultClass(const std::string& path) = 0;
        virtual void* CreateInstance(const std::string& path, const std::string& className, uint32_t entity) = 0;
        virtual void DestroyInstance(void* instance) = 0;
        virtual bool HasMethod(void* instance, const std::string& method) = 0;
        virtual bool Invoke(void* instance, const std::string& method, const CQS::Value* args, int argc) = 0;
        // A call that also wants the return value (InvokeMethod); languages that do not support it
        // return null
        virtual bool InvokeWithResult(void* instance, const std::string& method, const CQS::Value* args, int argc, CQS::Value* result)
        {
            if (result)
                *result = CQS::Value::MakeNull();
            return Invoke(instance, method, args, argc);
        }
        virtual bool SetField(void* instance, const std::string& field, const ScriptValue& value) = 0;
        virtual bool GetField(void* instance, const std::string& field, ScriptValue& value, std::string* display = nullptr) = 0;
        virtual int  HotReload(const std::string& path, std::string* error) { (void)path; (void)error; return 0; }

        // Inspection without running (Inspector / Code Editor)
        virtual bool GetClasses(const std::string& path, std::vector<std::string>& classes, std::string* error) = 0;
        virtual bool GetFields(const std::string& path, const std::string& className, std::vector<ScriptFieldInfo>& fields, std::string* error) = 0;
        virtual bool CheckSyntax(const std::string& source, const std::string& name, std::vector<std::string>& errors, std::vector<std::string>* warnings)
        {
            (void)source; (void)name; (void)errors; (void)warnings;
            return true;
        }
        // Is a syntax check running in the background (the editor asks again to get the result)
        virtual bool HasPendingSyntaxCheck() const { return false; }
        virtual std::string GetNewScriptTemplate(const std::string& className) const = 0;
    };

    class CQ_API ScriptRuntimes
    {
    public:
        static void Init();
        static void Shutdown();

        static const std::vector<ScriptRuntime*>& All();
        static ScriptRuntime* ForPath(const std::string& path);
        static ScriptRuntime* ForLanguage(const std::string& languageId);
        static bool IsScriptFile(const std::string& path);

        static void PlayStart();
        static void PlayStop();
        static void EndFrame();

        // Script instances whose entity was deleted during the game (after OnDestroy was called): they are no longer
        // called in the same frame (IsRetired) and are destroyed with FlushRetired while the call stack is empty (end
        // of the frame / stopping the game). So the instance of a script that deletes its own entity in Update is not
        // freed while it is still running.
        static void RetireInstance(ScriptRuntime* runtime, void* instance);
        static bool IsRetired(void* instance);
        static void FlushRetired();

        // Values shared between scripts (GlobalSet/GlobalGet): kept for the whole game session, across scene changes
        static std::unordered_map<std::string, ScriptValue>& Globals();

        // CQS::Value <-> ScriptValue
        static CQS::Value ToValue(const ScriptValue& v);
        static ScriptValue FromValue(const CQS::Value& v, bool* representable = nullptr);
    };

    // Unity Code Optimization (the status bar's Debug Mode / Release Mode) and Build Settings > Script Debugging: when on, compiled
    // scripts (C++, C, Rust, Zig, C#) are built without optimisation and with full debug info; a debugger can be attached to the
    // editor / game and step through the script. When off (Release) they are optimised. The scripts are recompiled when it changes
    CQ_API bool& ScriptDebugMode();
}
