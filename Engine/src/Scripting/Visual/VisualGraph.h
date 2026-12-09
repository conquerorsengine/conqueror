#pragma once

#include "Core/Base/Base.h"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// A visual script (Blueprint-like) graph: nodes, pins, links and variables. The graph is transpiled
// into ConquerorScript code and runs on the CQS runtime (JIT).
namespace Conqueror::Visual
{
    enum class PinType : int { Exec = 0, Any, Number, Bool, String, Vector, List, Dictionary };

    CQ_API const char* PinTypeName(PinType t);
    CQ_API PinType PinTypeFromName(const std::string& name);
    // Can they be connected (output -> input)
    CQ_API bool PinsCompatible(PinType from, PinType to);

    struct PinDef
    {
        std::string Name;
        PinType     Type = PinType::Any;
        std::string Default;          // the value used while not connected (as a CQS constant), for inputs
    };

    enum class NodeKind : int
    {
        Event,       // event (Start, Update, a custom event, a key pressed ...)
        Flow,        // flow control (Branch, For, Sequence ...)
        Pure,        // an expression without side effects (Add, GetPosition ...)
        Action,      // a call with side effects (SetPosition, Print, a variable assignment ...)
        Literal,     // constant value
        Variable,    // variable read (pure)
        Comment
    };

    struct NodeDef
    {
        std::string Id;               // "flow.branch", "math.add", "native.SetPosition"
        std::string Title;
        std::string Category;         // search menu category
        std::string Description;
        NodeKind    Kind = NodeKind::Pure;
        std::vector<PinDef> Inputs;   // exec pins included
        std::vector<PinDef> Outputs;
        // Pure/Action: the output expression; {0}, {1} the expressions of the inputs (exec pins do
        // not count).
        std::string Expression;
        // Node properties (e.g. a custom event name, a variable name, a key)
        std::vector<std::pair<std::string, std::string>> Properties;
    };

    struct Node
    {
        int         Id = 0;
        std::string Type;             // NodeDef::Id
        float       X = 0.0f, Y = 0.0f;
        std::map<std::string, std::string> Properties;
        std::map<std::string, std::string> InputDefaults; // pin name -> constant
        // Comment box / sticky note size
        float       Width = 0.0f, Height = 0.0f;
        // Unreal "Disable Node": the node does nothing, the flow passes through the first exec output (events
        // never run)
        bool        Disabled = false;
    };

    struct Link
    {
        int Id = 0;
        int FromNode = 0;
        std::string FromPin;
        int ToNode = 0;
        std::string ToPin;
    };

    // Unity Visual Scripting variable scopes + Unreal local (function) variables
    // Graph: a field of the graph instance; Object: shared by all graphs of the entity; Scene: for the scene's lifetime; Application: for the game's lifetime
    // (reset when the game stops); Saved: persistent across sessions with PlayerPrefs; Local: only in the function named in Function
    enum class VariableScope : int { Graph = 0, Object, Scene, Application, Saved, Local };
    CQ_API const char* VariableScopeName(VariableScope s);
    CQ_API VariableScope VariableScopeFromName(const std::string& name);

    struct Variable
    {
        std::string Name;
        PinType     Type = PinType::Number;
        std::string Default;          // a CQS constant
        bool        Public = true;
        std::string Tooltip;
        VariableScope Scope = VariableScope::Graph;
        std::string Function;         // Local: the owner function
        std::string TypeAsset;        // the struct (.cqstruct) / enum (.cqenum) type (project-relative path)
    };

    // An Unreal bookmark: the view (centre and zoom) and the open graph (empty: the event graph, otherwise
    // the macro name)
    struct Bookmark
    {
        std::string Name;
        std::string Macro;
        float X = 0.0f, Y = 0.0f, Zoom = 1.0f;
    };

    class Graph;

    // Blueprint Macro (Unreal): a subgraph belonging to the graph that may have several exec inputs / outputs and is expanded
    // inline wherever it is used. The "Pins" property ("Name:type, ...", type: exec, number, bool, string, vector, list, any) of
    // the "Inputs" (macro.inputs) and "Outputs" (macro.outputs) tunnel nodes in the body are the macro's pins. The macro node
    // (macro.instance) shows with these pins
    struct MacroDef
    {
        std::string Name;
        std::shared_ptr<Graph> Body;
    };

    struct CompileMessage
    {
        int NodeId = 0;               // 0: general
        std::string Text;
        bool IsWarning = false;
    };

