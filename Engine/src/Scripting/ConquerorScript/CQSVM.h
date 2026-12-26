#pragma once

#include "CQSOpCode.h"
#include "CQSValue.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::CQS
{
    // A call frame living on the C stack (shared by the interpreter and the JIT). A linked list for error traces
    // and GC roots.
    struct CQSFrame
    {
        CQSClosureObject* Closure = nullptr;
        Value*            Base = nullptr;     // Base[0] = the callee / this, Base[1..] = the arguments
        int               ArgCount = 0;
        const CQSInstr*   IP = nullptr;       // the last synchronised instruction (error line)
        CQSFrame*         Parent = nullptr;
    };

    enum class VMResult
    {
        Success,
        CompileError,
        RuntimeError
    };

    struct CQSStats
    {
        uint64_t Calls = 0;
        uint64_t JitCompiledFunctions = 0;
        uint64_t JitCalls = 0;
        uint64_t GCRuns = 0;
        uint64_t GCFreed = 0;
    };

    class CQSVM
    {
    public:
        CQSVM();
        ~CQSVM();
        CQSVM(const CQSVM&) = delete;
        CQSVM& operator=(const CQSVM&) = delete;

        // ── Compile / run ──
        // Compiles the source; on success returns the module function (does not run it yet)
        CQSFunctionObject* Compile(const std::string& source, const std::string& sourceName, std::vector<std::string>& errors,
                                   std::vector<std::string>* warnings = nullptr);
        // Run the module (class / function / global definitions)
        bool RunModule(CQSFunctionObject* module);
        // Compile + run
        VMResult Interpret(const std::string& source, const std::string& sourceName = "<string>");
        // Evaluate a single expression (console / REPL). If it is not an expression it runs it as a
        // statement.
        bool Evaluate(const std::string& source, Value& result, std::string& error);

        // ── Globals ──
        int   GlobalSlot(const std::string& name);              // creates it if missing (undefined)
        int   FindGlobalSlot(const std::string& name) const;    // -1: none
        bool  IsGlobalDefined(int slot) const { return slot >= 0 && (size_t)slot < m_GlobalCount && m_GlobalDefined[(size_t)slot]; }
        const Value& GetGlobalValue(int slot) const { return m_GlobalValues[(size_t)slot]; }
        const std::string& GetGlobalName(int slot) const { return m_GlobalNames[(size_t)slot]; }
        size_t GetGlobalCount() const { return m_GlobalNames.size(); }
        void  DefineNative(const std::string& name, NativeFn function, int arity);
        void  DefineGlobal(const std::string& name, Value value);
        bool  GetGlobal(const std::string& name, Value& outValue) const;
        CQSClassObject* FindClass(const std::string& name) const;

        // ── Calls from the host program ──
        // callee: closure / native / bound method / class. false on error (GetLastError).
        bool Call(Value callee, const Value* args, int argc, Value* result = nullptr);
        // receiver.name(args): if there is no method and optional is set, returns true silently
        // (found=false)
        bool CallMethod(Value receiver, const std::string& name, const Value* args, int argc, Value* result = nullptr, bool* found = nullptr);
        // Create a class instance: field initialisers + constructor
        CQSInstanceObject* Instantiate(CQSClassObject* cls, const Value* args, int argc, uint32_t entityHandle = 0xFFFFFFFF);

        // Protects the values the host program holds from the GC
        uint32_t Pin(Value v);
        void     Unpin(uint32_t handle);

        // ── Errors ──
        const std::string& GetLastError() const { return m_LastError; }
        void SetErrorCallback(std::function<void(const std::string&)> cb) { m_ErrorCallback = std::move(cb); }
        // From native functions: throw an error that can be caught in the script (propagates after the
        // native returns)
        void ThrowError(const std::string& message);

        // ── GC ──
        void CollectGarbage();      // everything, at once
        void CollectStep();         // when ShouldCollect: marks, or frees the next part of what the last mark did not reach
        void MaybeCollect() { if (CQSHeap::Get().ShouldCollect()) CollectStep(); }

        // ── JIT ──
        void SetJitEnabled(bool enabled) { m_JitEnabled = enabled; }
        bool IsJitEnabled() const { return m_JitEnabled; }
        void SetJitThreshold(uint32_t calls) { m_JitThreshold = calls; }
        const CQSStats& GetStats() const { return m_Stats; }

        // ── Old API compatibility (native bridge) ──
        void SetCurrentInstance(CQSInstanceObject* instance) { m_CurrentInstance = instance; }
        CQSInstanceObject* GetCurrentInstance() const { return m_CurrentInstance; }
        void  Push(Value value) { *m_StackTop++ = value; }
        Value Pop() { return *--m_StackTop; }
        Value Peek(int distance = 0) const { return *(m_StackTop - 1 - distance); }

        // If the instance belongs to an entity, the "current entity" is changed for the duration of the call
        // (the native bridge uses it)
        using EntityContextFn = uint32_t (*)(uint32_t newEntity);   // returns the old one
        void SetEntityContextHook(EntityContextFn fn) { m_EntityContextHook = fn; }

        // ─────────── Internal use (interpreter + JIT helpers) ───────────
        // Base[0] = the callee, Base[1..argc] = the arguments. The result is written into Base[0]. Error: false (an exception pending).
        bool CallValue(Value* base, int argc);
        bool CallClosure(CQSClosureObject* closure, Value* base, int argc);
        bool InvokeMethod(Value* base, int argc, const std::string& name, CQSPropertyCache* cache);
        bool Execute(CQSFrame& frame);

        bool  HasException() const { return m_HasException; }
        Value TakeException();
        // Create a runtime error (an Exception instance) and make it pending
        void  RuntimeError(const char* format, ...);
        void  SetException(Value ex);

        CQSFrame* CurrentFrame() const { return m_CurrentFrame; }
        void      SetCurrentFrame(CQSFrame* f) { m_CurrentFrame = f; }
        Value*    StackLimit() const { return m_StackEnd; }
        Value*&   StackTopRef() { return m_StackTop; }

        CQSUpvalueObject* CaptureUpvalue(Value* local);
        void              CloseUpvalues(Value* last);

        // Helper operations (used by the interpreter's slow path and the JIT)
        bool ArithSlow(OpCode op, Value* a, const Value* b);           // a = a op b
        bool CompareSlow(OpCode op, const Value& a, const Value& b, bool& out);
        bool GetProperty(Value* slot, const std::string& name, CQSPropertyCache* cache);   // slot = slot.name
        bool SetProperty(const Value& obj, const std::string& name, const Value& v, CQSPropertyCache* cache);
        bool GetIndex(Value* slot, const Value& index);                 // slot = slot[index]
        bool SetIndex(const Value& obj, const Value& index, const Value& v);
        bool IterPrep(Value* slot, int vars);
        int  IterNext(Value* seqSlot, Value* out, int vars);           // 1: there is an element, 0: done, -1: error
        bool IsInstanceOfType(const Value& v, const std::string& type);
        bool CastToType(Value* slot, const std::string& type);
        Value MakeStringValue(std::string&& s);
        bool ValueToString(const Value& v, std::string& out);        // Calls the ToString() methods
        bool FormatValue(const Value& v, const std::string& format, std::string& out);
        bool CreateClass(Value* slot, CQSClassObject* templ);
        bool InheritClass(Value* classSlot, const Value& base, bool lenient);
        bool DefineMethod(Value* classSlot, const std::string& name, const Value& method, int kind);
        bool NewArray(Value* slot, const std::string& elementType);
        bool GetDynamic(Value* out, const Value& self, const std::string& name, int globalSlot);
        bool GetSuperMethod(Value* slot, const std::string& name);
        bool SuperInvoke(Value* base, int argc, const std::string& name);

        Value* GlobalValues() { return m_GlobalValues.get(); }
        uint8_t* GlobalDefinedFlags() { return m_GlobalDefined.get(); }

        uint32_t JitThreshold() const { return m_JitThreshold; }
        CQSStats& MutableStats() { return m_Stats; }

        static constexpr int kMaxFrames = 1000;
        static constexpr size_t kMaxGlobals = 65536;
        static constexpr size_t kStackSize = 1 << 18;   // 262144 slot (4 MB)

    private:
        void  DefineBuiltins();
        void  LoadPrelude();
        void  ReportError(const std::string& message);
        bool  FinishHostCall(Value* base, bool ok, Value* result);
        std::string BuildStackTrace() const;
        bool  InvokeBuiltinMethod(Value* base, int argc, const std::string& name, bool& handled);
        bool  CallInstanceMethodWithEntity(CQSInstanceObject* inst, CQSClosureObject* closure, Value* base, int argc);
        bool  ConstructInstance(Value* base, int argc, CQSClassObject* cls);
        void  MarkAll();     // marks from the roots of every live VM and starts the sweep
        void  MarkRoots();
        static std::vector<CQSVM*>& LiveVMs();

        std::unique_ptr<Value[]> m_Stack;
        Value*  m_StackTop = nullptr;
        Value*  m_StackEnd = nullptr;
        CQSFrame* m_CurrentFrame = nullptr;
        int     m_FrameDepth = 0;
        CQSUpvalueObject* m_OpenUpvalues = nullptr;

        // Fixed capacity: the addresses do not change (the JIT code embeds the global addresses
        // directly)
        std::unique_ptr<Value[]>   m_GlobalValues;
        std::unique_ptr<uint8_t[]> m_GlobalDefined;
        size_t                     m_GlobalCount = 0;
        std::vector<std::string> m_GlobalNames;
        std::unordered_map<std::string, int> m_GlobalIndex;

        std::vector<CQSFunctionObject*> m_Modules;      // GC root
        std::unordered_map<uint32_t, Value> m_Pinned;
        uint32_t m_NextPin = 1;

        bool        m_HasException = false;
        Value       m_Exception;
        std::string m_LastError;
        std::function<void(const std::string&)> m_ErrorCallback;

        CQSInstanceObject* m_CurrentInstance = nullptr;
        EntityContextFn    m_EntityContextHook = nullptr;

        bool     m_HostLenient = false;           // a call from the host program: trim the extra arguments
        uint32_t m_PendingEntity = 0xFFFFFFFF;    // Instantiate: the entity of the instance to create

        bool     m_JitEnabled = true;
        uint32_t m_JitThreshold = 2;     // compile after this many calls
        uint32_t m_OsrThreshold = 300;   // switch from the interpreter to native code after this many loop iterations
        CQSStats m_Stats;

        friend class CQSEngine;
        friend class CQSJit;
    };

    // ── Native argument helpers ──
    inline const Value& NativeArg(int argc, Value* args, int i)
    {
        static const Value s_Null;
        return i < argc ? args[i] : s_Null;
    }
}
