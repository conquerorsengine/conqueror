package conqueror;

/**
 * Base class of Data Asset classes (Unity ScriptableObject, Unreal UDataAsset): the public fields are the data template,
 * the values live in .cqdata files (Content Browser > Create > Data Asset). In the game:
 * {@code WeaponData sword = DataAsset.load(WeaponData.class, "Assets/Sword.cqdata"); sword.damage}
 */
public abstract class DataAsset {
    private String assetPath;

    /** The .cqdata file it was loaded from (project-relative). */
    public String assetPath() { return assetPath; }

    void setAssetPath(String path) { assetPath = path; }

    /** Load the .cqdata file as type: the fields fill with the values in the file (with the class defaults where the file has none). Null if it cannot be read. */
    public static <T extends DataAsset> T load(Class<T> type, String path) { return Host.loadDataAsset(type, path); }
}
