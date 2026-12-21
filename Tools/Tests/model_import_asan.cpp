// Imports models with the engine's ModelLoader import flags and properties into an AddressSanitizer build of the bundled Assimp (Tools/Tests/model_import_asan.sh):
// any out-of-bounds read / write in an importer fails. The editor died on Windows in about one start in four while importing the FPS
// template's Arms_Male.glb (glTF2 vertex colours read past their array, which only crashes when the array ends at a page boundary)
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/config.h>
#include <cstdio>
int main(int argc, char** argv)
{
    const int loops = 1;
    for (int a = 1; a < argc; ++a)
    {
        for (int l = 0; l < loops; ++l)
        {
            Assimp::Importer importer;
            importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
            importer.SetPropertyFloat(AI_CONFIG_PP_GSN_MAX_SMOOTHING_ANGLE, 80.0f);
            const aiScene* s = importer.ReadFile(argv[a], aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices |
                                                 aiProcess_CalcTangentSpace | aiProcess_LimitBoneWeights);
            std::printf("%s: %s meshes %u anims %u\n", argv[a], s ? "ok" : importer.GetErrorString(), s ? s->mNumMeshes : 0, s ? s->mNumAnimations : 0);
        }
    }
    return 0;
}
