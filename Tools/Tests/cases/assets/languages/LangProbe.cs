// script_languages: Start and Update of a C# script reach the engine, the field has its value
using Conqueror;
using static Conqueror.NativeBridge;

public class LangProbe : ScriptBehaviour
{
    public int wanted = 5;
    int ticks;

    void Start() { CreateEntity("Probe_Start"); }
    void Update(float dt)
    {
        if (++ticks == wanted)
            CreateEntity("Probe_Update");
    }
}