    class CQ_API Graph
    {
    public:
        std::string Name = "NewGraph";
        std::vector<Node> Nodes;
        std::vector<Link> Links;
        std::vector<Variable> Variables;
        int NextId = 1;
        // Blueprint Macros (this graph's; their bodies are separate graphs)
        std::vector<MacroDef> Macros;
        // In a macro body graph: the owner graph to look up the macros in (for nested macro nodes; the editor binds it every
        // frame)
        const Graph* MacroScope = nullptr;
        // Unreal Event Dispatcher names (the Call / Bind / Unbind nodes) and the implemented Blueprint Interface assets
        // (.cqinterface)
        std::vector<std::string> Dispatchers;
        std::vector<std::string> Interfaces;
        // Watched pins (Unreal Watch this value): (node, pin), output pins
        std::vector<std::pair<int, std::string>> Watches;
        std::vector<Bookmark> Bookmarks;

        const MacroDef* FindMacro(const std::string& name) const;
        // A new macro: with tunnel nodes having an "In" exec pin at the input and an "Out" exec pin
        // at the output
        MacroDef& AddMacro(const std::string& name);
        // The macro's pins from its tunnel nodes (inputs = the outputs of the Inputs node, outputs = the inputs of the Outputs
        // node)
        static void MacroPins(const Graph& body, std::vector<PinDef>& inputs, std::vector<PinDef>& outputs);
        // A flat graph where the macro instances are expanded with their bodies (with unique IDs, nested macros included).
        // expandedToInstance: expanded node -> the outermost macro node (the error and debugger highlight go on the macro node)
        Graph ExpandMacros(std::vector<CompileMessage>& messages, std::unordered_map<int, int>* expandedToInstance = nullptr) const;

        // Is there a macro or subgraph (Unity Subgraph) instance (expanded inline with ExpandMacros at
        // compile time)
        bool NeedsExpansion() const;

        Node* FindNode(int id);
        const Node* FindNode(int id) const;
        int AddNode(const std::string& type, float x, float y);
        void RemoveNode(int id);
        // Connects if valid (replaces the old link on the input pin; an exec output has a single link)
        bool Connect(int fromNode, const std::string& fromPin, int toNode, const std::string& toPin, std::string* error = nullptr);
        void Disconnect(int linkId);
        const Link* FindInputLink(int node, const std::string& pin) const;
        std::vector<const Link*> FindOutputLinks(int node, const std::string& pin) const;
        Variable* FindVariable(const std::string& name);
        const Variable* FindVariable(const std::string& name) const;

        // The node's definition (customised by the variable type for variable nodes)
        NodeDef ResolveDef(const Node& node) const;

        std::string ToJson() const;
        bool FromJson(const std::string& json, std::string* error = nullptr);
        bool Save(const std::string& path) const;
        bool Load(const std::string& path, std::string* error = nullptr);

        // Translate into ConquerorScript code. lineToNode: generated line (1-based) -> node. trace: a
        // VSTrace(class, node) call before every executed node (the Blueprint debugger, in the editor)
        std::string Transpile(const std::string& className, std::vector<CompileMessage>& messages, std::vector<int>* lineToNode = nullptr,
                              bool trace = false) const;

        // ── Editing tools (VisualGraphTools.cpp) ──
        // The nodes reached through exec from the events and their data dependencies (Unity "Dim": the rest is faded)
        std::set<int> ReachableNodes() const;
        // Unreal Collapse to Function: the selection must have a single exec input / at most a single exec output; the external data
        // inputs become function inputs, a single external data output becomes the Return Value. The selection is replaced by a call
        // node (returns: the call node, 0: error)
        int CollapseToFunction(const std::set<int>& nodes, const std::string& name, std::string* error = nullptr);
        // Unreal Collapse to Macro: the selection moves into a macro body, the external links become tunnel pins (returns:
        // the macro node)
        int CollapseToMacro(const std::set<int>& nodes, const std::string& name, std::string* error = nullptr);
        // Unreal Promote to Variable: input pin -> a Get node, output pin -> a Set node (returns: the new
        // node)
        int PromoteToVariable(int node, const std::string& pin, bool output, const std::string& variable, std::string* error = nullptr);
        // A reroute node in the middle of a link (returns: the new node)
        int InsertReroute(int linkId, float x, float y);
    };

    // Unreal Blueprint Diff: the node / link / variable differences between two versions
    struct DiffEntry
    {
        enum class Kind : int { NodeAdded, NodeRemoved, NodeChanged, NodeMoved, LinkAdded, LinkRemoved, VariableAdded, VariableRemoved, VariableChanged, MacroAdded, MacroRemoved, MacroChanged };
        Kind        Type = Kind::NodeChanged;
        int         NodeId = 0;
        std::string Text;
    };
    CQ_API std::vector<DiffEntry> DiffGraphs(const Graph& base, const Graph& current);
    CQ_API const char* DiffKindName(DiffEntry::Kind kind);

