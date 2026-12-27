#include <cstdlib>
#include "Renderer/PassSplit.h"
#include "OpenGLShader.h"
#include "GLProfile.h"
#include "Core/Logging/Log.h"
#include "Core/ShaderSystem/CQShaderLoader.h"
#include "Renderer/RHI/RendererAPI.h"
#include "Renderer/SceneDepth.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <cctype>
#include <cstring>
#include <regex>
#include <sstream>
#include <glad/glad.h>

#include <glm/gtc/type_ptr.hpp>

namespace Conqueror
{
    namespace
    {
        std::vector<std::pair<std::string, std::string>> s_ShaderFailures;
    }

    // A stage that cannot be given to the driver in this GL profile: the reason, nullptr if it can
    static const char* UnsupportedInProfile(GLenum type, const std::string& source)
    {
        if (RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL)
            return nullptr;
        const auto& prof = GLProfile::Current();
        if (type == GL_COMPUTE_SHADER && (prof.ES ? (prof.Major == 3 && prof.Minor < 1) : (prof.Major * 10 + prof.Minor < 43)))
            return "compute shaders are not available in this OpenGL profile (they need OpenGL 4.3 or OpenGL ES 3.1)";
        if (!prof.MultisampleTextures && source.find("sampler2DMS") != std::string::npos)
            return "multisample textures (sampler2DMS) are not available in this OpenGL profile (OpenGL ES 3.0 / WebGL 2)";
        if (prof.ES)
        {
            const size_t v = source.find("#version");
            if (v != std::string::npos)
            {
                const size_t end = source.find('\n', v);
                const std::string line = source.substr(v, end == std::string::npos ? std::string::npos : end - v);
                if (line.find(" es") == std::string::npos && line.find("100") == std::string::npos)
                    return "desktop GLSL (#version without 'es') cannot be compiled on OpenGL ES";
            }
        }
        return nullptr;
    }

    void RecordShaderFailure(const std::string& name, const std::string& reason)
    {
        for (auto& f : s_ShaderFailures)
            if (f.first == name)
            {
                f.second = reason;
                return;
            }
        s_ShaderFailures.push_back({ name, reason });
    }

    const std::vector<std::pair<std::string, std::string>>& GetShaderFailures() { return s_ShaderFailures; }

    // The recompile / fallback path succeeded: the record is deleted
    static void ClearShaderFailure(const std::string& name)
    {
        s_ShaderFailures.erase(std::remove_if(s_ShaderFailures.begin(), s_ShaderFailures.end(), [&](const auto& f) { return f.first == name; }),
                               s_ShaderFailures.end());
    }

    static GLenum ShaderTypeFromString(const std::string& rawType)
    {
        std::string type = rawType;
        while (!type.empty() && (type.back() == ' ' || type.back() == '\t' || type.back() == '\r'))
            type.pop_back();
        if (type == "vertex")
            return GL_VERTEX_SHADER;
        if (type == "fragment" || type == "pixel")
            return GL_FRAGMENT_SHADER;
        if (type == "geometry")
            return GL_GEOMETRY_SHADER;
        if (type == "compute")
            return GL_COMPUTE_SHADER;
        if (type == "tess_control" || type == "hull")
            return GL_TESS_CONTROL_SHADER;
        if (type == "tess_evaluation" || type == "domain")
            return GL_TESS_EVALUATION_SHADER;
        return 0;
    }

    static const char* ShaderStageName(GLenum type)
    {
        switch (type)
        {
            case GL_VERTEX_SHADER: return "vertex";
            case GL_FRAGMENT_SHADER: return "fragment";
            case GL_GEOMETRY_SHADER: return "geometry";
            case GL_COMPUTE_SHADER: return "compute";
            case GL_TESS_CONTROL_SHADER: return "tess_control";
            case GL_TESS_EVALUATION_SHADER: return "tess_evaluation";
        }
        return "unknown";
    }

    static long long FileTime(const std::string& path)
    {
        std::error_code ec;
        auto t = std::filesystem::last_write_time(path, ec);
        if (ec)
            return 0;
        return (long long)t.time_since_epoch().count();
    }

