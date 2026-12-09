#pragma once

#include "Core/Base/Base.h"
#include <glm/glm.hpp>

// miniaudio forward declarations
typedef struct ma_engine ma_engine;
typedef struct ma_context ma_context;
typedef struct ma_sound ma_sound;

namespace Conqueror
{
    // Audio Engine - a single instance with the singleton pattern
    class CQ_API AudioEngine
    {
    public:
        static void Init();
        static void Shutdown();
        
        static AudioEngine& Get() { return *s_Instance; }
        static bool IsInitialized() { return s_Instance && s_Instance->m_Engine; }
        
        // Engine control
        void SetMasterVolume(float volume);
        // Pause / resume all audio output (when the game is paused); the sources' positions are
        // kept
        void SetPaused(bool paused);
        bool IsPaused() const { return m_Paused; }
        float GetMasterVolume() const;
        
        // Listener position (for 3D audio)
        void SetListenerPosition(const glm::vec3& position);
        void SetListenerDirection(const glm::vec3& forward, const glm::vec3& up);
        void SetListenerVelocity(const glm::vec3& velocity);
        
        glm::vec3 GetListenerPosition() const { return m_ListenerPosition; }
        glm::vec3 GetListenerForward() const { return m_ListenerForward; }
        glm::vec3 GetListenerUp() const { return m_ListenerUp; }
        
        // Internal
        ma_engine* GetNativeEngine() { return m_Engine; }
        
        // Visualization
        void GetSpectrumData(float* buffer, uint32_t count, bool isPlaying = true, float volume = 1.0f);

        // Capture (Recorder, 249): a copy of the mixed audio going to the speakers (Unity Recorder "Capture Audio"). The audio
        // thread writes into a ring buffer, ReadCapture drains it on the main thread (interleaved float channels)
        bool BeginCapture(uint32_t& channels, uint32_t& sampleRate);
        size_t ReadCapture(float* out, size_t maxFrames);
        void EndCapture();
        
    private:
        AudioEngine();
        ~AudioEngine();
        
        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;
        
    private:
        static AudioEngine* s_Instance;
        
        ma_engine* m_Engine = nullptr;
        ma_context* m_Context = nullptr;   // CQ_AUDIO_NULL: a silent virtual device (so tests do not play sound through the speakers)
        void* m_CaptureRing = nullptr;     // ma_pcm_rb (only while capturing)
        bool m_Paused = false;
        
        glm::vec3 m_ListenerPosition = glm::vec3(0.0f);
        glm::vec3 m_ListenerForward = glm::vec3(0.0f, 0.0f, -1.0f);
        glm::vec3 m_ListenerUp = glm::vec3(0.0f, 1.0f, 0.0f);
        glm::vec3 m_ListenerVelocity = glm::vec3(0.0f);
    };
}