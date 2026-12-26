#ifdef CQ_METAL_ENABLED

#include "MtlGL.h"
#include "Renderer/GraphicsAPIs/GLEmu/GLEmuCommon.h"
#include "Core/Logging/Log.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <vector>

// 316: Metal ray tracing (MTLAccelerationStructure + MSL raytracing::intersection_query). The counterpart of VkGLRayQuery /
// D12GLRayQuery: the engine's ray tracer (RayTracingScene) builds the BLASes once per mesh and the TLAS when the instances change; the
// build commands are encoded in order with an acceleration structure encoder in the layer's frame command buffer (Metal's resource
// tracking keeps the read / write order). Compute shaders trace "u_TLAS" with GL_EXT_ray_query; the translation layer turns it into MSL
// 2.4 intersection_query (SPIRV-Cross), the TLAS is bound to a buffer index at dispatch, and the instanced BLASes are declared to the
// encoder with useResource. The custom index (rayQueryGetIntersectionInstanceCustomIndexEXT) is get_*_user_instance_id in MSL: an
// instance descriptor with a user ID
namespace Conqueror::MtlGL
{
    using MTL::Core;

    namespace
    {
        class API_AVAILABLE(macos(12.0), ios(15.0), tvos(16.0)) RayQuery final : public GLEmu::RayQueryBackend
        {
        public:
            const char* Name() const override { return "Metal ray tracing (intersection queries)"; }

            uint32_t CreateBLAS(const float* positions, uint32_t triCount) override
            {
                if (!positions || triCount == 0)
                    return 0;
                id<MTLDevice> dev = Core::Get().Device();
                id<MTLBuffer> vertices = [dev newBufferWithBytes:positions length:(NSUInteger)triCount * 9 * sizeof(float) options:MTLResourceStorageModeShared];
                if (!vertices)
                    return 0;
                MTLAccelerationStructureTriangleGeometryDescriptor* geom = [MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
                geom.vertexBuffer = vertices;
                geom.vertexBufferOffset = 0;
                geom.vertexStride = 3 * sizeof(float);
                geom.triangleCount = triCount;
                geom.opaque = YES;   // a non-opaque instance with MTLAccelerationStructureInstanceOptionNonOpaque (Cutout / transparent)
                MTLPrimitiveAccelerationStructureDescriptor* desc = [MTLPrimitiveAccelerationStructureDescriptor descriptor];
                desc.geometryDescriptors = @[ geom ];
                desc.usage = MTLAccelerationStructureUsageNone;
                id<MTLAccelerationStructure> as = Build(desc);
                if (!as)
                    return 0;
                const uint32_t id = m_NextId++;
                m_Blas[id] = as;
                return id;
            }

            void DestroyBLAS(uint32_t id) override
            {
                // The command buffer holds the structure it uses (retainedReferences): only the layer's reference is
                // released here
                m_Blas.erase(id);
            }

            bool BuildTLAS(const GLEmu::RayQueryInstance* instances, uint32_t count) override
            {
                std::vector<MTLAccelerationStructureUserIDInstanceDescriptor> descs;
                descs.reserve(count);
                NSMutableArray<id<MTLAccelerationStructure>>* used = [NSMutableArray array];
                std::unordered_map<uint32_t, uint32_t> slotOf;   // BLAS ID -> instancedAccelerationStructures index
                for (uint32_t i = 0; i < count; ++i)
                {
                    const GLEmu::RayQueryInstance& in = instances[i];
                    auto it = m_Blas.find(in.Blas);
                    if (it == m_Blas.end())
                        continue;
                    auto slot = slotOf.find(in.Blas);
                    if (slot == slotOf.end())
                    {
                        slot = slotOf.emplace(in.Blas, (uint32_t)used.count).first;
                        [used addObject:it->second];
                    }
                    MTLAccelerationStructureUserIDInstanceDescriptor d{};
                    // The transform is a row-major 3 x 4, MTLPackedFloat4x3 four columns (each x,
                    // y, z)
                    for (int col = 0; col < 4; ++col)
                        for (int row = 0; row < 3; ++row)
                            d.transformationMatrix.columns[col].elements[row] = in.Transform[row * 4 + col];
                    d.options = MTLAccelerationStructureInstanceOptionDisableTriangleCulling |
                                (in.Opaque ? MTLAccelerationStructureInstanceOptionOpaque : MTLAccelerationStructureInstanceOptionNonOpaque);
                    d.mask = 0xFF;
                    d.intersectionFunctionTableOffset = 0;
                    d.accelerationStructureIndex = slot->second;
                    d.userID = in.CustomIndex & 0xFFFFFFu;
                    descs.push_back(d);
                }
                id<MTLDevice> dev = Core::Get().Device();
                const NSUInteger bytes = (NSUInteger)std::max<size_t>(descs.size(), 1) * sizeof(MTLAccelerationStructureUserIDInstanceDescriptor);
                id<MTLBuffer> instanceBuffer = descs.empty() ? [dev newBufferWithLength:bytes options:MTLResourceStorageModeShared]
                                                             : [dev newBufferWithBytes:descs.data() length:bytes options:MTLResourceStorageModeShared];
                if (!instanceBuffer)
                    return false;
                MTLInstanceAccelerationStructureDescriptor* desc = [MTLInstanceAccelerationStructureDescriptor descriptor];
                desc.instancedAccelerationStructures = used;
                desc.instanceCount = descs.size();
                desc.instanceDescriptorBuffer = instanceBuffer;
                desc.instanceDescriptorBufferOffset = 0;
                desc.instanceDescriptorStride = sizeof(MTLAccelerationStructureUserIDInstanceDescriptor);
                desc.instanceDescriptorType = MTLAccelerationStructureInstanceDescriptorTypeUserID;
                // A new structure on every build: earlier dispatches (in the same command buffer) read the old one, the command
                // buffer holds it
                id<MTLAccelerationStructure> tlas = Build(desc);
                if (!tlas)
                    return false;
                m_Tlas = tlas;
                m_Used = used;
                return true;
            }

            id<MTLAccelerationStructure> Tlas() const { return m_Tlas; }
            NSArray<id<MTLAccelerationStructure>>* Used() const { return m_Used; }

            void Shutdown()
            {
                m_Blas.clear();
                m_Tlas = nil;
                m_Used = nil;
            }

        private:
            id<MTLAccelerationStructure> Build(MTLAccelerationStructureDescriptor* desc)
            {
                id<MTLDevice> dev = Core::Get().Device();
                const MTLAccelerationStructureSizes sizes = [dev accelerationStructureSizesWithDescriptor:desc];
                if (sizes.accelerationStructureSize == 0)
                    return nil;
                id<MTLAccelerationStructure> as = [dev newAccelerationStructureWithSize:sizes.accelerationStructureSize];
                id<MTLBuffer> scratch = [dev newBufferWithLength:std::max<NSUInteger>(sizes.buildScratchBufferSize, 256) options:MTLResourceStorageModePrivate];
                if (!as || !scratch)
                    return nil;
                // The layer's open encoder is closed (a single encoder at a time), the build in its own
                // encoder
                __block bool built = false;
                Core::Get().Once(^{
                    Core::Get().EndEncoding();
                    id<MTLAccelerationStructureCommandEncoder> enc = [Core::Get().CommandBuffer() accelerationStructureCommandEncoder];
                    [enc buildAccelerationStructure:as descriptor:desc scratchBuffer:scratch scratchBufferOffset:0];
                    [enc endEncoding];
                    built = enc != nil;
                });
                return built ? as : nil;
            }

            std::unordered_map<uint32_t, id<MTLAccelerationStructure>> m_Blas;
            uint32_t m_NextId = 1;
            id<MTLAccelerationStructure> m_Tlas = nil;
            NSArray<id<MTLAccelerationStructure>>* m_Used = nil;
        };

