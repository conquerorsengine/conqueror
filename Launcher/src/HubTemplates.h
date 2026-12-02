#pragma once

#include <glm/glm.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;
}

namespace Conqueror::Launcher
{
    struct HubTemplate
    {
        std::string Id;
        std::string Name;
        std::string Category;
        std::string Description;
        std::string Icon;                    // Font Awesome glifi
        glm::vec4 ColorA{ 0.2f, 0.4f, 0.8f, 1.0f };
        glm::vec4 ColorB{ 0.1f, 0.2f, 0.4f, 1.0f };
        std::vector<std::string> Addons;     // catalog add-on folders to install beforehand
        std::vector<std::string> Features;   // bullet points on the card
        std::string Industry = "Games";      // Games, Film / Video & Live Events, Architecture, Automotive, Simulation
    };

    const std::vector<HubTemplate>& GetTemplates();
    // The industry list as in Unreal (left column of the New Project page)
    const std::vector<std::string>& GetIndustries();
    const HubTemplate* FindTemplate(const std::string& id);

    struct NewProjectOptions
    {
        std::string Name;
        std::filesystem::path Location;      // the project is created as <Name> under this folder
        std::string TemplateId = "basic3d";
        int PhysicsBackend = 0;              // 0 Jolt, 1 MuJoCo
        bool InstallAddons = true;
    };

    // Folder structure, .cqproj, start scene, scripts and add-ons
    bool CreateProject(const NewProjectOptions& options, std::filesystem::path& outProjectDir, std::string& error);
    bool IsValidProjectName(const std::string& name, std::string* why = nullptr);
    // Like Unity Hub: the name itself if it is free at that location, otherwise the first free number ("My Game (1)", "My Game (2)" ...).
    // Numbers of deleted projects are reused ((1) is used when it is free, even with 40 projects)
    std::string UniqueProjectName(const std::filesystem::path& location, const std::string& name);

    // HubTemplatesPro.cpp: industry templates (Third Person, Top Down, Vehicle, Virtual Production, Archviz, Configurator, Crowd)
    bool IsProTemplate(const std::string& id);
    bool BuildProTemplate(const std::string& id, Scene& scene, const std::filesystem::path& dir, std::string& error);
}
