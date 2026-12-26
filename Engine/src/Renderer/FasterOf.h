#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace Conqueror
{
    // Two ways to draw the same picture, of which one graphics card likes the first and another one the second: the engine times both on the computer it runs on
    // and keeps the faster one. (Liste 4 item 2: the bounce light's filter in compute groups takes a fifth of the pixel shader's time on an RX 580; on an
    // Intel HD 620 the whole pass became 3.5 ms slower with it.) The first is used until the choice is made, without time queries, and in automated tests
    // (every run draws the same way; CQ_FASTER_OF=1 measures there too)
    class CQ_API FasterOf
    {
    public:
        FasterOf(const char* name, const char* first, const char* second);
        ~FasterOf();
        FasterOf(const FasterOf&) = delete;
        FasterOf& operator=(const FasterOf&) = delete;

        // true: draw the first way now. The work until End() is what is timed. size: the number of pixels, only passes of the same size are compared
        bool Begin(uint64_t size);
        void End();

        bool Decided() const { return m_State == State::Decided; }
        // One line per choice (Performance Report)
        static std::string Report();

    private:
        enum class State { Open, Decided, GivenUp };
        struct Sample { uint32_t Begin = 0, End = 0; bool First = true; };

        void Collect();
        void DropPending();
        void Finish(State state);

        std::string m_Name, m_Names[2];
        State m_State = State::Open;
        bool m_UseFirst = true;
        uint64_t m_Size = 0;
        uint32_t m_Uses = 0, m_OtherSize = 0;
        Sample m_Current;
        std::deque<Sample> m_Pending;
        std::vector<double> m_Ms[2];
        double m_Median[2] = {};
    };
}