    static std::string NameFromPath(const std::string& filepath)
    {
        auto lastSlash = filepath.find_last_of("/\\");
        lastSlash = lastSlash == std::string::npos ? 0 : lastSlash + 1;
        auto lastDot = filepath.rfind('.');
        auto count = (lastDot == std::string::npos || lastDot < lastSlash) ? filepath.size() - lastSlash : lastDot - lastSlash;
        return filepath.substr(lastSlash, count);
    }

    OpenGLShader::OpenGLShader(const std::string& filepath)
        : m_RendererID(0), m_Name(NameFromPath(filepath)), m_FilePath(filepath)
    {
        // CQ_SHADER_EAGER=1: compile at creation like before (to find every error at start)
        static const bool s_Eager = std::getenv("CQ_SHADER_EAGER") != nullptr;
        if (s_Eager)
            LoadFromFile(filepath);
        else
            m_Pending = true;
    }

    void OpenGLShader::EnsureLoaded() const
    {
        if (!m_Pending)
            return;
        m_Pending = false;
        const_cast<OpenGLShader*>(this)->LoadFromFile(m_FilePath);
    }

    bool OpenGLShader::LoadFromFile(const std::string& filepath)
    {
        CQShaderSource cqSource = CQShaderLoader::Load(filepath);

        if (cqSource.Source.empty())
        {
            m_LastError = "Empty or missing shader source";
            CQ_CORE_ERROR("OpenGLShader: Empty source, skipping compile for '{0}'", filepath);
            return false;
        }

        if (cqSource.Language != ShaderLanguage::GLSL)
        {
            m_LastError = "Only GLSL is supported by the OpenGL backend";
            CQ_CORE_ERROR("OpenGLShader: Only GLSL is supported. File '{0}' uses {1}", filepath, ShaderLanguageToString(cqSource.Language));
            return false;
        }

        m_Dependencies = cqSource.Dependencies;
        m_DependencyTimes.clear();
        for (const auto& dep : m_Dependencies)
            m_DependencyTimes.push_back(FileTime(dep));

        auto shaderSources = PreProcess(cqSource.Source);
        return Compile(shaderSources);
    }

    bool OpenGLShader::Reload()
    {
        if (m_FilePath.empty())
            return false;
        m_Pending = false;
        uint32_t oldProgram = m_RendererID;
        m_RendererID = 0;
        if (!LoadFromFile(m_FilePath))
        {
            // If the compile fails, continue with the old program (so the editor does not crash)
            if (m_RendererID == 0)
                m_RendererID = oldProgram;
            return false;
        }
        if (oldProgram && oldProgram != m_RendererID)
            glDeleteProgram(oldProgram);
        m_UniformPlaces.clear();
        m_UniformsKnown = 0;
        m_Held.clear();
        CQ_CORE_INFO("Shader reloaded: {0}", m_FilePath);
        return true;
    }

    bool OpenGLShader::IsSourceModified() const
    {
        if (m_Pending)
            return false;
        for (size_t i = 0; i < m_Dependencies.size() && i < m_DependencyTimes.size(); ++i)
            if (FileTime(m_Dependencies[i]) != m_DependencyTimes[i])
                return true;
        return false;
    }

    OpenGLShader::OpenGLShader(const std::string& name, const std::string& vertexSrc, const std::string& fragmentSrc)
        : m_Name(name)
    {
        std::unordered_map<GLenum, std::string> sources;
        sources[GL_VERTEX_SHADER] = vertexSrc;
        sources[GL_FRAGMENT_SHADER] = fragmentSrc;
        Compile(sources);
    }

    OpenGLShader::~OpenGLShader()
    {
        if (m_RendererID)
            glDeleteProgram(m_RendererID);
    }

