#pragma once

#include <filesystem>
#include <string>

// A loading window while a project opens (270, like Unity's project-open screen but with our own image): a small separate window (card)
// without a title bar or buttons: the project's thumbnail at the top (the engine's emblem if none), a progress bar, the file being
// loaded, the project name, the engine logo and version. The editor's main window is hidden during loading; the splash window closes when
// its first settled frame is shown. The loading code tells what it does with LoadingProgress::Report; the card is redrawn at most ~30
// times a second
namespace Conqueror::Editor::LoadingScreen
{
    void Begin(const std::string& projectName, const std::filesystem::path& projectDir);
    void End();                // loading done: the card stays at 100 %
    void Finish();             // the editor's first frame is on screen: the splash window closes
    bool IsActive();
    // Tests: how many times it was drawn, the last stage and the percentage
    int DrawCount();
    float LastFraction();
    bool HadSplashWindow();
    bool SplashDecorated();
    bool SplashOpen();
    bool MainVisibleWhileLoading();
    int SplashWidth();
    int SplashHeight();
}
