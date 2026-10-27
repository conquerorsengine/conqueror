#include "Core/Project/Project.h"
#include "Core/Serialization/SceneSerializer.h"
#include "AssetFileCommand.h"

#include <fstream>
#include <sstream>

namespace Conqueror::Editor
{
    void AssetFileCommand::OnAssetMoved(const std::string& oldRel, const std::string& newRel)
    {
        m_Before = SceneSerializer::ReplaceAssetPath(m_Before, oldRel, newRel);
        m_After = SceneSerializer::ReplaceAssetPath(m_After, oldRel, newRel);
        // The edited file itself (or its folder) was moved
        const std::filesystem::path projectDir = Project::GetActiveProjectDirectory();
        if (projectDir.empty())
            return;
        std::error_code ec;
        const std::filesystem::path path(m_Path);
        const std::string rel = (path.is_relative() ? path : std::filesystem::relative(path, projectDir, ec)).generic_string();
        bool changed = false;
        const std::string next = SceneSerializer::ReplaceAssetPath(rel, oldRel, newRel, &changed);
        if (changed && rel.rfind(oldRel, 0) == 0)
            m_Path = path.is_relative() ? next : (projectDir / next).string();
    }

    AssetFileCommand::AssetFileCommand(std::string path, std::string before, std::string after, std::string description)
        : m_Path(std::move(path)), m_Before(std::move(before)), m_After(std::move(after)), m_Description(std::move(description))
    {
    }

    std::string AssetFileCommand::ReadFile(const std::string& path)
    {
        std::ifstream in(path, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    void AssetFileCommand::Execute()
    {
        // First Execute: the file already has this text (saved after the edit was written); writing it again is
        // harmless
        if (ReadFile(m_Path) != m_After)
            std::ofstream(m_Path, std::ios::binary) << m_After;
    }

    void AssetFileCommand::Unexecute()
    {
        std::ofstream(m_Path, std::ios::binary) << m_Before;
    }
}
