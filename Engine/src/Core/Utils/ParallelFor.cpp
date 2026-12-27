#include "ParallelFor.h"
#include "Threads.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <mutex>
#include <thread>

namespace Conqueror::Threads
{
    namespace
    {
        class Helpers
        {
        public:
            Helpers()
            {
                const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
                for (unsigned i = 0; i < std::min(3u, cores - 1); ++i)
                    std::thread([this] { Loop(); }).detach();   // (this object lives as long as the process)
            }

            // False: another thread is using the helpers
            bool Run(size_t count, const std::function<void(size_t)>& job)
            {
                std::unique_lock caller(m_Caller, std::try_to_lock);
                if (!caller)
                    return false;
                {
                    std::lock_guard lock(m_Mutex);
                    m_Job = &job;
                    m_Count = count;
                    m_Next.store(0, std::memory_order_relaxed);
                    m_Error = nullptr;
                    ++m_Round;
                }
                m_Start.notify_all();
                Work(job, count);
                std::unique_lock lock(m_Mutex);
                m_Job = nullptr;   // a helper that wakes up only now has nothing to do any more
                m_Done.wait(lock, [this] { return m_Working == 0; });
                if (m_Error)
                    std::rethrow_exception(m_Error);
                return true;
            }

        private:
            void Loop()
            {
                uint64_t seen = 0;
                std::unique_lock lock(m_Mutex);
                for (;;)
                {
                    m_Start.wait(lock, [&] { return m_Round != seen; });
                    seen = m_Round;
                    if (!m_Job)
                        continue;
                    const std::function<void(size_t)>& job = *m_Job;
                    const size_t count = m_Count;
                    ++m_Working;
                    lock.unlock();
                    Work(job, count);
                    lock.lock();
                    if (--m_Working == 0)
                        m_Done.notify_one();
                }
            }

            void Work(const std::function<void(size_t)>& job, size_t count)
            {
                for (size_t i = m_Next.fetch_add(1, std::memory_order_relaxed); i < count; i = m_Next.fetch_add(1, std::memory_order_relaxed))
                {
                    try
                    {
                        job(i);
                    }
                    catch (...)
                    {
                        std::lock_guard lock(m_Mutex);
                        if (!m_Error)
                            m_Error = std::current_exception();
                    }
                }
            }

            std::mutex m_Caller;   // held for the whole call
            std::mutex m_Mutex;    // everything below
            std::condition_variable m_Start, m_Done;
            const std::function<void(size_t)>* m_Job = nullptr;
            size_t m_Count = 0;
            uint64_t m_Round = 0;
            int m_Working = 0;
            std::exception_ptr m_Error;
            std::atomic<size_t> m_Next{ 0 };
        };
    }

    void ParallelFor(size_t count, const std::function<void(size_t)>& job)
    {
        if constexpr (Available)
            if (count > 1)
            {
                static Helpers& s_Helpers = *new Helpers();
                if (s_Helpers.Run(count, job))
                    return;
            }
        for (size_t i = 0; i < count; ++i)
            job(i);
    }
}
