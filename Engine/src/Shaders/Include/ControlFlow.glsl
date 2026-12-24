// Direct3D's HLSL compiler (FXC) flattens most branches: both sides are computed, texture reads included, and one result is selected. CQ_BRANCH keeps
// a branch and CQ_LOOP keeps a loop there (GL_EXT_control_flow_attributes: [branch] / [loop] in the HLSL); the arithmetic is the same. Only on the Direct3D
// translation layers (CQ_EXPLICIT_LOD, set by the shader compiler for DxGL / D12GL; part of the shader cache key): OpenGL and Vulkan compile
// exactly as without them. Include it right after #version
#extension GL_EXT_control_flow_attributes : enable
#if defined(CQ_EXPLICIT_LOD) && defined(GL_EXT_control_flow_attributes)
#define CQ_BRANCH [[dont_flatten]]
#define CQ_LOOP [[dont_unroll]]
#else
#define CQ_BRANCH
#define CQ_LOOP
#endif
