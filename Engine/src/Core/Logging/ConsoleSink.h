#pragma once

#include <spdlog/sinks/base_sink.h>
#include <mutex>
#include <functional>

namespace Conqueror
{
    // Custom spdlog sink - for sending messages to the ConsolePanel
    template<typename Mutex>
    class ConsoleSink : public spdlog::sinks::base_sink<Mutex>
    {
    public:
        using MessageCallback = std::function<void(const std::string&, int)>; // message, level
        
        // Takes the same lock as sink_it_: once the callback is removed (e.g. while the panel is
        // destroyed) the background log thread cannot call it.
        void SetCallback(MessageCallback callback)
        {
            std::lock_guard<Mutex> lock(this->mutex_);
            m_Callback = std::move(callback);
        }

    protected:
        void sink_it_(const spdlog::details::log_msg& msg) override
        {
            if (!m_Callback)
                return;

            // Format the message
            spdlog::memory_buf_t formatted;
            spdlog::sinks::base_sink<Mutex>::formatter_->format(msg, formatted);
            std::string message = fmt::to_string(formatted);

            // Convert the level to int (0=trace, 1=debug, 2=info, 3=warn, 4=error, 5=critical)
            int level = static_cast<int>(msg.level);

            // Call the callback
            m_Callback(message, level);
        }

        void flush_() override
        {
            // A flush, if needed, goes here
        }

    private:
        MessageCallback m_Callback;
    };

    using ConsoleSink_mt = ConsoleSink<std::mutex>;
    using ConsoleSink_st = ConsoleSink<spdlog::details::null_mutex>;
}
