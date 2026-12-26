// script_languages: Start and Update of a C++ script reach the engine, the field has its value
#include <Conqueror/Script.h>
#include "NativeBridge.g.h"

class LangProbe : public cq::Script
{
    CQ_SCRIPT_CLASS(LangProbe)
public:
    CQ_FIELD(int, wanted, 5)
    int ticks = 0;

    void Start() override { cq::CreateEntity("Probe_Start"); }
    void Update(float) override
    {
        if (++ticks == wanted)
            cq::CreateEntity("Probe_Update");
    }
};
CQ_SCRIPT(LangProbe)
