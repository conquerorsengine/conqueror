#pragma once

#include <exception>
#include <functional>
#include <future>
#include <type_traits>
#include <utility>

// Builds without threads (the Web player with Player Settings > Web > Threads off: opens on any server without SharedArrayBuffer):
// std::thread / std::async(std::launch::async) throw there. The engine asks through this header; background work runs at once at the
// call site (a future with the result ready is returned, the "is it ready" polling stays the same).
namespace Conqueror::Threads
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    inline constexpr bool Available = false;
#else
    inline constexpr bool Available = true;
#endif

    // instead of std::async(std::launch::async, f, args...)
    template<typename F, typename... Args>
    auto Async(F&& f, Args&&... args) -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>
    {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;
        if constexpr (Available)
        {
            return std::async(std::launch::async, std::forward<F>(f), std::forward<Args>(args)...);
        }
        else
        {
            std::promise<R> promise;
            try
            {
                if constexpr (std::is_void_v<R>)
                {
                    std::invoke(std::forward<F>(f), std::forward<Args>(args)...);
                    promise.set_value();
                }
                else
                    promise.set_value(std::invoke(std::forward<F>(f), std::forward<Args>(args)...));
            }
            catch (...)
            {
                promise.set_exception(std::current_exception());
            }
            return promise.get_future();
        }
    }
}
