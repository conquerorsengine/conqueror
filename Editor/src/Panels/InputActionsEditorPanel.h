#pragma once

#include "Core/Input/InputActionAssets.h"

#include <string>
#include <vector>

namespace Conqueror::Editor
{
    // Input Actions editor (Unity's Input Actions window): opens on a double click on a .cqinputactions file.
    //  - Three panes: Action Maps | Actions (bindings and composites as a tree) | Properties.
    //  - Action: Action Type (Value / Button / Pass Through), Control Type, Initial State Check, interactions, processors.
    //  - Binding: the control picker (Keyboard / Mouse / Gamepad tree, search) and Listen (lists the pressed controls),
    //    the "Use in control scheme" marks, interactions, processors. Composite: the type (2D Vector, 1D Axis, One / Two
    //    Modifiers) and its parameters.
    //  - Control schemes (Keyboard&Mouse, Gamepad ...): add / edit / duplicate / delete; the selected scheme filters the bindings,
    //    new bindings are added to that scheme.
    //  - Save / Auto-Save, undo / redo (Ctrl+Z / Ctrl+Y), F2 rename, Del delete, Ctrl+D duplicate,
    //    Ctrl+C / Ctrl+V copy / paste, reordering by drag and drop, search. Asks when closing with unsaved changes.
    class InputActionsEditorPanel
    {
    public:
        void OnImGuiRender();
        bool Open(const std::string& path);
        bool& GetIsOpen() { return m_Open; }
        const std::string& GetPath() const { return m_Path; }
        bool IsDirty() const;
        bool Save();

        // Editing operations (the buttons and the automation use the same path). Indices: map, action,
        // binding.
        InputActionAssetData& Data() { return m_Data; }
        int AddMap(const std::string& name = std::string());
        int AddAction(int map, const std::string& name = std::string());
        int AddBinding(int map, int action, const std::string& path);
        // composite: 2DVector / 1DAxis / OneModifier / TwoModifiers; the part paths in order (may be
        // empty)
        int AddComposite(int map, int action, const std::string& composite, const std::vector<std::string>& partPaths);
        bool SetActionKind(int map, int action, InputActionKind kind, InputControlKind control);
        bool SetInteractions(int map, int action, int binding, const std::string& interactions);
        bool SetProcessors(int map, int action, int binding, const std::string& processors);
        bool SetBindingPath(int map, int action, int binding, const std::string& path);
        bool DeleteSelection();
        bool RenameSelection(const std::string& name);
        bool DuplicateSelection();
        bool AddScheme(const std::string& name, const std::vector<std::string>& devices);
        void Select(int map, int action = -1, int binding = -1);
        void SetScheme(const std::string& scheme) { m_Scheme = scheme; }
        bool Undo();
        bool Redo();
        void SetAutoSave(bool on) { m_AutoSave = on; }

    private:
        struct Selection
        {
            int Map = -1;
            int Action = -1;
            int Binding = -1;   // -1: an action is selected
        };
        struct Clipboard
        {
            int Kind = 0;   // 0 empty, 1 map, 2 action, 3 binding block
            InputActionMapDef Map;
            InputActionDef Action;
            std::vector<InputBindingDef> Bindings;
        };

        void DrawToolbar();
        void DrawMaps();
        void DrawActions();
        void DrawProperties();
        void DrawActionProperties(InputActionDef& action);
        void DrawBindingProperties(InputActionDef& action, int binding);
        bool DrawPathPicker(InputBindingDef& binding);
        bool DrawSchemeUsage(InputActionDef& action, int binding);
        bool DrawSpecList(const char* title, std::string& specs, bool interactions, bool vector);
        void DrawAddBindingMenu(int map, int action);
        void DrawSchemePopup();
        void DrawClosePrompt();
        void HandleShortcuts();
        void ListenForInput();

        // Change: an undo record + auto save
        void BeginEdit();
        void EndEdit();
        std::string UniqueMapName(const std::string& base) const;
        std::string UniqueActionName(const InputActionMapDef& map, const std::string& base) const;
        bool BindingVisible(const InputBindingDef& binding) const;
        bool ActionVisible(const InputActionDef& action) const;
        // The block of a root binding: [first, last) (the composite root + its parts)
        void BindingBlock(const InputActionDef& action, int binding, int& first, int& last) const;

        std::string m_Path;
        InputActionAssetData m_Data;
        std::string m_SavedText;
        bool m_Open = false;
        bool m_AutoSave = false;
        bool m_ClosePrompt = false;
        Selection m_Sel;
        std::string m_Scheme;        // the selected control scheme (empty: all)
        std::string m_Device;        // the selected device filter (empty: all)
        char m_Search[96] = {};
        std::vector<InputActionAssetData> m_Undo, m_Redo;
        Clipboard m_Clipboard;

        // Renaming
        int m_RenameKind = 0;        // 1 harita, 2 eylem, 3 composite
        char m_RenameBuffer[128] = {};
        bool m_RenameFocus = false;

        // Control picker / Listen
        bool m_Listening = false;
        std::vector<std::string> m_ListenMatches;
        char m_PickerSearch[64] = {};
        bool m_TextPath = false;
        float m_PickerPos[2] = { 0.0f, 0.0f };
        float m_PickerWidth = 0.0f;

        // Scheme window
        bool m_SchemePopup = false;
        int m_SchemeEditIndex = -1;  // -1 yeni
        char m_SchemeName[64] = {};
        std::vector<std::string> m_SchemeDevices;
        std::vector<bool> m_SchemeOptional;
    };
}
