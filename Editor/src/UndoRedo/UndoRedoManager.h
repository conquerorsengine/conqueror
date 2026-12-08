#pragma once

#include "EditorCommand.h"
#include <vector>
#include <memory>
#include <string>

namespace Conqueror::Editor
{
    class UndoRedoManager
    {
    public:
        static UndoRedoManager& Get()
        {
            static UndoRedoManager instance;
            return instance;
        }

        void Execute(std::shared_ptr<EditorCommand> command);
        void Undo();
        void Redo();

        bool CanUndo() const { return !m_UndoStack.empty(); }
        bool CanRedo() const { return !m_RedoStack.empty(); }

        std::string GetUndoDescription() const;
        std::string GetRedoDescription() const;

        void Clear();
        // 394: an asset was moved / renamed: the old path in the undo and redo commands becomes the new one
        void OnAssetMoved(const std::string& oldRel, const std::string& newRel)
        {
            for (auto* stack : { &m_UndoStack, &m_RedoStack })
                for (auto& command : *stack)
                    if (command)
                        command->OnAssetMoved(oldRel, newRel);
        }
        // Increments on every Execute / Undo / Redo / Clear: was a command processed this frame (creation
        // detector)
        uint64_t GetVersion() const { return m_Version; }
        // Prefab Mode (218): the scene's undo history is kept while a prefab is edited and comes back on
        // exit
        void SwapStacks(std::vector<std::shared_ptr<EditorCommand>>& undo, std::vector<std::shared_ptr<EditorCommand>>& redo)
        {
            m_UndoStack.swap(undo);
            m_RedoStack.swap(redo);
            ++m_Version;
        }

    private:
        UndoRedoManager() = default;

        std::vector<std::shared_ptr<EditorCommand>> m_UndoStack;
        std::vector<std::shared_ptr<EditorCommand>> m_RedoStack;
        static constexpr size_t s_MaxStack = 100;
        uint64_t m_Version = 0;
    };
}
