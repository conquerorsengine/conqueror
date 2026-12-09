#pragma once

#include "Addons/AddonManager.h"
#include "Scene/Entity.h"
#include "Scripting/ConquerorScript/CQSValue.h"

#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;
    namespace CQS { class CQSVM; }
}

namespace Conqueror::Editor
{
    // Runs the editor scripts of the enabled addons, each in its own CQS VM (separate from the game VM, which is reset
    // at Play / Stop). The scripts register menu items, ADDONS tab buttons and panels in OnLoad; menu / button calls
    // are undoable with a scene snapshot. The Gui* functions go to ImGui while drawing a panel.
    class AddonHost
    {
    public:
        struct MenuItem { std::string Path, Method; };
        struct ToolButton { std::string Label, Icon, Method, Tooltip; };
        struct Panel { std::string Title, Method; bool Open = false; bool Focus = false; };

        struct Instance
        {
            AddonManifest Manifest;
            std::unique_ptr<CQS::CQSVM> VM;
            CQS::Value Object;
            uint32_t PinHandle = 0;
            bool Loaded = false;
            std::string Error;
            std::vector<MenuItem> Menu;
            std::vector<ToolButton> Buttons;
            std::vector<Panel> Panels;
            bool HasUpdate = false;
            std::vector<std::string> Messages;   // EditorNotify history (the last 32)
            std::vector<std::string> AIProviders;   // the providers the addon added to the AI panel (deleted when it is removed)
        };

        // Editor functions bound by EditorLayer
        struct Hooks
        {
            std::function<std::shared_ptr<Scene>()> GetScene;
            std::function<std::vector<Entity>()> GetSelection;
            std::function<void(const std::vector<Entity>&)> SetSelection;
            std::function<glm::vec3()> GetCameraTarget;
            std::function<glm::vec3()> GetCameraPosition;
            std::function<void(Entity)> Focus;
            std::function<bool()> IsPlaying;
            // The dock node the addon panels go to on first open (0 = a free window)
            std::function<unsigned int()> ToolsDockId;
            // Wrap an action that may change the scene as undoable
            std::function<void(const std::string& label, const std::function<void()>& action)> Undoable;
        };

        static AddonHost& Get();
        void SetHooks(Hooks hooks) { m_Hooks = std::move(hooks); }

        // (Re)load the enabled addons when the AddonManager / the project changes
        void Sync();
        void ReloadAll();
        void UnloadAll();

        void Update(float dt);
        void DrawMenuItems();     // the contents of the "Addons" main menu
        void DrawPanels();        // open addon panels

        // Menu / button / script call: as an undoable action
        void Run(Instance& inst, const std::string& method, const std::string& label);
        const std::vector<std::unique_ptr<Instance>>& GetInstances() const { return m_Instances; }
        Instance* FindInstance(const std::string& id);
        // Automation: call an addon method (undoable) / open a panel
        bool Invoke(const std::string& id, const std::string& method);
        bool OpenPanel(const std::string& id, const std::string& title);

    private:
        bool Load(Instance& inst);
        void RegisterNatives(Instance& inst);
        bool Call(Instance& inst, const std::string& method, const CQS::Value* args = nullptr, int argc = 0);
        void Notify(Instance& inst, const std::string& message);

        Hooks m_Hooks;
        std::vector<std::unique_ptr<Instance>> m_Instances;
        uint32_t m_LoadedVersion = 0;
        std::string m_LoadedPackages;
        bool m_InPanel = false;   // Gui* goes to ImGui only while drawing a panel
        int m_DisabledDepth = 0;  // unclosed GuiBeginDisabled's are closed at the end of the panel
        int m_IndentDepth = 0;
    };
}
