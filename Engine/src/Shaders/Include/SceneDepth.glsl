// The scene's depth texture holds 1 at the near plane and 0 at the far one if CQ_REVERSED_DEPTH is defined (Renderer/SceneDepth.h). Every read goes through this
// and gives the usual depth: 0 near, 1 far, exactly 1.0 for the sky. Its steps are those of a 24-bit depth, finer ones only the depth test needs
#ifndef CQ_SCENE_DEPTH
#ifdef CQ_REVERSED_DEPTH
#define CQ_SCENE_DEPTH(stored) (1.0 - (stored))
#else
#define CQ_SCENE_DEPTH(stored) (stored)
#endif
#endif
