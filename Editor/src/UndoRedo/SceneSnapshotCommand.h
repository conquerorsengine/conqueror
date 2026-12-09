#pragma once

#include "EditorCommand.h"
#include "Scene/Scene.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror::Editor
{
    // A command that undoes the whole scene with before / after text snapshots. For bulk changes (addon
    // actions, editing by script): the action is already applied, so the first Execute does nothing.
    class SceneSnapshotCommand : public EditorCommand
    {
    public:
        SceneSnapshotCommand(std::shared_ptr<Scene> scene, std::string before, std::string after, std::string label,
                             std::function<void()> onRestored)
            : m_Scene(std::move(scene)), m_Before(std::move(before)), m_After(std::move(after)), m_Label(std::move(label)),
              m_OnRestored(std::move(onRestored))
        {
        }

        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return m_Label; }
        void OnAssetMoved(const std::string& oldRel, const std::string& newRel) override;

        // Write the scene to YAML text / restore it from the text
        static std::string Capture(const std::shared_ptr<Scene>& scene);
        static void Restore(const std::shared_ptr<Scene>& scene, const std::string& snapshot);

    private:
        std::shared_ptr<Scene> m_Scene;
        std::string m_Before, m_After, m_Label;
        std::function<void()> m_OnRestored;
        bool m_SkipFirstExecute = true;
    };

    // Objects created in the editor without a command (menus, toolbar, drag and drop, extensions): undo = delete
    // these objects (with their subtrees), redo = restore the snapshot taken after the creation
    class CreateEntitiesCommand : public EditorCommand
    {
    public:
        CreateEntitiesCommand(std::shared_ptr<Scene> scene, std::vector<uint64_t> roots, std::vector<uint64_t> created, std::string after,
                              std::string label, std::function<void()> onRestored)
            : m_Scene(std::move(scene)), m_Roots(std::move(roots)), m_Created(std::move(created)), m_After(std::move(after)), m_Label(std::move(label)),
              m_OnRestored(std::move(onRestored))
        {
        }

        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return m_Label; }
        void OnAssetMoved(const std::string& oldRel, const std::string& newRel) override;

    private:
        std::shared_ptr<Scene> m_Scene;
        std::vector<uint64_t> m_Roots, m_Created;
        std::string m_After, m_Label;
        std::function<void()> m_OnRestored;
        bool m_SkipFirstExecute = true;
    };
}
