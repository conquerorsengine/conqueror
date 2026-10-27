#pragma once

#include "EditorCommand.h"

#include <string>

namespace Conqueror::Editor
{
    // Asset file edit (in Unity, assets changed from the Inspector are undone with Ctrl+Z): the file's previous and next
    // text are kept; undo / redo write the file with that text (an open Inspector re-reads the changed file).
    class AssetFileCommand : public EditorCommand
    {
    public:
        AssetFileCommand(std::string path, std::string before, std::string after, std::string description);
        void Execute() override;
        void Unexecute() override;
        std::string GetDescription() const override { return m_Description; }
        void OnAssetMoved(const std::string& oldRel, const std::string& newRel) override;

        static std::string ReadFile(const std::string& path);

    private:
        std::string m_Path, m_Before, m_After, m_Description;
    };
}