    std::string OpenGLShader::ReadFile(const std::string& filepath)
    {
        std::string result;
        std::ifstream in(filepath, std::ios::in | std::ios::binary);
        if (in)
        {
            in.seekg(0, std::ios::end);
            auto size = in.tellg();
            if (size != std::streampos(-1))
            {
                result.resize((size_t)size);
                in.seekg(0, std::ios::beg);
                in.read(&result[0], size);
            }
            else
            {
                CQ_CORE_ERROR("Could not read from file '{0}'", filepath);
            }
        }
        else
        {
            CQ_CORE_ERROR("Could not open file '{0}'", filepath);
        }

        return result;
    }

    std::unordered_map<GLenum, std::string> OpenGLShader::PreProcess(const std::string& source)
    {
        std::unordered_map<GLenum, std::string> shaderSources;

        const char* typeToken = "#type";
        size_t typeTokenLength = strlen(typeToken);
        size_t pos = source.find(typeToken, 0);
        while (pos != std::string::npos)
        {
            size_t eol = source.find_first_of("\r\n", pos);
            if (eol == std::string::npos)
            {
                m_LastError = "Syntax error: '#type' without a stage body";
                CQ_CORE_ERROR("OpenGLShader '{0}': {1}", m_Name, m_LastError);
                break;
            }
            size_t begin = pos + typeTokenLength + 1;
            std::string type = source.substr(begin, eol - begin);
            GLenum glType = ShaderTypeFromString(type);

            size_t nextLinePos = source.find_first_not_of("\r\n", eol);
            if (nextLinePos == std::string::npos)
                break;
            pos = source.find(typeToken, nextLinePos);

            if (!glType)
            {
                m_LastError = "Unknown shader stage '" + type + "'";
                CQ_CORE_ERROR("OpenGLShader '{0}': {1}", m_Name, m_LastError);
                continue;
            }

            // Add how many lines were skipped so the line numbers match the file
            size_t lineOffset = (size_t)std::count(source.begin(), source.begin() + (std::ptrdiff_t)nextLinePos, '\n');
            std::string body = (pos == std::string::npos) ? source.substr(nextLinePos) : source.substr(nextLinePos, pos - nextLinePos);
            // "#version" must be the first line; #line is added right after it
            size_t versionEnd = body.find('\n');
            if (body.rfind("#version", 0) == 0 && versionEnd != std::string::npos)
                body.insert(versionEnd + 1, "#line " + std::to_string(lineOffset + 2) + "\n");
            shaderSources[glType] = body;
        }

        return shaderSources;
    }

    std::string OpenGLShader::GetStageCode(int stage, const std::string& view) const
    {
        EnsureLoaded();
        ShaderStage st = (ShaderStage)stage;
        if (view == "source")
        {
            auto it = m_ExpandedSources.find(st);
            return it != m_ExpandedSources.end() ? it->second : std::string();
        }
        if (view == "glsl")
        {
            auto it = m_CrossSources.find(st);
            return it != m_CrossSources.end() ? it->second : std::string("// SPIR-V pipeline was not used for this shader");
        }
        if (view == "spirv")
        {
            auto it = m_SPIRV.find(st);
            return it != m_SPIRV.end() ? ShaderCompiler::Disassemble(it->second) : std::string("// No SPIR-V for this stage");
        }
        // HLSL / MSL: recompile with the Vulkan rules (the global uniform block) and cross-compile
        if (m_ExpandedSources.empty())
            return "// No source";
        std::map<ShaderStage, std::vector<uint32_t>> vk;
        std::string err;
        if (!ShaderCompiler::CompileToSPIRV(m_ExpandedSources, m_Name, vk, err, true))
            return "// Vulkan SPIR-V compile failed:\n// " + err;
        auto it = vk.find(st);
        if (it == vk.end())
            return "// No such stage";
        std::string out;
        if (!ShaderCompiler::CrossCompile(it->second, view, out, err))
            return "// " + err;
        return out;
    }

