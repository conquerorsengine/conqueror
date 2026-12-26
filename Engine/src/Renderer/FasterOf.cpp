#include "Renderer/FasterOf.h"

#include "Core/Automation/Automation.h"
#include "Core/Logging/Log.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Renderer/RHI/RendererAPI.h"

#include <glad/glad.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace Conqueror
{
    namespace
    {
        constexpr uint32_t kWarmUp = 40;     // uses before the first timed one: the driver still works on the programs, the card's clock rises
        constexpr size_t kSamples = 24;      // timed uses of each way
        constexpr uint32_t kGiveUp = 600;    // uses without enough answers: no time queries here
        constexpr double kClearly = 0.95;    // the second way must be at least this much faster

        std::vector<FasterOf*>& All()
        {
            static std::vector<FasterOf*> s_All;
            return s_All;
        }

        // Metal and WebGPU answer a time query with the processor's time, OpenGL ES may have none
        bool TimesTheGraphicsCard()
        {
            const RendererAPI::Backend backend = RendererAPI::GetBackend();
            return RendererAPI::GetAPI() == RendererAPI::API::OpenGL && glQueryCounter && glGenQueries && backend != RendererAPI::Backend::Metal &&
                   backend != RendererAPI::Backend::WebGPU && (backend != RendererAPI::Backend::OpenGL || GLProfile::Current().TimerQueries);
        }

        bool Measures()
        {
            static const bool s_Measures = [] {
                const char* wanted = std::getenv("CQ_FASTER_OF");
                return (wanted ? std::atoi(wanted) != 0 : !Automation::IsActive()) && TimesTheGraphicsCard();
            }();
            return s_Measures;
        }

        double Median(std::vector<double> v)
        {
            std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
            return v[v.size() / 2];
        }
    }

    FasterOf::FasterOf(const char* name, const char* first, const char* second) : m_Name(name), m_Names{ first, second }
    {
        All().push_back(this);
    }

    FasterOf::~FasterOf()
    {
        std::erase(All(), this);   // the queries went with the context
    }

    bool FasterOf::Begin(uint64_t size)
    {
        m_Current = Sample{};
        if (m_State != State::Open || !Measures())
            return m_UseFirst;
        Collect();
        if (m_State != State::Open)
            return m_UseFirst;
        // The Viewport and the Game view may both draw it: the one that came first counts, until it is gone for a while
        if (size != m_Size)
        {
            if (m_Size != 0 && ++m_OtherSize < 60)
                return m_UseFirst;
            m_Size = size;
            m_Uses = 0;
            m_Ms[0].clear();
            m_Ms[1].clear();
            DropPending();
        }
        m_OtherSize = 0;
        const uint32_t use = m_Uses++;
        m_Current.First = use % 4 == 0 || use % 4 == 3;   // first, second, second, first: what drifts meets both
        if (use >= kWarmUp && m_Pending.size() < 16)
        {
            glGenQueries(1, &m_Current.Begin);
            glGenQueries(1, &m_Current.End);
            glQueryCounter(m_Current.Begin, GL_TIMESTAMP);
        }
        if (use >= kGiveUp)
            Finish(State::GivenUp);
        return m_State == State::Open ? m_Current.First : m_UseFirst;
    }

    void FasterOf::End()
    {
        if (!m_Current.Begin)
            return;
        glQueryCounter(m_Current.End, GL_TIMESTAMP);
        m_Pending.push_back(m_Current);
        m_Current = Sample{};
    }

    // Only answers that are there: nothing waits for the graphics card
    void FasterOf::Collect()
    {
        while (!m_Pending.empty())
        {
            const Sample s = m_Pending.front();
            GLint ready = 0;
            glGetQueryObjectiv(s.End, GL_QUERY_RESULT_AVAILABLE, &ready);
            if (!ready)
                break;
            GLuint64 from = 0, to = 0;
            glGetQueryObjectui64v(s.Begin, GL_QUERY_RESULT, &from);
            glGetQueryObjectui64v(s.End, GL_QUERY_RESULT, &to);
            glDeleteQueries(1, &s.Begin);
            glDeleteQueries(1, &s.End);
            m_Pending.pop_front();
            if (to > from)
                m_Ms[s.First ? 0 : 1].push_back((double)(to - from) * 1e-6);
        }
        if (m_Ms[0].size() >= kSamples && m_Ms[1].size() >= kSamples)
        {
            m_Median[0] = Median(m_Ms[0]);
            m_Median[1] = Median(m_Ms[1]);
            m_UseFirst = m_Median[1] >= m_Median[0] * kClearly;
            Finish(State::Decided);
        }
    }

    void FasterOf::DropPending()
    {
        for (const Sample& s : m_Pending)
        {
            glDeleteQueries(1, &s.Begin);
            glDeleteQueries(1, &s.End);
        }
        m_Pending.clear();
    }

    void FasterOf::Finish(State state)
    {
        m_State = state;
        if (m_Current.Begin)
        {
            glDeleteQueries(1, &m_Current.Begin);
            glDeleteQueries(1, &m_Current.End);
            m_Current = Sample{};
        }
        DropPending();
        if (state == State::Decided)
            CQ_CORE_INFO("[Renderer] {0}: {1} ({2} {3:.3f} ms, {4} {5:.3f} ms)", m_Name, m_Names[m_UseFirst ? 0 : 1], m_Names[0], m_Median[0], m_Names[1], m_Median[1]);
    }

    std::string FasterOf::Report()
    {
        std::string out;
        for (const FasterOf* f : All())
        {
            char line[240];
            if (f->Decided())
                std::snprintf(line, sizeof(line), "%s: %s (measured: %s %.3f ms, %s %.3f ms)\n", f->m_Name.c_str(), f->m_Names[f->m_UseFirst ? 0 : 1].c_str(), f->m_Names[0].c_str(),
                              f->m_Median[0], f->m_Names[1].c_str(), f->m_Median[1]);
            else
                std::snprintf(line, sizeof(line), "%s: %s (not measured)\n", f->m_Name.c_str(), f->m_Names[0].c_str());
            out += line;
        }
        return out;
    }
}
