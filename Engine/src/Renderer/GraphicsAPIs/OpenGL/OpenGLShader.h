#pragma once

#include "Renderer/RHI/Shader.h"
#include "Renderer/ShaderCompiler/ShaderCompiler.h"
#include <glm/glm.hpp>
#include <string>
#include <utility>
#include <vector>

// TODO: REMOVE!
typedef unsigned int GLenum;

namespace Conqueror
{
    // Shaders that failed to compile / link (name, reason): automation "gpu expect_shaders_ok" checks these
    void RecordShaderFailure(const std::string& name, const std::string& reason);
    CQ_API const std::vector<std::pair<std::string, std::string>>& GetShaderFailures();

    class OpenGLShader : public Shader
    {
    public:
        OpenGLShader(const std::string& filepath);
        OpenGLShader(const std::string& name, const std::string& vertexSrc, const std::string& fragmentSrc);
        virtual ~OpenGLShader();

        // r.UniformCache: 0 every value is sent, 1 (default) a value the program already holds is not, 2 the same and each one left out is compared with the
        // driver's (slow; for tests): the numbers left out and wrong
        static void SetValueMode(int mode);
        static int GetValueMode();
        static void GetValueChecks(uint64_t& leftOut, uint64_t& wrong);
        // Another context was made current: which program is current there is not known
        static void ForgetCurrentProgram();

        void Bind() const override;
        void Unbind() const override;

        void SetInt(UniformName name, int value) override;
        void SetIntArray(UniformName name, int* values, uint32_t count) override;
        void SetFloat(UniformName name, float value) override;
        void SetFloat2(UniformName name, const glm::vec2& value) override;
        void SetFloat3(UniformName name, const glm::vec3& value) override;
        void SetFloat4(UniformName name, const glm::vec4& value) override;
        void SetMat4(UniformName name, const glm::mat4& value) override;
        void SetMat4Array(UniformName name, const glm::mat4* matrices, uint32_t count) override;

        void SetFloatArray(UniformName name, const float* values, uint32_t count) override;
        void SetFloat2Array(UniformName name, const glm::vec2* values, uint32_t count) override;
        void SetFloat3Array(UniformName name, const glm::vec3* values, uint32_t count) override;
        void SetFloat4Array(UniformName name, const glm::vec4* values, uint32_t count) override;

        const std::string& GetName() const override { return m_Name; }
        bool IsValid() const override { EnsureLoaded(); return m_RendererID != 0; }
        bool Reload() override;
        const std::string& GetFilePath() const override { return m_FilePath; }
        const std::string& GetLastError() const override { EnsureLoaded(); return m_LastError; }
        uint32_t GetRendererID() const override { EnsureLoaded(); return m_RendererID; }
        bool IsSourceModified() const override;
        const ShaderReflection* GetReflection() const override { EnsureLoaded(); return m_FromSPIRV ? &m_Reflection : nullptr; }
        bool IsCompiledFromSPIRV() const override { EnsureLoaded(); return m_FromSPIRV; }
        std::string GetStageCode(int stage, const std::string& view) const override;

        void UploadUniformInt(UniformName name, int value);
        void UploadUniformIntArray(UniformName name, int* values, uint32_t count);

        void UploadUniformFloat(UniformName name, float value);
        void UploadUniformFloat2(UniformName name, const glm::vec2& value);
        void UploadUniformFloat3(UniformName name, const glm::vec3& value);
        void UploadUniformFloat4(UniformName name, const glm::vec4& value);

        void UploadUniformMat3(UniformName name, const glm::mat3& matrix);
        void UploadUniformMat4(UniformName name, const glm::mat4& matrix);

    private:
        // A shader made from a file is compiled when it is first USED (Bind, a uniform, IsValid ...), not when it is created: the Launcher / editor create ~70
        // post-process shaders at start and need a handful of them (0.59.0: 77 seconds in a white window on a laptop, every shader was compiled at start)
        void EnsureLoaded() const;
        mutable bool m_Pending = false;
        std::string ReadFile(const std::string& filepath);
        std::unordered_map<GLenum, std::string> PreProcess(const std::string& source);
        bool Compile(const std::unordered_map<GLenum, std::string>& shaderSources);
        static void ApplyLinkDirectives(unsigned int program, const std::unordered_map<GLenum, std::string>& sources);
        bool LoadFromFile(const std::string& filepath);
        int GetLocationCached(const UniformName& name) const;

    private:
        uint32_t m_RendererID = 0;
        std::string m_Name;
        std::string m_FilePath;
        std::string m_LastError;
        std::vector<std::string> m_Dependencies;
        std::vector<long long> m_DependencyTimes;
        // Where the uniforms are, by the hash of their name: a table of 2^n places, at most half of them taken
        struct UniformPlace { uint64_t Hash = 0; int Location = -1; };
        mutable std::vector<UniformPlace> m_UniformPlaces;
        mutable size_t m_UniformsKnown = 0;
        // The values the program holds, by location: a value it already has is not sent again (a material has about 45, most of them the same in the next one; the
        // driver compares each with what it has, a tenth of the main thread's time in a scene of many objects)
        enum class ValueKind : uint32_t { Unknown, Int, Float, Float2, Float3, Float4 };
        struct HeldValue { uint32_t Bits[4]; ValueKind Kind = ValueKind::Unknown; };
        mutable std::vector<HeldValue> m_Held;
        mutable uint32_t m_HeldSince = 0;
        bool Holds(int location, ValueKind kind, const void* value, size_t bytes) const;   // false: to be sent, and remembered
        void Forget(int location, uint32_t count) const;                                   // the values there are written in another way
        ShaderReflection m_Reflection;
        std::map<ShaderStage, std::string> m_ExpandedSources;
        std::map<ShaderStage, std::string> m_CrossSources;
        std::map<ShaderStage, std::vector<uint32_t>> m_SPIRV;
        bool m_FromSPIRV = false;
    };
}
