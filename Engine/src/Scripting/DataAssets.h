#pragma once

#include "Core/Base/Base.h"
#include "Scripting/ScriptTypes.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

// Data Asset (.cqdata): the counterpart of Unity ScriptableObject / Unreal Data Asset. A script class derives from DataAsset
// (CQS: "script WeaponData : DataAsset", C#: "class WeaponData : DataAsset", Java: "class WeaponData extends DataAsset",
// Python: "class WeaponData(DataAsset)", C++: "class WeaponData : public cq::DataAsset"); its public fields are the data
// template. Files of that class are created with Content Browser > Data Asset, and their values are edited in the Inspector.
// In the game: CQS LoadDataAsset("Assets/Sword.cqdata").damage, C# DataAsset.Load<WeaponData>(...), Java
// DataAsset.load(WeaponData.class, ...), Python WeaponData.load(...), C++ cq::LoadDataAsset<WeaponData>(...); every language
// also reads with DataAssetGet(path, field). A script field becomes a file slot with [Asset(".cqdata")].
namespace Conqueror::DataAssets
{
    inline constexpr const char* Extension = ".cqdata";
    inline constexpr const char* BaseClass = "DataAsset";

    struct DataAssetFile
    {
        std::string Script;   // project-relative script path
        std::string Class;
        std::map<std::string, Scripting::ScriptValue> Fields;   // values different from the defaults
    };

    CQ_API bool Load(const std::string& path, DataAssetFile& out);
    CQ_API bool Save(const std::string& path, const DataAssetFile& data);
    // All fields in the class's order: the defaults + the values in the file (again when the script or the file
    // changes)
    CQ_API bool Resolve(const std::string& path, std::vector<std::pair<std::string, Scripting::ScriptValue>>& out, std::string* error = nullptr);
    // The class's field definitions (Inspector)
    CQ_API bool ClassFields(const std::string& scriptPath, const std::string& className, std::vector<Scripting::ScriptFieldInfo>& out,
                            std::string* error = nullptr);
    // Does the class in the script file derive from DataAsset (from each language's class
    // declaration)
    CQ_API bool IsDataClass(const std::string& scriptPath, const std::string& className);
    // The DataAsset classes in the text (language ID: "cpp" C/C++ header / source syntax; empty: all
    // languages)
    CQ_API std::vector<std::string> DataClassesInText(const std::string& text, const std::string& languageId = std::string());
    // Is it a C++ header file (.h .hpp .hh .hxx): DataAsset classes may be defined in a header (as in
    // Unreal)
    CQ_API bool IsCppHeader(const std::string& path);
    // Is it a file that can define a Data Asset class (a script or a C++ header)
    CQ_API bool IsDataScriptFile(const std::string& path);
    // The DataAsset classes in the script (cached)
    CQ_API std::vector<std::string> DataClassesOf(const std::string& scriptPath);
    // Does the script define only a DataAsset class (it cannot be added to an object as a script; like a ScriptableObject
    // script in Unity). From the text: in C#/Java/C++ the class with the same name as the file (the runtime picks this
    // class), in CQS/Python all classes.
    CQ_API bool IsDataOnlyScript(const std::string& scriptPath);
    // The data classes in the project: (project-relative script path, class name)
    CQ_API std::vector<std::pair<std::string, std::string>> FindDataClasses(const std::string& projectDirectory);
    // The languages in which a DataAsset class can be defined (a base class and typed loading): ConquerorScript, C#,
    // Java, Python, C++. The other languages read .cqdata files with LoadDataAsset / DataAssetGet.
    CQ_API bool SupportsDataClasses(const std::string& languageId);
    // The "Data Asset Script" (Unity ScriptableObject Script) template; languageId: cqs, cs, java,
    // py, cpp
    CQ_API std::string NewScriptTemplate(const std::string& className, const std::string& languageId = "cqs");
}
