#pragma once

#include <string>

// Build Settings > platform: whether that platform's Hub module (a prebuilt player) is installed in this editor; if not, the
// "Install" button downloads and installs this editor version's module from GitHub Releases (the same work as the Hub's
// Installs > Add modules) (47)
namespace Conqueror::Editor::ModuleInstaller
{
    // true: the module's prebuilt player is installed (Build needs no toolchain)
    bool Draw(const std::string& platform);
    // Tests: start the install / is it done / status text
    bool Start(const std::string& platform, std::string& error);
    bool Busy();
    std::string Status();
    // module_install start <platform> | busy | expect_status <metin> | expect_installed <platform>
    void RegisterAutomation();
}
