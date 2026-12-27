#pragma once

#include "Core/Base/Base.h"

#include <cstddef>
#include <functional>

namespace Conqueror::Threads
{
    // Calls job(i) once for every i below count, on this thread and up to three helpers, and returns when all are done. The jobs must not touch each other's data.
    // The helpers sleep between two calls. Without threads (Web), or while another thread is in here, everything runs on the calling thread.
    // An exception of a job reaches the caller after the others have finished
    CQ_API void ParallelFor(size_t count, const std::function<void(size_t)>& job);
}
