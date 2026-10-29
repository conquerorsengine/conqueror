// Engine built without JoltPhysics (CQ_ENABLE_JOLT=OFF; e.g. QNX, which Jolt does not know): there is no 3D
// physics back end, scenes run without physics. The MuJoCo back end (loaded at run time) can still be selected if
// present.
#include "PhysicsBackend3D.h"

namespace Conqueror::Physics3D
{
    std::unique_ptr<Backend> CreateJoltBackend()
    {
        return nullptr;
    }
}
