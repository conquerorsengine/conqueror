#pragma once
#include <vector>
#include <utility>
#include <cstdint>

#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include "Scene/Components.h"
#include <string>

namespace Conqueror::Editor
{
    class EditorCommand
    {
    public:
        virtual ~EditorCommand() = default;
        virtual void Execute() = 0;
        virtual void Unexecute() = 0;
        virtual std::string GetDescription() const = 0;
        // 394: an asset was moved / renamed in the editor: the old path in the object data the command keeps becomes the new
        // one (otherwise undo would bring back a broken reference). oldRel / newRel are project-relative
        virtual void OnAssetMoved(const std::string& oldRel, const std::string& newRel) { (void)oldRel; (void)newRel; }
    };

    class CreateEntityCommand : public EditorCommand
    {
    public:
        CreateEntityCommand(const std::shared_ptr<Scene>& scene, const std::string& name);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Create Entity: " + m_Name; }
        Entity GetCreatedEntity() const { return m_Entity; }

    private:
        std::shared_ptr<Scene> m_Scene;
        std::string m_Name;
        Entity m_Entity;
        bool m_Created = false;
    };

    // Delete: the object is backed up with all its components and children with the SAME ID (UUID); on undo it returns
    // under the same parent (it used to bring back only the name, Transform and Layer: the Mesh Renderer, scripts and
    // children were lost)
    class DestroyEntityCommand : public EditorCommand
    {
    public:
        DestroyEntityCommand(const std::shared_ptr<Scene>& scene, Entity entity);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Delete Entity: " + m_EntityName; }
        void OnAssetMoved(const std::string& oldRel, const std::string& newRel) override;

        // Copy the subtree into another scene with the same UUIDs
        static Entity CloneTree(Scene& destination, Entity source, Entity parent);

    private:
        std::shared_ptr<Scene> m_Scene;
        uint64_t m_RootUUID = 0, m_ParentUUID = 0;
        std::string m_EntityName;
        std::shared_ptr<Scene> m_Backup;
        uint64_t m_BackupRoot = 0;
        // 394: the deleted subtree's places in the scene order and the root's place among its siblings (an undo returns it to its
        // old place)
        std::vector<std::pair<size_t, uint64_t>> m_OrderIndices;
        size_t m_SiblingIndex = SIZE_MAX;
        bool m_Destroyed = false;
    };

    class RenameEntityCommand : public EditorCommand
    {
    public:
        RenameEntityCommand(Entity entity, const std::string& newName);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Rename: " + m_OldName + " -> " + m_NewName; }

    private:
        Scene* m_Scene = nullptr;
        uint64_t m_UUID = 0;
        std::string m_OldName;
        std::string m_NewName;
    };

    class ReparentEntityCommand : public EditorCommand
    {
    public:
        ReparentEntityCommand(Entity entity, Entity newParent);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Reparent Entity"; }

    private:
        Scene* m_Scene = nullptr;
        uint64_t m_UUID = 0, m_NewParent = 0, m_OldParent = 0;   // 0 = root
    };

    class DuplicateEntityCommand : public EditorCommand
    {
    public:
        DuplicateEntityCommand(const std::shared_ptr<Scene>& scene, Entity source);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Duplicate Entity"; }
        Entity GetDuplicatedEntity() const { return m_NewEntity; }

    private:
        std::shared_ptr<Scene> m_Scene;
        uint64_t m_SourceUUID = 0, m_NewUUID = 0;
        Entity m_NewEntity;
        bool m_Created = false;
    };

    // Liste 6 item 5: one undo step for a drag that moved several objects (the Viewport's surface drag); positions only
    class MoveEntitiesCommand : public EditorCommand
    {
    public:
        struct Move { Entity Target; glm::vec3 From{ 0.0f }; glm::vec3 To{ 0.0f }; };
        explicit MoveEntitiesCommand(std::vector<Move> moves) : m_Moves(std::move(moves)) {}
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Move"; }

    private:
        std::vector<Move> m_Moves;
    };

    class ModifyTransformCommand : public EditorCommand
    {
    public:
        ModifyTransformCommand(Entity entity, const TransformComponent& oldTransform, const TransformComponent& newTransform);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return "Modify Transform"; }

    private:
        Entity m_Entity;
        TransformComponent m_OldTransform;
        TransformComponent m_NewTransform;
    };
}
