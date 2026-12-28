# Addons
<!-- icon: addons | summary: Installing addons from the catalog, the Addon Manager, writing your own addon: the manifest, editor scripts with menus / tool buttons / panels, components and prefabs. -->

An addon is a folder with an `addon.yaml` manifest. It can add menu items, buttons on the ribbon's **ADDONS** tab, editor panels,
script components (Add Component > Addons) and prefabs that can be placed in the scene.

- **Catalog**: the addons that come with the engine (`Resources/Addons`, 65 addons: array tool, batch rename, camera shake,
  checkpoints, audio zones ...).
- **Installed**: the addons copied into the project's `Packages` folder (they are part of the project and go into version control).

## Installing

- **Window > Addon Manager** (or the ribbon's **Addons**): **Installed** and **Catalog** lists, the details of the selected addon
  (what it contributes, its messages, its contents), **Install**, **Update**, **Uninstall**, **Edit Script**, **Folder** and
  **Reload**. A disabled addon loads none of its tools, panels or menu items.
- The **Claude Code** addon adds a card to the first page of the AI Assistant and a group to its model list: the panel works with the
  `claude` program on your computer, without an API key.
- The Hub's **Addons** page installs catalog addons into a project without opening the editor. Dependencies are installed too.

## Writing an addon

**Create** in the Addon Manager makes a template addon under `Packages` (a manifest and a sample editor script).

### The manifest (`addon.yaml`)

```yaml
Id: mystudio.quick-tools
Name: Quick Tools
Version: 1.0.0
Author: My Studio
Description: Handy level design buttons.
Category: Level Design
Icon: grip                      # Font Awesome icon name
Tags: [editor, level-design]
Editor: Editor/QuickTools.cqs   # the editor script
Components:                     # game scripts: Add Component > Addons
  - Scripts/AmbientZone.cqs
Inserts:                        # prefabs placed from the editor
  - Name: Wind Zone (Audio)
    Icon: wind
    Prefab: Prefabs/WindZoneAudio.cqprefab
    Tooltip: 20 m box that plays a wind loop inside
Dependencies: []                # addon ids installed first
```

### The editor script

The editor script runs in the editor. `OnLoad()` registers its tools:

```cqs
using nativebridge;

script QuickTools : ConquerorScript
{
    func OnLoad()
    {
        EditorAddMenuItem("Quick/Center Selection", "Center");
        EditorAddToolButton("Center", "crosshairs", "Center", "Move the selection to the origin");
        EditorAddPanel("Quick Tools", "DrawPanel");
    }

    func Center()
    {
        foreach (var e in EditorGetSelection()) { EntitySetPosition(e, 0, 0, 0); }
    }

    func DrawPanel()
    {
        if (GuiButton("Center the selection", -1)) { EditorRunUndoable("Center", "Center"); }
    }
}
```

| Function | What it does |
|----------|--------------|
| `EditorAddMenuItem("Category/Item", "Method")` | An item under the Addons menu (undoable) |
| `EditorAddToolButton(label, icon, "Method", tooltip)` | A button on the ADDONS ribbon tab |
| `EditorAddPanel(title, "DrawMethod", open)` | A dockable panel drawn with the `Gui*` functions (`GuiButton`, `GuiCheckbox`, `GuiCombo`, `GuiDragFloat`, `GuiColor`, `GuiHeader` ...) |
| `EditorGetSelection()`, `EditorSetSelection(...)`, `EditorFocus(entity)` | The selection |
| `EditorRunUndoable(label, "Method")` | Runs Method as one undo step |
| `EditorGetCameraTarget()`, `EditorGetProjectPath()`, `EditorGetAddonPath()`, `EditorNotify(message)` | Context and messages |

### Sharing

Right-click the addon folder in the Content Browser and choose **Export As Addon Package...**: it writes a `.cqpackage` file.
Others import it with **Import Package > Custom Package...**. (**Create Addon Package...** in the same menu makes a new template
addon, like **Create** in the Addon Manager.)

The full list of editor functions: [Scripting API](../Reference/ScriptingAPI.md#editor) (Editor, Editor GUI).

## Related

- [Scripting](06-Scripting.md)