    bool OpenGLShader::Compile(const std::unordered_map<GLenum, std::string>& givenSources)
    {
        // How the depth is written and read (Renderer/SceneDepth.h)
        std::unordered_map<GLenum, std::string> shaderSources;
        for (const auto& [stage, text] : givenSources)
            shaderSources[stage] = SceneDepth::Patch(stage, text);
        if (shaderSources.empty())
        {
            if (m_LastError.empty())
                m_LastError = "No shader stages to compile";
            CQ_CORE_ERROR("OpenGLShader '{0}': {1}", m_Name, m_LastError);
            m_RendererID = 0;
            return false;
        }

        // GLSL -> SPIR-V -> GLSL 450 (validation, reflection, cache). Plain GLSL if it fails.
        std::unordered_map<GLenum, std::string> finalSources = shaderSources;
        m_FromSPIRV = false;
        if (ShaderCompiler::GetSettings().Enabled)
        {
            std::map<ShaderStage, std::string> in, out;
            bool supported = true;
            for (auto& kv : shaderSources)
            {
                switch (kv.first)
                {
                    case GL_VERTEX_SHADER: in[ShaderStage::Vertex] = kv.second; break;
                    case GL_FRAGMENT_SHADER: in[ShaderStage::Fragment] = kv.second; break;
                    case GL_GEOMETRY_SHADER: in[ShaderStage::Geometry] = kv.second; break;
                    case GL_COMPUTE_SHADER: in[ShaderStage::Compute] = kv.second; break;
                    case GL_TESS_CONTROL_SHADER: in[ShaderStage::TessControl] = kv.second; break;
                    case GL_TESS_EVALUATION_SHADER: in[ShaderStage::TessEvaluation] = kv.second; break;
                    default: supported = false; break;
                }
            }
            std::string spirvErrors;
            m_ExpandedSources = in;
            m_CrossSources.clear();
            m_SPIRV.clear();
            if (supported && ShaderCompiler::CompileForOpenGL(in, m_Name, out, &m_Reflection, spirvErrors, &m_SPIRV))
            {
                m_CrossSources = out;
                finalSources.clear();
                for (auto& [stage, text] : out)
                {
                    GLenum t = stage == ShaderStage::Vertex ? GL_VERTEX_SHADER : stage == ShaderStage::Fragment ? GL_FRAGMENT_SHADER :
                               stage == ShaderStage::Geometry ? GL_GEOMETRY_SHADER : stage == ShaderStage::Compute ? GL_COMPUTE_SHADER :
                               stage == ShaderStage::TessControl ? GL_TESS_CONTROL_SHADER : GL_TESS_EVALUATION_SHADER;
                    finalSources[t] = text;
                }
                m_FromSPIRV = true;
            }
            else if (supported)
            {
                CQ_CORE_WARN("Shader '{0}': SPIR-V path failed, compiling GLSL directly:\n{1}", m_Name, spirvErrors);
            }
        }

        GLuint program = glCreateProgram();
        // Debug label (RenderDoc, the trace log of the GL translation layers)
        if (glad_glObjectLabel && program && !GLProfile::Current().ES)
            glObjectLabel(GL_PROGRAM, program, -1, m_Name.c_str());
        std::vector<GLuint> glShaderIDs;
        bool failed = false;
        bool profileGap = false;   // a stage the profile cannot run: no point retrying with the original GLSL
        m_LastError.clear();

        for (auto& kv : finalSources)
        {
            GLenum type = kv.first;
            const std::string& source = kv.second;

            // A stage the profile cannot run is never given to the driver: a real ES 3.0 / GL 3.3 / 4.1 card rejects a compute shader, and
            // desktop "#version 450" source cannot be compiled in ES (Mesa crashed compiling these in an ES context: the --gl=es3.0 test)
            if (const char* why = UnsupportedInProfile(type, source))
            {
                m_LastError += std::string("[") + ShaderStageName(type) + "] " + why + "\n";
                CQ_CORE_WARN("Shader '{0}' ({1}): {2}", m_Name, ShaderStageName(type), why);
                RecordShaderFailure(m_Name, std::string(ShaderStageName(type)) + ": " + why);
                failed = true;
                profileGap = true;
                continue;
            }

            GLuint shader = glCreateShader(type);
            const GLchar* sourceCStr = source.c_str();
            glShaderSource(shader, 1, &sourceCStr, 0);
            glCompileShader(shader);

            GLint isCompiled = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &isCompiled);
            if (isCompiled == GL_FALSE)
            {
                GLint maxLength = 0;
                glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &maxLength);
                std::vector<GLchar> infoLog((size_t)std::max(maxLength, 1));
                glGetShaderInfoLog(shader, maxLength, &maxLength, infoLog.data());
                glDeleteShader(shader);

                m_LastError += std::string("[") + ShaderStageName(type) + "] " + infoLog.data() + "\n";
                CQ_CORE_ERROR("Shader '{0}' ({1}) compile error:\n{2}", m_Name, ShaderStageName(type), infoLog.data());
                RecordShaderFailure(m_Name, std::string(ShaderStageName(type)) + ": " + infoLog.data());
                failed = true;
                continue;
            }

