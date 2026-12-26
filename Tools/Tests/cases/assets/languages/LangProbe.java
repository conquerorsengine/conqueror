// script_languages: start and update of a Java script reach the engine, the field has its value
import conqueror.*;
import static conqueror.NativeBridge.*;

public class LangProbe extends ScriptBehaviour {
    public int wanted = 5;
    private int ticks;

    public void start() { CreateEntity("Probe_Start"); }
    public void update(float dt) {
        if (++ticks == wanted)
            CreateEntity("Probe_Update");
    }
}
