package conqueror;

/** Base class of the Java scripts attached to an entity in the scene (the counterpart of Unity's MonoBehaviour). */
public abstract class ScriptBehaviour {
    /** The entity the script is attached to. */
    public long entity;

    public String name() { return NativeBridge.GetEntityName().asString(); }
}
