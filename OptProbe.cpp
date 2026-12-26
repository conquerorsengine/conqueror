// 232: When Debug Mode (Script Debugging) is enabled, scripts are compiled without optimization (__OPTIMIZE__ undefined)
#include <Conqueror/Script.h>
#include "NativeBridge.g.h"

class OptProbe : public cq::Script
{
    CQ_SCRIPT_CLASS(OptProbe)
public:
    void Start() override
    {
#ifdef __OPTIMIZE__
        cq::CreateEntity("Probe_Optimized");
#else
        cq::CreateEntity("Probe_Debug");
#endif
    }
};
CQ_SCRIPT(OptProbe)