    // The user types used in graphs (Unreal User Defined Struct / Enum, Blueprint Interface) and the subgraph files. The paths
    // are relative to the project root (Assets/...); re-read when the file changes
    struct EnumAsset
    {
        std::string Name;
        std::vector<std::string> Entries;
    };
    struct StructField
    {
        std::string Name;
        PinType     Type = PinType::Number;
        std::string Default;
    };
    struct StructAsset
    {
        std::string Name;
        std::vector<StructField> Fields;
    };
    struct InterfaceFunction
    {
        std::string Name;
        std::vector<std::string> Inputs;
        bool HasReturn = false;
    };
    struct InterfaceAsset
    {
        std::string Name;
        std::vector<InterfaceFunction> Functions;
    };

    class CQ_API UserTypes
    {
    public:
        static std::string ResolvePath(const std::string& path);
        static const EnumAsset* LoadEnum(const std::string& path);
        static const StructAsset* LoadStruct(const std::string& path);
        static const InterfaceAsset* LoadInterface(const std::string& path);
        // A subgraph file (.cqgraph; the "Inputs" / "Outputs" tunnel nodes are its pins)
        static std::shared_ptr<const Graph> LoadSubgraph(const std::string& path);
        static bool SaveEnum(const std::string& path, const EnumAsset& asset);
        static bool SaveStruct(const std::string& path, const StructAsset& asset);
        static bool SaveInterface(const std::string& path, const InterfaceAsset& asset);
        static void ClearCache();
        // All assets in the project (extension: ".cqenum", ".cqstruct", ".cqinterface", ".cqgraph");
        // project-relative paths
        static std::vector<std::string> FindAssets(const std::string& extension);
        // The name of a struct / enum asset (the file name if none)
        static std::string DisplayName(const std::string& path);
    };

    // Node library (built-in + automatic from the nativebridge functions)
    class CQ_API NodeLibrary
    {
    public:
        static const std::vector<NodeDef>& All();
        static const NodeDef* Find(const std::string& id);
    };

    // A valid CQS identifier (a variable / event name)
    CQ_API std::string SanitizeIdentifier(const std::string& name);

    // The Blueprint debugger: in the editor the generated code calls VSTrace at every executed node; the graph panel highlights the
    // last nodes and links that ran and shows the hit count. When a breakpoint is reached the editor pauses the game (at the end of
    // that frame) and opens the graph at that node. The graph key: the generated class name (the file name).
    class CQ_API Debugger
    {
    public:
        static void SetEnabled(bool enabled);
        static bool IsEnabled();
        static void RegisterGraph(const std::string& graph, const std::string& path);
        static std::string GetGraphPath(const std::string& graph);
        static void Trace(const std::string& graph, int node);
        // The last execution time (s, by the Debugger clock; < 0 if it never ran) and the hit count
        static double LastExecuted(const std::string& graph, int node);
        static uint64_t HitCount(const std::string& graph, int node);
        static double Now();
        static void ClearHits();
        static void SetBreakpoint(const std::string& graph, int node, bool enabled);
        static bool HasBreakpoint(const std::string& graph, int node);
        // true once if a breakpoint was triggered (the editor pauses)
        static bool ConsumeBreak(std::string& graph, int& node);
        // Live pin values (Unity "Values", Unreal Watch): the generated code records them with VSWatch; turned into text
        // only while capture is on (editor: while Values is on, or there is a watched pin or a watch window)
        static void SetCaptureValues(bool capture);
        static bool IsCapturingValues();
        static void RecordValue(const std::string& graph, int node, const std::string& pin, const std::string& value);
        static bool GetValue(const std::string& graph, int node, const std::string& pin, std::string& value, double* time = nullptr);
        // The last nodes executed until the breakpoint was reached (oldest to newest; the call stack
        // window)
        static std::vector<std::pair<std::string, int>> GetBreakTrail();
    };

    // Game session state: the Event Dispatcher bindings (cleared when the game starts / stops)
    class CQ_API DispatcherRegistry
    {
    public:
        struct Binding
        {
            uint32_t Entity = 0;
            std::string Method;
        };
        static void Bind(uint32_t owner, const std::string& dispatcher, uint32_t entity, const std::string& method);
        static void Unbind(uint32_t owner, const std::string& dispatcher, uint32_t entity, const std::string& method);
        static void UnbindAll(uint32_t owner, const std::string& dispatcher);
        static std::vector<Binding> Get(uint32_t owner, const std::string& dispatcher);
        static void Clear();
    };
}
