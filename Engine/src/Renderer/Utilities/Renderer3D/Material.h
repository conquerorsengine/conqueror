#pragma once

#include "Core/Base/Base.h"
#include "Renderer/RHI/Texture.h"
#include "Renderer/RHI/Shader.h"

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror
{
    // ── Shader Graph data structures ──────────────────────────────────────
    enum class ShaderGraphNodeType
    {
        MasterOutput = 0,
        
        // Data Types
        Color,
        Float,
        Vec2,
        Vec3,
        TextureSample,
        TextureObject,
        
        // Math - Basic
        Add,
        Subtract,
        Multiply,
        Divide,
        Power,
        Sqrt,
        
        // Math - Advanced
        Abs,
        Sign,
        Ceil,
        Floor,
        Round,
        Mod,
        Min,
        Max,
        Clamp,
        Saturate,
        Mix,
        Step,
        Smoothstep,
        OneMinus,
        Fract,
        Reciprocal,
        Square,
        Log,
        Exp,
        ArcTan2,
        
        // Trig
        Sin,
        Cos,
        Tan,
        Asin,
        Acos,
        Atan,
        
        // Logic
        If,
        
        // Vectors
        Dot,
        Cross,
        Normalize,
        Length,
        Distance,
        Reflect,
        Refract,
        Append,
        ComponentMask,
        
        // Coordinates
        UV,
        WorldPosition,
        ViewDirection,
        NormalVector,
        TextureCoordinate,
        LightVector,
        
        // Special
        Time,
        Fresnel,
        NormalMap,
        Panner,
        Noise,
        VertexColor,
        Desaturation,
        DepthFade,
        SphereMask,
        BoxMask,
        CameraDepthFade,
        ObjectPosition,
        ObjectBounds,
        CustomExpression,

        // Nodes that use assets (Unreal Material Function / Material Parameter Collection, texture types)
        MaterialFunctionCall,      // TexturePath: .cqmatfunc
        FunctionInput,             // IntValue: the input index, CustomCode: the name
        FunctionOutput,            // IntValue: the output index, CustomCode: the name
        CollectionParameter,       // TexturePath: .cqmpc, CustomCode: the parameter name
        TextureArraySample,        // TexturePath: .cqtexarray
        VolumeTextureSample,       // TexturePath: .cqvoltex
        CubeTargetSample           // TexturePath: .cqcubert
    };

    struct ShaderGraphNode
    {
        int ID{};
        ShaderGraphNodeType Type{};
        glm::vec2 EditorPosition{};

        glm::vec4 ColorValue   = glm::vec4(1.0f);
        float     FloatValue   = 0.0f;
        glm::vec2 Vec2Value    = glm::vec2(0.0f);
        glm::vec3 Vec3Value    = glm::vec3(0.0f);
        int       IntValue     = 0;
        std::string TexturePath;
        std::string CustomCode;
        std::shared_ptr<Texture2D> TextureRef;

        ShaderGraphNode() = default;
        ShaderGraphNode(int id, ShaderGraphNodeType type, const glm::vec2& pos = {0.0f, 0.0f})
            : ID(id), Type(type), EditorPosition(pos) {}
    };

    struct ShaderGraphLink
    {
        int ID;
        int FromNodeID;
        int FromPinIndex;   // Which output pin
        int ToNodeID;
        int ToPinIndex;     // Which input pin

        ShaderGraphLink() = default;
        ShaderGraphLink(int id, int fromNode, int fromPin, int toNode, int toPin)
            : ID(id), FromNodeID(fromNode), FromPinIndex(fromPin),
              ToNodeID(toNode), ToPinIndex(toPin) {}
    };

    // ── Material class ────────────────────────────────────────────────
    class CQ_API Material
    {
    public:
        Material();
        ~Material() = default;

        // The material's name
        std::string Name = "Default-Material";
        // Material variant (Unity Material Variant / Unreal Material Instance): the parent material's .cqmat path;
        // the file keeps only the fields that differ from the parent, and the variant updates when the parent
        // changes
        std::string ParentPath;

        // Shader reference (the default PBR shader is used if nullptr)
        std::shared_ptr<Shader> MaterialShader;
        // A code shader (.cqsh, Unity: the material's Shader choice): if set (while there is no graph) this file is
        // compiled and used
        std::string ShaderPath;
        // The Material Layer stack (.cqmatlayer, .cqmatblend): (layer, blend) rows, the first row's blend is ignored
        std::vector<std::pair<std::string, std::string>> Layers;
        // Compile ShaderPath (untouched if missing / if there is a graph); false on failure (the
        // default PBR stays)
        bool LoadShaderFile();

        // PBR Parameters
        glm::vec3 Albedo = glm::vec3(1.0f);
        float Metallic  = 0.0f;
        float Roughness = 0.5f;
        float AO        = 1.0f;

        // Emission
        glm::vec3 EmissionColor    = glm::vec3(0.0f);
        float     EmissionStrength = 0.0f;

        // Tiling & Offset
        glm::vec2 Tiling = glm::vec2(1.0f);
        glm::vec2 Offset = glm::vec2(0.0f);
        bool WorldAligned = false;          // a three-axis projection UV from the world position (Tiling = repeats per metre)
        bool AlignToObject = false;         // the projection in object space (keeps the scale): the texture moves with the object

        // Shading model (Unreal Shading Model; MetaHuman skin / hair / cloth)
        // Unlit: no lighting, colour = base colour + emission (screens, LED walls, sky cards)
        enum class ShadingModel { DefaultLit = 0, Subsurface, Hair, Cloth, Unlit };
        ShadingModel Shading = ShadingModel::DefaultLit;
        glm::vec3 SubsurfaceColor = glm::vec3(0.85f, 0.32f, 0.22f);   // skin scattering / hair secondary highlight / cloth sheen
        float SubsurfaceAmount = 0.5f;

        // Render state
        enum class RenderMode { Opaque = 0, Cutout, Transparent };
        enum class CullMode   { Back = 0, Front, Off };
        RenderMode Rendering = RenderMode::Opaque;
        CullMode   Culling   = CullMode::Back;
        float AlphaClip = 0.5f;
        float Opacity = 1.0f;               // multiplied by the albedo alpha (Transparent)

        // the glTF metallic/roughness texture in a single texture: metallic in B, roughness in G; the
        // texture value is multiplied by the factor
        int MetallicChannel = 0;
        int RoughnessChannel = 0;
        bool MapsScaleFactors = false;

        // Texture maps
        std::shared_ptr<Texture2D> AlbedoMap;
        std::shared_ptr<Texture2D> NormalMap;
        std::shared_ptr<Texture2D> MetallicMap;
        std::shared_ptr<Texture2D> RoughnessMap;
        std::shared_ptr<Texture2D> AOMap;
        std::shared_ptr<Texture2D> EmissionMap;

        // General uniform overrides
        std::unordered_map<std::string, float>     FloatProperties;
        std::unordered_map<std::string, int>       IntProperties;
        std::unordered_map<std::string, glm::vec3> Vec3Properties;
        std::unordered_map<std::string, glm::vec4> Vec4Properties;

        // ── Shader Graph (editor data) ───────────────────────────────
        std::vector<ShaderGraphNode> GraphNodes;
        std::vector<ShaderGraphLink> GraphLinks;
        int  NextGraphNodeID  = 1;
        int  NextGraphLinkID  = 1;
        bool GraphInitialized = false;

        // ── Functions ───────────────────────────────────────────────
        // Sends all parameters to the given shader
        void Bind(const std::shared_ptr<Shader>& shader) const;

        // Binds using the MaterialShader
        void BindSelf() const;

        // Sends the graph node uniforms to the shader
        void BindGraphUniforms(std::shared_ptr<Shader> shader) const;
        // Expands the Material Function calls (compiling and binding use these nodes)
        void ExpandFunctions(std::vector<ShaderGraphNode>& nodes, std::vector<ShaderGraphLink>& links, int depth = 0) const;
        // Material Layers: builds a Shader Graph from the layer stack (if any)
        void BuildLayerGraph();

        // Updates the PBR parameters by the graph connections
        void ApplyGraphToProperties();

        // Compiles the graph into GLSL dynamically and creates the MaterialShader
        void CompileShaderGraph();

        // The last compiled shader source code (for display in the editor)
        std::string LastCompiledVertexSrc;
        std::string LastCompiledFragmentSrc;

        // Factory
        static std::shared_ptr<Material> CreateDefault();

    private:
        void CreateDefaultTextures();

    private:
        std::shared_ptr<Texture2D> m_WhiteTexture;
        std::shared_ptr<Texture2D> m_DefaultNormalMap;
        std::shared_ptr<Texture2D> m_BlackTexture;
    };
}
