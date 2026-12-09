#pragma once

// <execinfo.h> (backtrace, backtrace_symbols, backtrace_symbols_fd) only arrived in Android API 33 and does not exist on QNX.
// On these systems the same functions are provided with _Unwind_Backtrace + dladdr; the output is in the glibc format:
// "file(symbol+0xN) [address]".
#if (defined(__ANDROID__) && __ANDROID_API__ < 33) || defined(__QNX__) || defined(__FreeBSD__) || defined(__OpenBSD__) || \
    defined(__NetBSD__) || defined(__DragonFly__)

#include <dlfcn.h>
#include <unistd.h>
#include <unwind.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Conqueror::ExecInfoCompat
{
    struct UnwindState
    {
        void** Frames;
        int Max;
        int Count;
    };

    inline _Unwind_Reason_Code Step(_Unwind_Context* context, void* arg)
    {
        auto* state = static_cast<UnwindState*>(arg);
        const uintptr_t pc = _Unwind_GetIP(context);
        if (pc)
        {
            if (state->Count >= state->Max)
                return _URC_END_OF_STACK;
            state->Frames[state->Count++] = reinterpret_cast<void*>(pc);
        }
        return _URC_NO_REASON;
    }

    inline int Format(void* frame, char* out, size_t size)
    {
        Dl_info info{};
        if (dladdr(frame, &info) && info.dli_fname)
        {
            if (info.dli_sname)
                return std::snprintf(out, size, "%s(%s+0x%zx) [%p]", info.dli_fname, info.dli_sname,
                                     (size_t)((uintptr_t)frame - (uintptr_t)info.dli_saddr), frame);
            return std::snprintf(out, size, "%s(+0x%zx) [%p]", info.dli_fname, (size_t)((uintptr_t)frame - (uintptr_t)info.dli_fbase), frame);
        }
        return std::snprintf(out, size, "[%p]", frame);
    }
}

inline int backtrace(void** frames, int max)
{
    Conqueror::ExecInfoCompat::UnwindState state{ frames, max, 0 };
    _Unwind_Backtrace(&Conqueror::ExecInfoCompat::Step, &state);
    return state.Count;
}

// A single memory block like glibc: the pointer table + the strings (the caller releases it with
// free())
inline char** backtrace_symbols(void* const* frames, int count)
{
    if (count <= 0)
        return nullptr;
    constexpr size_t kLine = 512;
    char* block = static_cast<char*>(std::malloc(sizeof(char*) * (size_t)count + kLine * (size_t)count));
    if (!block)
        return nullptr;
    char** table = reinterpret_cast<char**>(block);
    char* text = block + sizeof(char*) * (size_t)count;
    for (int i = 0; i < count; ++i)
    {
        table[i] = text + kLine * (size_t)i;
        Conqueror::ExecInfoCompat::Format(frames[i], table[i], kLine);
    }
    return table;
}

inline void backtrace_symbols_fd(void* const* frames, int count, int fd)
{
    char line[512];
    for (int i = 0; i < count; ++i)
    {
        int n = Conqueror::ExecInfoCompat::Format(frames[i], line, sizeof(line) - 1);
        if (n < 0)
            continue;
        n = n > (int)sizeof(line) - 2 ? (int)sizeof(line) - 2 : n;
        line[n++] = '\n';
        if (::write(fd, line, (size_t)n) < 0)
            return;
    }
}

#elif defined(__EMSCRIPTEN__)
// Web: the WebAssembly stack cannot be read as addresses; the call stack is written as text by Emscripten (browser
// console)
#include <emscripten/emscripten.h>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

inline int backtrace(void**, int) { return 0; }
inline char** backtrace_symbols(void* const*, int) { return static_cast<char**>(std::calloc(1, sizeof(char*))); }
inline void backtrace_symbols_fd(void* const*, int, int fd)
{
    static char stack[8192];
    const int n = emscripten_get_callstack(EM_LOG_C_STACK | EM_LOG_NO_PATHS, stack, (int)sizeof(stack));
    if (n > 0 && ::write(fd, stack, std::strlen(stack)) < 0)
        return;
}
#else
    #include <execinfo.h>
#endif
