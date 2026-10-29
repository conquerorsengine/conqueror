#pragma once

#include "Project.h"

namespace Conqueror {

    class CQ_API ProjectSerializer
    {
    public:
        ProjectSerializer(Ref<Project> project);

        bool Serialize(const std::filesystem::path& filepath);
        std::string SerializeText();
        bool Deserialize(const std::filesystem::path& filepath);
        // From text instead of a file (e.g. the .cqproj in a portable game package); filepath sets the
        // project folder
        bool DeserializeText(const std::string& text, const std::filesystem::path& filepath);

    private:
        Ref<Project> m_Project;
    };
}
