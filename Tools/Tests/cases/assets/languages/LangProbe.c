/* script_languages: Start and Update of a C script reach the engine, the field has its value */
#include <conqueror.h>
#include "nativebridge.h"

typedef struct LangProbe
{
    CQ_OBJECT;
    int wanted;
    int ticks;
} LangProbe;

static void LangProbe_Start(LangProbe* self, const cq_value* args, int argc)
{
    (void)self; (void)args; (void)argc;
    CreateEntity("Probe_Start");
}

static void LangProbe_Update(LangProbe* self, const cq_value* args, int argc)
{
    (void)args; (void)argc;
    if (++self->ticks == self->wanted)
        CreateEntity("Probe_Update");
}

CQ_FIELDS(LangProbe, CQ_INT(LangProbe, wanted, 5), CQ_INT(LangProbe, ticks, 0))
CQ_METHODS(LangProbe, CQ_ON(LangProbe, Start), CQ_ON(LangProbe, Update))
CQ_CLASS(LangProbe)