        GLEmu::RayQueryBackend* g_RayQuery = nullptr;
    }

    void InstallRayQuery()
    {
        if (g_RayQuery)
            return;
        if (@available(macOS 12.0, iOS 15.0, tvOS 16.0, *))
        {
            if (![Core::Get().Device() supportsRaytracing])
            {
                CQ_CORE_INFO("[MtlGL] Hardware ray queries not supported by this GPU: ray tracing uses the compute BVH");
                return;
            }
            g_RayQuery = new RayQuery();
            GLEmu::SetRayQueryBackend(g_RayQuery);
            CQ_CORE_INFO("[MtlGL] Hardware ray queries available (Metal ray tracing): ray traced effects and Path Tracing use acceleration structures");
            return;
        }
        CQ_CORE_INFO("[MtlGL] Hardware ray queries need macOS 12 / iOS 15 / tvOS 16: ray tracing uses the compute BVH");
    }

    void ShutdownRayQuery()
    {
        if (!g_RayQuery)
            return;
        GLEmu::SetRayQueryBackend(nullptr);
        if (@available(macOS 12.0, iOS 15.0, tvOS 16.0, *))
            static_cast<RayQuery*>(g_RayQuery)->Shutdown();
        delete g_RayQuery;
        g_RayQuery = nullptr;
    }

    bool BindRayQueryTLAS(id<MTLComputeCommandEncoder> enc, uint32_t bufferIndex)
    {
        if (!g_RayQuery)
            return false;
        if (@available(macOS 12.0, iOS 15.0, tvOS 16.0, *))
        {
            auto* rq = static_cast<RayQuery*>(g_RayQuery);
            if (!rq->Tlas())
                return false;
            [enc setAccelerationStructure:rq->Tlas() atBufferIndex:bufferIndex];
            // The BLASes the instance structure refers to are used indirectly in the encoder: declared to Metal (otherwise the GPU
            // may not see them)
            for (id<MTLAccelerationStructure> blas in rq->Used())
                [enc useResource:blas usage:MTLResourceUsageRead];
            return true;
        }
        return false;
    }
}

#endif
