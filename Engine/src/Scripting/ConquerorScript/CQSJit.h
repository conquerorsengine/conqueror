#pragma once

#include <cstddef>

namespace Conqueror::CQS
{
    class CQSVM;
    struct CQSFrame;
    struct CQSFunctionObject;

    // Bytecode -> native machine code (sljit). On an unsupported platform the interpreter is used.
    class CQSJit
    {
    public:
        static bool IsSupported();
        static bool Compile(CQSVM* vm, CQSFunctionObject* fn);
        // startPc > 0: entry from the interpreter at a hot loop header (OSR); the stack layout is
        // the same
        static bool Run(CQSVM* vm, CQSFrame* frame, int startPc = 0);
        static void FreeCode(void* code);
        static const char* GetTargetName();
    };
}