            glAttachShader(program, shader);
            glShaderIDs.push_back(shader);
        }

        auto retryWithoutSPIRV = [&]() {
            CQ_CORE_WARN("Shader '{0}': cross-compiled GLSL rejected by the driver, retrying original GLSL: {1}", m_Name, m_LastError);
            auto& settings = ShaderCompiler::GetSettings();
            bool prev = settings.Enabled;
            settings.Enabled = false;
            bool ok = Compile(shaderSources);
            settings.Enabled = prev;
            return ok;
        };

        if (failed)
        {
            for (GLuint id : glShaderIDs)
                glDeleteShader(id);
            glDeleteProgram(program);
            m_RendererID = 0;
            if (m_FromSPIRV && !profileGap)
                return retryWithoutSPIRV();
            return false;
        }

        glLinkProgram(program);

        GLint isLinked = 0;
        glGetProgramiv(program, GL_LINK_STATUS, (int*)&isLinked);
        if (isLinked == GL_FALSE)
        {
            GLint maxLength = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &maxLength);
            std::vector<GLchar> infoLog((size_t)std::max(maxLength, 1));
            glGetProgramInfoLog(program, maxLength, &maxLength, infoLog.data());
            glDeleteProgram(program);
            for (GLuint id : glShaderIDs)
                glDeleteShader(id);

            m_LastError = std::string("[link] ") + infoLog.data();
            m_RendererID = 0;
            if (m_FromSPIRV)
                return retryWithoutSPIRV();
            CQ_CORE_ERROR("Shader '{0}' link error:\n{1}", m_Name, infoLog.data());
            RecordShaderFailure(m_Name, infoLog.data());
            return false;
        }

        for (GLuint id : glShaderIDs)
        {
            glDetachShader(program, id);
            glDeleteShader(id);
        }

        ApplyLinkDirectives(program, finalSources);
        ClearShaderFailure(m_Name);
        m_RendererID = program;
        m_UniformPlaces.clear();
        m_UniformsKnown = 0;
        m_Held.clear();
        PassSplit::Unsettle();
        return true;
    }

    // Directives left by the cross-compiler (the OpenGL 3.3, 4.1 and ES targets that cannot write
    // layout(binding) / uniform initial values): "// CQ_UBO_BINDING Block N", "// CQ_UNIFORM_DEFAULT
    // type name value"
    void OpenGLShader::ApplyLinkDirectives(unsigned int program, const std::unordered_map<GLenum, std::string>& sources)
    {
        GLint previous = 0;
        bool used = false;
        for (const auto& [stage, text] : sources)
        {
            size_t pos = 0;
            while ((pos = text.find("// CQ_", pos)) != std::string::npos)
            {
                const size_t end = text.find('\n', pos);
                std::istringstream line(text.substr(pos + 3, (end == std::string::npos ? text.size() : end) - pos - 3));
                pos = end == std::string::npos ? text.size() : end;
                std::string kind;
                line >> kind;
                if (kind == "CQ_UBO_BINDING")
                {
                    std::string block;
                    GLuint binding = 0;
                    line >> block >> binding;
                    const GLuint index = glGetUniformBlockIndex(program, block.c_str());
                    if (index != GL_INVALID_INDEX)
                        glUniformBlockBinding(program, index, binding);
                }
                else if (kind == "CQ_UNIFORM_DEFAULT")
                {
                    std::string type, name, value;
                    line >> type >> name;
                    std::getline(line, value);
                    const GLint location = glGetUniformLocation(program, name.c_str());
                    if (location < 0)
                        continue;
                    if (!used)
                    {
                        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
                        glUseProgram(program);
                        used = true;
                    }
                    // The component count from the type (vec3 -> 3); the numbers after the constructor name (vec3(1.0)
                    // -> a single value spreads)
                    int components = 1;
                    if (type.size() > 3 && std::isdigit((unsigned char)type.back()) && type.find("vec") != std::string::npos)
                        components = type.back() - '0';
                    std::string args = value;
                    if (size_t paren = args.find('('); paren != std::string::npos)
                        args = args.substr(paren + 1);
                    std::vector<float> numbers;
                    static const std::regex numberRe(R"([-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?)");
                    for (auto it = std::sregex_iterator(args.begin(), args.end(), numberRe); it != std::sregex_iterator(); ++it)
                        numbers.push_back(std::stof(it->str()));
                    if (value.find("true") != std::string::npos) numbers.assign(1, 1.0f);
                    if (value.find("false") != std::string::npos) numbers.assign(1, 0.0f);
                    if (numbers.empty())
                        continue;
                    while ((int)numbers.size() < components)
                        numbers.push_back(numbers.back());
                    numbers.resize((size_t)components);
                    const bool isInt = type == "int" || type == "bool" || type == "uint" || type.rfind("ivec", 0) == 0 || type.rfind("bvec", 0) == 0;
                    switch (numbers.size())
                    {
                        case 1: if (isInt) glUniform1i(location, (GLint)numbers[0]); else glUniform1f(location, numbers[0]); break;
                        case 2: if (isInt) glUniform2i(location, (GLint)numbers[0], (GLint)numbers[1]); else glUniform2f(location, numbers[0], numbers[1]); break;
                        case 3: if (isInt) glUniform3i(location, (GLint)numbers[0], (GLint)numbers[1], (GLint)numbers[2]); else glUniform3f(location, numbers[0], numbers[1], numbers[2]); break;
                        default: if (isInt) glUniform4i(location, (GLint)numbers[0], (GLint)numbers[1], (GLint)numbers[2], (GLint)numbers[3]); else glUniform4f(location, numbers[0], numbers[1], numbers[2], numbers[3]); break;
                    }
                }
            }
        }
        if (used)
            glUseProgram((GLuint)previous);
    }

    namespace
    {
        constexpr uint32_t kUnknownProgram = 0xFFFFFFFFu;
        uint32_t s_CurrentProgram = kUnknownProgram;
        PFNGLUSEPROGRAMPROC s_UseProgram = nullptr;
        // Every glUseProgram of the engine comes through here, whoever calls it: a value is only taken as held by the program that is really current
        void APIENTRY UseProgramSeen(GLuint program)
        {
            s_CurrentProgram = program;
            s_UseProgram(program);
        }
        int s_ValueMode = 1;
        uint32_t s_ValuesSince = 1;   // raised: no program's remembered values count any more
        uint64_t s_LeftOut = 0, s_Wrong = 0;
    }

    void OpenGLShader::SetValueMode(int mode)
    {
        s_ValueMode = std::clamp(mode, 0, 2);
        ++s_ValuesSince;
        s_LeftOut = s_Wrong = 0;
    }
    int OpenGLShader::GetValueMode() { return s_ValueMode; }
    void OpenGLShader::GetValueChecks(uint64_t& leftOut, uint64_t& wrong) { leftOut = s_LeftOut; wrong = s_Wrong; }
    void OpenGLShader::ForgetCurrentProgram() { s_CurrentProgram = kUnknownProgram; }

    bool OpenGLShader::Holds(int location, ValueKind kind, const void* value, size_t bytes) const
    {
        constexpr int kMostLocations = 4096;
        if (!s_ValueMode || location >= kMostLocations)
            return false;
        if (s_CurrentProgram != m_RendererID)   // the value goes to another program, or to one that is not known: whose value that was is not known either
        {
            ++s_ValuesSince;
            return false;
        }
        if (m_HeldSince != s_ValuesSince)
        {
            m_Held.clear();
            m_HeldSince = s_ValuesSince;
        }
        if ((size_t)location >= m_Held.size())
            m_Held.resize((size_t)location + 32);
        HeldValue& held = m_Held[(size_t)location];
        if (held.Kind != kind || std::memcmp(held.Bits, value, bytes) != 0)
        {
            held.Kind = kind;
            std::memcpy(held.Bits, value, bytes);
            return false;
        }
        if (s_ValueMode == 2)
        {
            uint32_t there[4] = {};
            if (kind == ValueKind::Int)
                glGetUniformiv(m_RendererID, location, (GLint*)there);
            else
                glGetUniformfv(m_RendererID, location, (GLfloat*)there);
            ++s_LeftOut;
            if (std::memcmp(there, value, bytes) != 0)
            {
                ++s_Wrong;
                CQ_CORE_ERROR("OpenGLShader: '{0}' does not hold the value remembered for location {1}", m_Name, location);
            }
        }
        return true;
    }

    void OpenGLShader::Forget(int location, uint32_t count) const
    {
        if (s_CurrentProgram != m_RendererID)
            ++s_ValuesSince;
        else if (m_HeldSince == s_ValuesSince)
            for (size_t i = (size_t)location; i < std::min((size_t)location + count, m_Held.size()); ++i)
                m_Held[i].Kind = ValueKind::Unknown;
    }

    void OpenGLShader::Bind() const
    {
        EnsureLoaded();
        if (glad_glUseProgram != &UseProgramSeen)   // (the functions are loaded once, before the first program)
        {
            s_UseProgram = glad_glUseProgram;
            glad_glUseProgram = &UseProgramSeen;
        }
        // A shader that failed to link: if the previous program stayed bound, the next draws were done with it and
        // painted the screen (on WebGPU the 2D batch draw whitened the whole image with the Sharpen program); with
        // program 0 the draw is skipped
        glUseProgram(m_RendererID);
    }

    void OpenGLShader::Unbind() const
    {
        glUseProgram(0);
    }

    void OpenGLShader::SetInt(UniformName name, int value)
    {
        UploadUniformInt(name, value);
    }

    void OpenGLShader::SetIntArray(UniformName name, int* values, uint32_t count)
    {
        UploadUniformIntArray(name, values, count);
    }

    void OpenGLShader::SetFloat(UniformName name, float value)
    {
        UploadUniformFloat(name, value);
    }

    void OpenGLShader::SetFloat2(UniformName name, const glm::vec2& value)
    {
        UploadUniformFloat2(name, value);
    }

    void OpenGLShader::SetFloat3(UniformName name, const glm::vec3& value)
    {
        UploadUniformFloat3(name, value);
    }

    void OpenGLShader::SetFloat4(UniformName name, const glm::vec4& value)
    {
        UploadUniformFloat4(name, value);
    }

    void OpenGLShader::SetFloatArray(UniformName name, const float* values, uint32_t count)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && values && count)
        {
            Forget(location, count);
            glUniform1fv(location, (GLsizei)count, values);
        }
    }

    void OpenGLShader::SetFloat2Array(UniformName name, const glm::vec2* values, uint32_t count)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && values && count)
        {
            Forget(location, count);
            glUniform2fv(location, (GLsizei)count, glm::value_ptr(values[0]));
        }
    }

    void OpenGLShader::SetFloat3Array(UniformName name, const glm::vec3* values, uint32_t count)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && values && count)
        {
            Forget(location, count);
            glUniform3fv(location, (GLsizei)count, glm::value_ptr(values[0]));
        }
    }

    void OpenGLShader::SetFloat4Array(UniformName name, const glm::vec4* values, uint32_t count)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && values && count)
        {
            Forget(location, count);
            glUniform4fv(location, (GLsizei)count, glm::value_ptr(values[0]));
        }
    }

    void OpenGLShader::SetMat4(UniformName name, const glm::mat4& value)
    {
        UploadUniformMat4(name, value);
    }

    void OpenGLShader::SetMat4Array(UniformName name, const glm::mat4* matrices, uint32_t count)
    {
        if (!matrices || count == 0)
            return;
        GLint location = GetLocationCached(name);
        if (location >= 0)
            Forget(location, count);
        if (location >= 0)
            glUniformMatrix4fv(location, static_cast<GLsizei>(count), GL_FALSE, glm::value_ptr(matrices[0]));
    }

    void OpenGLShader::UploadUniformInt(UniformName name, int value)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && !Holds(location, ValueKind::Int, &value, sizeof(value)))
            glUniform1i(location, value);
    }

    void OpenGLShader::UploadUniformIntArray(UniformName name, int* values, uint32_t count)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0)
        {
            Forget(location, count);
            glUniform1iv(location, count, values);
        }
    }

    void OpenGLShader::UploadUniformFloat(UniformName name, float value)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && !Holds(location, ValueKind::Float, &value, sizeof(value)))
            glUniform1f(location, value);
    }

    void OpenGLShader::UploadUniformFloat2(UniformName name, const glm::vec2& value)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && !Holds(location, ValueKind::Float2, &value, sizeof(value)))
            glUniform2f(location, value.x, value.y);
    }

    void OpenGLShader::UploadUniformFloat3(UniformName name, const glm::vec3& value)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && !Holds(location, ValueKind::Float3, &value, sizeof(value)))
            glUniform3f(location, value.x, value.y, value.z);
    }

    void OpenGLShader::UploadUniformFloat4(UniformName name, const glm::vec4& value)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0 && !Holds(location, ValueKind::Float4, &value, sizeof(value)))
            glUniform4f(location, value.x, value.y, value.z, value.w);
    }

    void OpenGLShader::UploadUniformMat3(UniformName name, const glm::mat3& matrix)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0)
        {
            Forget(location, 1);
            glUniformMatrix3fv(location, 1, GL_FALSE, glm::value_ptr(matrix));
        }
    }

    void OpenGLShader::UploadUniformMat4(UniformName name, const glm::mat4& matrix)
    {
        GLint location = GetLocationCached(name);
        if (location >= 0)
        {
            Forget(location, 1);
            glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(matrix));
        }
    }

    int OpenGLShader::GetLocationCached(const UniformName& name) const
    {
        EnsureLoaded();
        const uint64_t hash = name.GetHash();
        for (size_t mask = m_UniformPlaces.size() - 1, at = hash & mask; !m_UniformPlaces.empty(); at = (at + 1) & mask)
        {
            if (m_UniformPlaces[at].Hash == hash)
                return m_UniformPlaces[at].Location;
            if (!m_UniformPlaces[at].Hash)
                break;
        }
        // Never call GL with an invalid program (silently ignore uncompiled shaders)
        const int location = m_RendererID ? glGetUniformLocation(m_RendererID, name.GetString().c_str()) : -1;
        const auto put = [&](const UniformPlace& place)
        {
            const size_t mask = m_UniformPlaces.size() - 1;
            size_t at = place.Hash & mask;
            while (m_UniformPlaces[at].Hash)
                at = (at + 1) & mask;
            m_UniformPlaces[at] = place;
        };
        if (++m_UniformsKnown * 2 > m_UniformPlaces.size())
        {
            std::vector<UniformPlace> before(m_UniformPlaces.empty() ? 64 : m_UniformPlaces.size() * 2);
            before.swap(m_UniformPlaces);
            for (const UniformPlace& place : before)
                if (place.Hash)
                    put(place);
        }
        put({ hash, location });
        return location;
    }
}
