#include "Assets/AssetUI.h"
#include "ProjectSettingsPanel.h"
#include "Core/Input/InputActionAssets.h"
#include "Panels/InspectorPanel.h"
#include "Panels/ObjectPicker.h"
#include "EditorState.h"
#include "Scene/Scene.h"
#include "Core/Project/Project.h"
#include "Build/AndroidSigning.h"
#include "Core/Utils/ProcessRunner.h"
#include "Core/Utils/Platform.h"
#include "Core/Project/PlatformModules.h"
#include "Core/Project/SplashLayout.h"
#include "Renderer/RHI/Texture.h"
#include "Core/Project/ProjectSettings.h"
#include "Core/Localization/Localization.h"
#include "Scripting/ScriptRuntime.h"
#include "Core/Serialization/PrefabSerializer.h"
#include "Renderer/TextureStreaming.h"
#include "Core/Tiering/QualitySettings.h"
#include "Core/Input/Input.h"
#include "Core/Input/GameInput.h"
#include "Core/Utils/FileSystem.h"
#include "AISystem/Navigation/NavMesh.h"
#include "AISystem/Navigation/NavAgents.h"
#include "UI/EditorUI.h"
#include "Build/BuildPipeline.h"

#include <chrono>
#include <thread>
#include <IconsFontAwesome6.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <unordered_map>

// Project Settings: Player, Quality, Graphics, Audio, Input, Navigation, Editor, Script Execution Order (Unity equivalents)
namespace Conqueror::Editor
{
    void ProjectSettingsPanel::DrawPlayer()
    {
        auto& config = Project::GetActive()->GetConfig();
        auto& p = config.Player;
        UI::SubHeader("Identity");
        m_Dirty |= UI::InputText("Company Name", config.Organization);
        m_Dirty |= UI::InputText("Product Name", config.Name);
        m_Dirty |= UI::InputText("Version", config.Version);
        m_Dirty |= UI::InputText("Default Icon", p.Icon, "Project-relative .png used for the window and the executable.");

        UI::SubHeader("Resolution and Presentation");
        static const char* modes[] = { "Windowed", "Fullscreen Window (borderless)", "Exclusive Fullscreen" };
        m_Dirty |= UI::Combo("Fullscreen Mode", p.FullscreenMode, modes, 3);
        m_Dirty |= UI::DragInt("Default Width", p.Width, 1.0f, 160, 16384);
        m_Dirty |= UI::DragInt("Default Height", p.Height, 1.0f, 120, 16384);
        m_Dirty |= UI::Checkbox("Resizable Window", p.Resizable);
        m_Dirty |= UI::Checkbox("Run In Background", p.RunInBackground, "Keep running when the window loses focus (needed for multiplayer hosts).");
        m_Dirty |= UI::Checkbox("VSync", p.VSync);

        UI::SubHeader("Splash Image");
        {
            auto& sp = p.Splash;
            m_Dirty |= UI::Checkbox("Show Splash Screen", sp.Show, "Logos fade in and out while the first scene loads (built games only).");
            ImGui::BeginDisabled(!sp.Show);
            // Preview (Unity Preview): the same computation as the layout in the built game
            static double s_PreviewStart = -1.0;
            const auto steps = Splash::BuildSteps(sp);
            const float total = Splash::TotalDuration(steps);
            if (UI::AccentButton(s_PreviewStart >= 0.0 ? ICON_FA_STOP "  Stop Preview" : ICON_FA_PLAY "  Preview", ImVec2(-1, 0)))
                s_PreviewStart = s_PreviewStart >= 0.0 ? -1.0 : ImGui::GetTime();
            if (s_PreviewStart >= 0.0)
            {
                float t = (float)(ImGui::GetTime() - s_PreviewStart);
                if (t > total)
                {
                    s_PreviewStart = -1.0;
                    t = total;
                }
                const float pw = ImGui::GetContentRegionAvail().x;
                const ImVec2 size(pw, pw * 9.0f / 16.0f);
                const ImVec2 pos = ImGui::GetCursorScreenPos();
                ImGui::Dummy(size);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->PushClipRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), true);
                auto srgb = [](float c) { return (int)std::lround(std::clamp(c, 0.0f, 1.0f) * 255.0f); };
                dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(srgb(sp.BackgroundR), srgb(sp.BackgroundG), srgb(sp.BackgroundB), 255));
                // The textures are held during the preview: the texture cache holds a weak reference, they were reloaded every frame
                // and deleted before ImGui drew them (the preview stayed empty)
                static std::unordered_map<std::string, std::shared_ptr<Texture2D>> s_PreviewTextures;
                auto textureOf = [&](const std::string& relative, bool engine) -> std::shared_ptr<Texture2D> {
                    const std::string key = engine ? std::string("|engine") : relative;
                    if (auto it = s_PreviewTextures.find(key); it != s_PreviewTextures.end())
                        return it->second;
                    const std::string path = engine ? FileSystem::ResolveResourcePath("Resources/Logo/Conqueror_Logo.png") : AssetUI::Resolve(relative).string();
                    std::error_code ec;
                    std::shared_ptr<Texture2D> tex;
                    if (!path.empty() && std::filesystem::exists(path, ec))
                        tex = Texture2D::Create(path);
                    s_PreviewTextures[key] = tex;
                    return tex;
                };
                if (s_PreviewTextures.size() > 64)
                    s_PreviewTextures.clear();
                auto drawImage = [&](const std::shared_ptr<Texture2D>& tex, const glm::vec2& c, const glm::vec2& sz, float alpha) {
                    dl->AddImage((ImTextureID)(uint64_t)tex->GetRendererID(), ImVec2(pos.x + c.x - sz.x * 0.5f, pos.y + c.y - sz.y * 0.5f),
                                 ImVec2(pos.x + c.x + sz.x * 0.5f, pos.y + c.y + sz.y * 0.5f), ImVec2(0, 1), ImVec2(1, 0),
                                 IM_COL32(255, 255, 255, (int)std::lround(std::clamp(alpha, 0.0f, 1.0f) * 255.0f)));
                };
                if (!sp.BackgroundImage.empty())
                    if (auto bgTex = textureOf(sp.BackgroundImage, false); bgTex && bgTex->GetHeight() > 0)
                    {
                        glm::vec2 c, sz;
                        Splash::CoverRect((float)bgTex->GetWidth() / (float)bgTex->GetHeight(), { size.x, size.y }, c, sz);
                        drawImage(bgTex, c, sz, 1.0f);
                    }
                std::vector<Splash::DrawItem> items;
                Splash::Layout(sp, steps, t, { size.x, size.y },
                               [&](const Splash::Item& item) {
                                   auto tex = textureOf(item.Image, item.EngineLogo);
                                   return tex && tex->GetHeight() > 0 ? (float)tex->GetWidth() / (float)tex->GetHeight() : 0.0f;
                               },
                               items);
                for (const auto& d : items)
                    if (auto tex = textureOf(d.Source->Image, d.Source->EngineLogo))
                        drawImage(tex, d.Center, d.Size, d.Alpha);
                dl->PopClipRect();
                ImGui::TextDisabled("%.1f / %.1f s", t, total);
            }
            m_Dirty |= UI::Checkbox("Show Engine Logo", sp.ShowEngineLogo, "Show the \"Conqueror's Engine\" logo.");
            static const char* const drawModes[] = { "All Sequential", "Engine Logo Below", "Engine Logo Above", "Engine Logo Left", "Engine Logo Right" };
            ImGui::BeginDisabled(!sp.ShowEngineLogo);
            m_Dirty |= UI::Combo("Draw Mode", sp.DrawMode, drawModes, 5,
                                 "All Sequential: every logo on its own, the engine logo last. Below / Above / Left / Right: the engine logo next to each of your logos.");
            ImGui::EndDisabled();
            static const char* const animations[] = { "Static", "Dolly" };
            m_Dirty |= UI::Combo("Animation", sp.Animation, animations, 2, "Dolly: the logos slowly grow while they are shown.");
            m_Dirty |= UI::DragFloat("Logo Scale", sp.LogoScale, 0.01f, 0.25f, 3.0f, "%.2f");
            m_Dirty |= UI::DragFloat("Engine Logo Duration", sp.Duration, 0.05f, 0.5f, 10.0f, "%.1f s", "Seconds the engine logo is shown on its own.");

            // Logos (the Unity Logos list): shown in order
            UI::BeginProperty("Logos", "Your logos, shown in order (transparent background looks best)");
            ImGui::TextDisabled("%d logo%s", (int)sp.Logos.size(), sp.Logos.size() == 1 ? "" : "s");
            UI::EndProperty();
            int removeAt = -1, moveUp = -1;
            for (int i = 0; i < (int)sp.Logos.size(); ++i)
            {
                ImGui::PushID(i);
                auto& logo = sp.Logos[(size_t)i];
                UI::BeginProperty(("Logo " + std::to_string(i + 1)).c_str());
                const float buttons = 3.0f * (ImGui::GetFrameHeight() + 4.0f);
                ImGui::BeginGroup();
                ImGui::PushItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - buttons));
                if (AssetUI::AssetSlot("##logo", "Sprite", ObjectPicker::ImageExtensions(), logo.Path))
                    m_Dirty = true;
                ImGui::PopItemWidth();
                ImGui::EndGroup();
                ImGui::SameLine(0.0f, 4.0f);
                ImGui::BeginDisabled(i == 0);
                if (ImGui::Button(ICON_FA_ARROW_UP, ImVec2(ImGui::GetFrameHeight(), 0)))
                    moveUp = i;
                ImGui::EndDisabled();
                ImGui::SameLine(0.0f, 4.0f);
                if (ImGui::Button(ICON_FA_XMARK, ImVec2(ImGui::GetFrameHeight(), 0)))
                    removeAt = i;
                UI::EndProperty();
                m_Dirty |= UI::DragFloat("Duration", logo.Duration, 0.05f, 0.5f, 10.0f, "%.1f s");
                ImGui::PopID();
            }
            if (moveUp > 0)
            {
                std::swap(sp.Logos[(size_t)moveUp], sp.Logos[(size_t)moveUp - 1]);
                m_Dirty = true;
            }
            if (removeAt >= 0)
            {
                sp.Logos.erase(sp.Logos.begin() + removeAt);
                m_Dirty = true;
            }
            if (ImGui::Button(ICON_FA_PLUS "  Add Logo", ImVec2(-1, 0)))
            {
                sp.Logos.push_back({ {}, 2.0f });
                m_Dirty = true;
            }
            sp.Logo = sp.Logos.empty() ? std::string() : sp.Logos.front().Path;

            UI::SubHeader("Background");
            UI::BeginProperty("Background Color");
            float bg[3] = { sp.BackgroundR, sp.BackgroundG, sp.BackgroundB };
            if (ImGui::ColorEdit3("##splashbg", bg))
            {
                sp.BackgroundR = bg[0];
                sp.BackgroundG = bg[1];
                sp.BackgroundB = bg[2];
                m_Dirty = true;
            }
            UI::EndProperty();
            UI::BeginProperty("Background Image", "Covers the whole screen behind the logos (empty: the color)");
            if (AssetUI::AssetSlot("##splashbgimage", "Sprite", ObjectPicker::ImageExtensions(), sp.BackgroundImage))
                m_Dirty = true;
            UI::EndProperty();

            ImGui::EndDisabled();
        }

        UI::SubHeader("Other Settings");
        // The same list as Build Settings
        static const char* apis[] = { "Auto", "OpenGL", "Vulkan", "Direct3D11", "Direct3D12", "Metal", "WebGPU" };
        int api = 0;
        for (int i = 0; i < 7; ++i)
            if (p.GraphicsAPI == apis[i])
                api = i;
        if (UI::Combo("Graphics API", api, apis, 7,
                      "Desktop builds and the editor (restart required). Auto = Direct3D 11 on Windows, Metal on macOS, OpenGL on "
                      "Linux and FreeBSD. WebGPU on the desktop needs a WebGPU implementation next to the game (libwebgpu_dawn or "
                      "libwgpu_native; otherwise OpenGL is used). Android, Automotive and QNX always use OpenGL ES 3; Web uses its own setting below."))
        {
            p.GraphicsAPI = apis[api];
            m_Dirty = true;
        }

        UI::SubHeader("Platform Settings");
        DrawPlatformSettings();
    }

    // Platform tabs (Unity Player Settings): every platform's own settings and how it is built. No consoles.
    namespace
    {
        namespace fs = std::filesystem;
        // Player Settings > Android > Create Keystore (Unity's Keystore Manager): an RSA 2048 release key with the JDK
        // keytool. The password is not written to disk or the command line (keytool -storepass:env); the created file and
        // alias are written into the settings
        bool DrawCreateKeystorePopup(AndroidPlayerSettings& a)
        {
            static char path[512] = "Android/release.keystore", alias[128] = "release", pass[128] = "", pass2[128] = "", owner[256] = "";
            static int years = 25;
            static std::string message;
            bool changed = false;
            if (!ImGui::BeginPopupModal("Create Keystore##android", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
                return false;
            ImGui::TextUnformatted("New release keystore (keep it and its password safe: Google Play needs the same key for every update).");
            ImGui::InputText("File (in the project)", path, sizeof(path));
            ImGui::InputText("Key alias", alias, sizeof(alias));
            ImGui::InputText("Password", pass, sizeof(pass), ImGuiInputTextFlags_Password);
            ImGui::InputText("Confirm password", pass2, sizeof(pass2), ImGuiInputTextFlags_Password);
            ImGui::InputText("Name or company", owner, sizeof(owner));
            ImGui::SliderInt("Valid for (years)", &years, 1, 100);
            if (!message.empty())
                ImGui::TextWrapped("%s", message.c_str());
            if (ImGui::Button("Create"))
            {
                if (std::strcmp(pass, pass2) != 0)
                    message = "The passwords do not match.";
                else if (AndroidSigning::CreateKeystore(Project::GetActiveProjectDirectory() / path, alias, pass, owner, years, message))
                {
                    a.Keystore = path;
                    a.KeyAlias = alias;
                    changed = true;
                    message.clear();
                    ImGui::CloseCurrentPopup();
                }
                std::memset(pass, 0, sizeof(pass));
                std::memset(pass2, 0, sizeof(pass2));
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                message.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
            return changed;
        }
    }

    void ProjectSettingsPanel::DrawPlatformSettings()
    {
        auto& config = Project::GetActive()->GetConfig();
        auto& p = config.Player;
        // ID suggestion: the same as the one the build uses (com.<company>.<product>)
        const std::string suggestedId = BuildPipeline::DefaultIdentifier(config);
        auto status = [](const char* platform) {
            for (const auto& info : BuildPipeline::Platforms())
                if (std::strcmp(info.Name, platform) == 0)
                {
                    const bool buildable = BuildPipeline::CanBuild(platform);
                    const bool notYet = std::strncmp(info.Status, "Not buildable", 13) == 0;
                    UI::InfoBox(info.Status, notYet ? UI::InfoType::Warning : buildable ? UI::InfoType::Success : UI::InfoType::Info);
                }
        };
        auto idField = [&](const char* label, std::string& value) {
            const std::string tip = "Reverse-DNS identifier. Empty: " + suggestedId;
            m_Dirty |= UI::InputText(label, value, tip.c_str());
            if (value.empty())
                UI::Text("Used", "%s", suggestedId.c_str());
        };
        if (!ImGui::BeginTabBar("##platformTabs", ImGuiTabBarFlags_FittingPolicyScroll))
            return;
        // In a narrow panel (docked in the right slot) the tabs are icons only: all fit on one line, the name in the
        // tooltip (as in Unity)
        const char* names[] = { "Windows", "macOS", "Linux", "FreeBSD", "Android", "iOS", "Web", "QNX" };
        float fullWidth = 0.0f;
        for (const char* n : names)
            fullWidth += ImGui::CalcTextSize(n).x + ImGui::GetFontSize() * 1.6f + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemInnerSpacing.x;
        const bool iconsOnly = fullWidth > ImGui::GetContentRegionAvail().x;
        auto tab = [&](const char* icon, const char* name) {
            const std::string label = std::string(icon) + (iconsOnly ? std::string() : std::string(" ") + name) + "###tab" + name;
            const bool open = ImGui::BeginTabItem(label.c_str());
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("%s", name);
            return open;
        };
        if (tab(ICON_FA_DESKTOP, "Windows"))
        {
            status("Windows");
            UI::Text("Graphics", "%s", p.GraphicsAPI == "Auto" ? "Auto (Direct3D 11)" : p.GraphicsAPI.c_str());
            ImGui::TextDisabled("Uses the identity, icon, resolution and presentation settings above.");
            ImGui::EndTabItem();
        }
        if (tab(ICON_FA_LAPTOP, "macOS"))
        {
            status("macOS");
            auto& m = p.Mac;
            idField("Bundle Identifier", m.BundleIdentifier);
            m_Dirty |= UI::InputText("Build Number", m.BuildNumber, "CFBundleVersion: increase it for every upload.");
            m_Dirty |= UI::InputText("Minimum macOS", m.MinimumVersion, "LSMinimumSystemVersion, e.g. 11.0 (Big Sur, first Apple Silicon release).");
            static const char* cats[] = { "public.app-category.games", "public.app-category.action-games", "public.app-category.adventure-games",
                                          "public.app-category.puzzle-games", "public.app-category.racing-games",
                                          "public.app-category.simulation-games", "public.app-category.strategy-games",
                                          "public.app-category.education", "public.app-category.entertainment" };
            int cat = 0;
            for (int i = 0; i < 9; ++i)
                if (m.Category == cats[i])
                    cat = i;
            if (UI::Combo("Category", cat, cats, 9, "LSApplicationCategoryType (Mac App Store and Finder)."))
            {
                m.Category = cats[cat];
                m_Dirty = true;
            }
            m_Dirty |= UI::InputText("Camera Usage", m.CameraUsage, "NSCameraUsageDescription: shown when the game first uses the camera. Empty = no camera.");
            m_Dirty |= UI::InputText("Microphone Usage", m.MicrophoneUsage, "NSMicrophoneUsageDescription: shown when the game first uses the microphone (voice chat).");
            ImGui::EndTabItem();
        }
        static const char* servers[] = { "Auto (Wayland, else X11)", "Wayland", "X11" };
        if (tab(ICON_FA_TERMINAL, "Linux"))
        {
            status("Linux");
            m_Dirty |= UI::Combo("Display Server", p.Linux.DisplayServer, servers, 3,
                                 "Window system of the built game. The CQ_DISPLAY_SERVER environment variable (wayland / x11) overrides it.");
            ImGui::Spacing();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("Steam Deck: the Linux build runs at 1280x800 borderless with Deck button glyphs and the on-screen keyboard.");
            ImGui::TextDisabled("Automotive Grade Linux: Wayland-only Yocto build (Tools/AGL/meta-conqueror).");
            ImGui::TextDisabled("Linux ARM64 (Raspberry Pi 4 / 5, ARM laptops) uses these settings.");
            ImGui::PopTextWrapPos();
            ImGui::EndTabItem();
        }
        if (tab(ICON_FA_SERVER, "FreeBSD"))
        {
            status("FreeBSD");
            m_Dirty |= UI::Combo("Display Server", p.BSD.DisplayServer, servers, 3,
                                 "Window system of the built game. The CQ_DISPLAY_SERVER environment variable (wayland / x11) overrides it.");
            ImGui::EndTabItem();
        }
        if (tab(ICON_FA_MOBILE_SCREEN, "Android"))
        {
            status("Android");
            auto& a = p.Android;
            idField("Package Name", a.PackageName);
            m_Dirty |= UI::DragInt("Version Code", a.VersionCode, 1.0f, 1, 2100000000, "Must grow with every Play Store upload. The version name is the Version above.");
            static const char* orient[] = { "Landscape (auto rotate)", "Landscape", "Portrait (auto rotate)", "Portrait", "Any" };
            m_Dirty |= UI::Combo("Orientation", a.Orientation, orient, 5);
            UI::BeginProperty("Target Architectures", "ARM64: phones, tablets, cars. x86-64: emulator and Chromebooks. At least one is built.");
            bool arm = a.ARM64, x64 = a.X86_64;
            if (ImGui::Checkbox("ARM64", &arm) && (arm || x64)) { a.ARM64 = arm; m_Dirty = true; }
            ImGui::SameLine();
            if (ImGui::Checkbox("x86-64", &x64) && (arm || x64)) { a.X86_64 = x64; m_Dirty = true; }
            UI::EndProperty();
            UI::Text("Minimum API Level", "26 (Android 8.0)");
            UI::Text("Target API Level", "36 (Automotive: 34)");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("Android Automotive, Android TV, ChromeOS, Meta Quest and Android XR builds use these settings "
                                "(Meta Quest / Android XR: ARM64 only, the game starts in VR with the bundled OpenXR loader).");
            ImGui::PopTextWrapPos();
            UI::SubHeader("Publishing (signing)");
            m_Dirty |= UI::InputText("Keystore", a.Keystore, "Release keystore (.jks / .keystore). Empty: the debug key in ~/.android/debug.keystore.");
            m_Dirty |= UI::InputText("Key Alias", a.KeyAlias, "Key inside the keystore. Empty: androiddebugkey.");
            UI::InfoBox("The keystore password is never saved in the project: set CQ_ANDROID_KEYSTORE_PASS before building with a release key.",
                        UI::InfoType::Info);
            // Keystore Manager (as in Unity): creates a new release key (the JDK's keytool; the password is in the environment only
            // for this operation)
            if (ImGui::Button(ICON_FA_KEY "  Create Keystore..."))
                ImGui::OpenPopup("Create Keystore##android");
            m_Dirty |= DrawCreateKeystorePopup(a);
            m_Dirty |= UI::Checkbox("Build App Bundle (Google Play)", a.AppBundle,
                                    "Builds an .aab for the Play Store (signed with the keystore above) instead of an .apk. Build And Run always makes an .apk.");
            ImGui::EndTabItem();
        }
        if (tab(ICON_FA_TABLET_SCREEN_BUTTON, "iOS"))
        {
            status("iOS");
            auto& i = p.IOS;
            idField("Bundle Identifier", i.BundleIdentifier);
            m_Dirty |= UI::InputText("Build Number", i.BuildNumber, "CFBundleVersion: increase it for every TestFlight / App Store upload.");
            static const char* devices[] = { "iPhone + iPad", "iPhone only", "iPad only" };
            m_Dirty |= UI::Combo("Target Device", i.TargetDevice, devices, 3);
            m_Dirty |= UI::InputText("Minimum iOS", i.MinimumVersion, "Deployment target, e.g. 15.0.");
            static const char* orient[] = { "Landscape", "Portrait", "Any" };
            m_Dirty |= UI::Combo("Orientation", i.Orientation, orient, 3);
            m_Dirty |= UI::InputText("Signing Team ID", i.TeamID, "Apple Developer team (10 characters).");
            m_Dirty |= UI::InputText("Camera Usage", i.CameraUsage, "NSCameraUsageDescription: required for AR and camera features.");
            m_Dirty |= UI::Checkbox("Requires ARKit", i.RequiresARKit, "Only devices with ARKit can install the game (Augmented Reality template).");
            m_Dirty |= UI::Checkbox("Hide Status Bar", i.StatusBarHidden);
            if (i.RequiresARKit && i.CameraUsage.empty())
                UI::InfoBox("ARKit needs a Camera Usage text.", UI::InfoType::Warning);
            ImGui::EndTabItem();
        }
        if (tab(ICON_FA_GLOBE, "Web"))
        {
            status("Web");
            auto& w = p.Web;
            static const char* gapis[] = { "WebGL 2", "WebGPU" };
            m_Dirty |= UI::Combo("Graphics API", w.GraphicsAPI, gapis, 2, "WebGL 2 runs in every current browser; WebGPU needs Chrome / Edge 113+, Safari 26+ "
                                 "or Firefox 141+ (browsers without WebGPU fall back to WebGL 2). The WebGPU web player is built when the engine "
                                 "has a Dawn source tree (CQ_DAWN_DIR, Tools/WebGPU/fetch-dawn.sh).");
            static const char* templates[] = { "Default (title and fullscreen button)", "Minimal (canvas only)", "Fullscreen" };
            m_Dirty |= UI::Combo("Page Template", w.Template, templates, 3);
            static const char* comp[] = { "Disabled", "Gzip", "Brotli" };
            m_Dirty |= UI::Combo("Compression", w.Compression, comp, 3, "Brotli is smallest; the web server must send Content-Encoding for it.");
            m_Dirty |= UI::DragInt("Initial Memory", w.MemoryMB, 1.0f, 32, 4096, "Starting WebAssembly heap in MB (it grows when needed).");
            m_Dirty |= UI::Checkbox("Multithreading", w.Threads, "Uses SharedArrayBuffer: the page must be served with COOP / COEP headers.");
            m_Dirty |= UI::Checkbox("Data Caching", w.DataCaching, "Keeps the game data in the browser (IndexedDB) so the second start is fast.");
            ImGui::EndTabItem();
        }
        if (tab(ICON_FA_GAUGE_HIGH, "QNX"))
        {
            status("QNX");
            auto& q = p.QNX;
            static const char* sdps[] = { "SDP 7.1", "SDP 8.0" };
            m_Dirty |= UI::Combo("QNX SDP", q.SDP, sdps, 2);
            static const char* archs[] = { "aarch64le", "x86_64" };
            m_Dirty |= UI::Combo("Architecture", q.Architecture, archs, 2, "Passed to the toolchain as CQ_QNX_ARCH.");
            m_Dirty |= UI::Checkbox("Fill Display", q.FillDisplay, "Off: the window uses the Default Width / Height above (CQ_QNX_WINDOWED=1).");
            m_Dirty |= UI::InputText("Screen App ID", q.ScreenAppID, "QNX Screen window id string (CQ_APP_ID).");
            const std::string cmd = std::string("cmake -S . -B build-qnx -G Ninja -DCMAKE_TOOLCHAIN_FILE=Tools/QNX/qnx.toolchain.cmake -DCQ_QNX_ARCH=") + archs[std::clamp(q.Architecture, 0, 1)];
            ImGui::Spacing();
            ImGui::TextDisabled("Player build (QNX SDP environment loaded):");
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(cmd.c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::SmallButton(ICON_FA_COPY " Copy command"))
                ImGui::SetClipboardText(cmd.c_str());
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    void ProjectSettingsPanel::DrawQuality()
    {
        auto& q = ProjectSettings::Quality();
        static const char* levels[] = { "Low", "Medium", "High", "Ultra", "Custom" };
        if (UI::Combo("Quality Level", q.Level, levels, 5, "Applies right away in the editor and is used by the built game."))
        {
            if (q.Level == (int)QualityLevel::Custom)
                q.Custom = QualitySettings::GetPreset();
            ProjectSettings::Apply();
            m_Dirty = true;
        }
        // If a value changes on a preset level it switches to Custom (the values are copied)
        QualityPreset preset = QualitySettings::GetPreset();
        bool changed = false;
        UI::SubHeader("Rendering");
        static const char* msaa[] = { "Disabled", "2x", "4x", "8x" };
        int msaaIndex = preset.AntiAliasing >= 8 ? 3 : preset.AntiAliasing >= 4 ? 2 : preset.AntiAliasing >= 2 ? 1 : 0;
        if (UI::Combo("Anti Aliasing (MSAA)", msaaIndex, msaa, 4))
        {
            preset.AntiAliasing = msaaIndex == 0 ? 1 : 1 << msaaIndex;
            changed = true;
        }
        changed |= UI::Checkbox("Ambient Occlusion", preset.EnableSSAO);
        changed |= UI::Checkbox("Bloom", preset.EnableBloom);
        changed |= UI::DragInt("Anisotropic Filtering", preset.AnisotropicFiltering, 1.0f, 1, 16, "Applies to textures loaded after the change.");
        changed |= UI::DragFloat("LOD Bias", preset.LODBias, 0.01f, 0.1f, 8.0f, "%.2f", "Higher keeps detailed LOD levels farther away.");
        changed |= UI::DragInt("Particle Budget", preset.MaxParticles, 10.0f, 1, 100000, "Upper limit of particles per system.");
        UI::SubHeader("Shadows (upper limits)");
        static const char* res[] = { "512", "1024", "2048", "4096" };
        int resIndex = preset.ShadowResolution >= 4096 ? 3 : preset.ShadowResolution >= 2048 ? 2 : preset.ShadowResolution >= 1024 ? 1 : 0;
        if (UI::Combo("Shadow Resolution", resIndex, res, 4))
        {
            preset.ShadowResolution = 512 << resIndex;
            changed = true;
        }
        changed |= UI::DragInt("Shadow Cascades", preset.ShadowCascades, 0.1f, 1, 4);
        changed |= UI::DragFloat("Shadow Distance", preset.ShadowDistance, 1.0f, 1.0f, 10000.0f, "%.0f m");
        if (changed)
        {
            q.Level = (int)QualityLevel::Custom;
            q.Custom = preset;
            ProjectSettings::Apply();
            m_Dirty = true;
        }
        UI::SubHeader("Frame Rate");
        m_Dirty |= UI::DragInt("Target Frame Rate", q.TargetFrameRate, 1.0f, 0, 1000, "0 = unlimited (limited by VSync).");

        // Unity Quality > Textures > Mipmap Streaming: only the textures with "Streaming Mipmaps" on (a texture import
        // setting)
        UI::SubHeader("Texture Streaming");
        auto& ts = q.Streaming;
        m_Dirty |= UI::Checkbox("Texture Streaming", ts.Enabled,
                                "Textures with Streaming Mipmaps (import settings) load only the mip levels the cameras need.");
        ImGui::BeginDisabled(!ts.Enabled);
        m_Dirty |= UI::Checkbox("Add All Cameras", ts.AddAllCameras, "Off: only cameras with a Streaming Controller request textures.");
        m_Dirty |= UI::DragFloat("Memory Budget", ts.MemoryBudgetMB, 4.0f, 1.0f, 65536.0f, "%.0f MB",
                                 "All textures together. Above it, low priority streamed textures drop mip levels first.");
        m_Dirty |= UI::DragInt("Renderers Per Frame", ts.RenderersPerFrame, 4.0f, 1, 1 << 20, "Mesh Renderers checked every frame.");
        m_Dirty |= UI::SliderInt("Max Level Reduction", ts.MaxLevelReduction, 0, 7,
                                 "Mip levels a texture may drop; textures also load at this level first.");
        m_Dirty |= UI::DragInt("Max IO Requests", ts.MaxIORequests, 4.0f, 1, 1 << 16, "Texture loads waiting at the same time.");
        ImGui::EndDisabled();
        const TextureStreaming::Stats st = TextureStreaming::GetStats();
        UI::Text("Streamed Textures", "%d (%.1f MB, wanted %.1f MB)", st.StreamingTextures, st.StreamingMB, st.DesiredMB);
        UI::Text("All Textures", "%.1f MB of %.0f MB%s", st.TotalMB, st.BudgetMB, st.PendingLoads > 0 ? ", loading" : "");
    }

    void ProjectSettingsPanel::DrawGraphics()
    {
        auto& g = ProjectSettings::Graphics();
        UI::SubHeader("New Scene Defaults");
        static const char* tonemappers[] = { "None", "Neutral", "ACES", "AgX", "Reinhard" };
        m_Dirty |= UI::Combo("Tonemapper", g.DefaultTonemapper, tonemappers, 5);
        static const char* skies[] = { "Procedural Sky", "Solid Color" };
        m_Dirty |= UI::Combo("Background", g.DefaultSky, skies, 2);
        UI::SubHeader("Preloaded Shaders");
        ImGui::TextDisabled("Shader Variant Collections compiled when the game starts (no hitch on first use).");
        int removeAt = -1;
        for (int i = 0; i < (int)g.PreloadedShaders.size(); ++i)
        {
            ImGui::PushID(i);
            ImGui::BulletText("%s", g.PreloadedShaders[(size_t)i].c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton(ICON_FA_XMARK)) removeAt = i;
            ImGui::PopID();
        }
        if (removeAt >= 0) { g.PreloadedShaders.erase(g.PreloadedShaders.begin() + removeAt); m_Dirty = true; }
        {
            std::string add;
            UI::BeginProperty("Add Collection");
            if (Editor::AssetUI::AssetSlot("preload", "Shader Variant Collection", { ".cqshadervariants" }, add) && !add.empty() &&
                std::find(g.PreloadedShaders.begin(), g.PreloadedShaders.end(), add) == g.PreloadedShaders.end())
            {
                g.PreloadedShaders.push_back(add);
                m_Dirty = true;
            }
            UI::EndProperty();
        }
        UI::InfoBox("Per-scene rendering (sky, fog, shadows, post processing) is edited in the Lighting window.", UI::InfoType::Info);
    }

    void ProjectSettingsPanel::DrawAudio()
    {
        auto& a = ProjectSettings::Audio();
        bool changed = false;
        changed |= UI::SliderFloat("Global Volume", a.GlobalVolume, 0.0f, 2.0f);
        changed |= UI::DragFloat("Doppler Factor", a.DopplerFactor, 0.01f, 0.0f, 10.0f, "%.2f", "Multiplies the Doppler effect of every 3D sound.");
        changed |= UI::DragFloat("Volume Rolloff Scale", a.RolloffScale, 0.01f, 0.0f, 10.0f, "%.2f", "Multiplies how fast 3D sounds fade with distance.");
        changed |= UI::Checkbox("Disable Audio", a.DisableAudio, "Mutes the engine (dedicated servers, tests).");
        if (changed)
        {
            ProjectSettings::Apply();
            m_Dirty = true;
        }
    }

    void ProjectSettingsPanel::DrawInput()
    {
        // Project-wide Actions (Unity 6): the scripts' general action queries are read from this Input Actions
        // asset
        UI::SubHeader("Project-wide Actions");
        {
            std::string& projectWide = ProjectSettings::ProjectWideActions();
            std::string picked;
            UI::BeginProperty("Actions Asset", "An Input Actions asset (.cqinputactions). InputGetAction, InputActionVector, InputActionPhase ... read it\n"
                                               "in every map (\"Jump\" or \"Player/Jump\"), with the keyboard, mouse and every gamepad.");
            {
                // A Unity object field: the name (click: select in the Content Browser, drag and drop an Input Actions
                // file) + the ◎ picker
                const std::string shown = projectWide.empty() ? std::string("None (Input Actions)")
                                                               : std::filesystem::path(projectWide).filename().string();
                ImGui::Button((std::string(ICON_FA_GAMEPAD "  ") + shown + "##pwName").c_str(),
                              ImVec2(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x, 0.0f));
                if (ImGui::IsItemClicked() && !projectWide.empty())
                    EditorState::Get().SelectAsset(AssetUI::Resolve(projectWide).string());
                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                    {
                        const std::filesystem::path dropped((const char*)p->Data);
                        if (dropped.extension() == InputActionAssets::Extension)
                        {
                            projectWide = AssetUI::ToProjectRelative(dropped);
                            ProjectSettings::Apply();
                            m_Dirty = true;
                        }
                    }
                    ImGui::EndDragDropTarget();
                }
                ImGui::SameLine();
                if (ObjectPicker::Button("##projectWideActions", "Input Actions", { InputActionAssets::Extension }, projectWide, picked))
                {
                    projectWide = picked.empty() ? std::string() : AssetUI::ToProjectRelative(picked);
                    ProjectSettings::Apply();
                    m_Dirty = true;
                }
            }
            UI::EndProperty();
            if (projectWide.empty())
            {
                if (ImGui::Button(ICON_FA_PLUS " Create Project-wide Actions", ImVec2(-1, 0)) && Project::GetActive())
                {
                    namespace fs = std::filesystem;
                    const fs::path dir = Project::GetActiveProjectDirectory() / "Assets";
                    fs::path target = dir / (std::string("Input Actions") + InputActionAssets::Extension);
                    for (int i = 1; fs::exists(target); ++i)
                        target = dir / ("Input Actions " + std::to_string(i) + InputActionAssets::Extension);
                    if (InputActionAssets::CreateDefault(target.string()))
                    {
                        projectWide = AssetUI::ToProjectRelative(target);
                        ProjectSettings::Apply();
                        m_Dirty = true;
                    }
                }
            }
            else
            {
                UI::InfoBox("Global action queries read this asset first; actions it does not have fall back to the input map below.", UI::InfoType::Info);
                if (ImGui::Button(ICON_FA_PEN_TO_SQUARE " Edit", ImVec2(ImGui::GetContentRegionAvail().x * 0.5f - 4.0f, 0)) && InspectorPanel::s_OpenInputActions)
                    InspectorPanel::s_OpenInputActions(AssetUI::Resolve(projectWide).string());
                ImGui::SameLine();
                if (ImGui::Button(ICON_FA_XMARK " Remove", ImVec2(-1, 0)))
                {
                    projectWide.clear();
                    ProjectSettings::Apply();
                    m_Dirty = true;
                }
            }
        }
        UI::SubHeader("Input Map");
        auto names = Input::GetContextNames();
        if (ProjectSettings::CustomInput())
            UI::InfoBox("This project uses its own input map (saved in the project file).", UI::InfoType::Info);
        else
            UI::InfoBox("This project uses the engine's default input map. Any change makes a project copy.", UI::InfoType::Info);
        if (ProjectSettings::CustomInput() && ImGui::Button(ICON_FA_ROTATE_LEFT " Reset To Engine Defaults"))
        {
            Input::ClearContexts();
            Input::LoadConfig(FileSystem::ResolveResourcePath("Engine/src/Core/Input/default.cqinput"));
            ProjectSettings::CustomInput() = false;
            m_Dirty = true;
            return;
        }
        if (m_InputContext.empty() || std::find(names.begin(), names.end(), m_InputContext) == names.end())
            m_InputContext = names.empty() ? std::string() : names.front();

        UI::BeginProperty("Action Map");
        if (ImGui::BeginCombo("##inputctx", m_InputContext.c_str()))
        {
            for (auto& n : names)
                if (ImGui::Selectable(n.c_str(), n == m_InputContext))
                    m_InputContext = n;
            ImGui::EndCombo();
        }
        UI::EndProperty();
        UI::BeginProperty("New Action Map");
        ImGui::SetNextItemWidth(-70.0f);
        ImGui::InputTextWithHint("##newctx", "name", m_NewInputName, sizeof(m_NewInputName));
        ImGui::SameLine();
        if (ImGui::Button("Add##addctx", ImVec2(-1, 0)) && m_NewInputName[0])
        {
            Input::CreateContext(m_NewInputName);
            m_InputContext = m_NewInputName;
            m_NewInputName[0] = 0;
            ProjectSettings::CustomInput() = true;
            m_Dirty = true;
        }
        UI::EndProperty();

        InputContext* ctx = Input::GetContextMutable(m_InputContext);
        if (!ctx)
            return;
        UI::SubHeader("Actions");
        std::vector<std::string> actions;
        for (auto& [n, a] : ctx->Actions)
            actions.push_back(n);
        std::sort(actions.begin(), actions.end());
        bool changed = false;
        std::string removeAction;
        for (const auto& name : actions)
        {
            InputAction& a = ctx->Actions[name];
            ImGui::PushID(name.c_str());
            const bool open = ImGui::TreeNodeEx("##action", ImGuiTreeNodeFlags_SpanAvailWidth, "%s", name.c_str());
            ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
            if (ImGui::SmallButton(ICON_FA_TRASH_CAN))
                removeAction = name;
            if (open)
            {
                // Keys
                for (size_t k = 0; k < a.Keys.size(); ++k)
                {
                    ImGui::PushID((int)k);
                    UI::BeginProperty(k == 0 ? "Keys" : "");
                    ImGui::TextUnformatted(Input::GetKeyName(a.Keys[k]).c_str());
                    ImGui::SameLine();
                    if (ImGui::SmallButton(ICON_FA_XMARK))
                    {
                        a.Keys.erase(a.Keys.begin() + (long)k);
                        changed = true;
                    }
                    UI::EndProperty();
                    ImGui::PopID();
                }
                UI::BeginProperty(a.Keys.empty() ? "Keys" : "");
                const bool listening = m_ListenAction == m_InputContext + "/" + name;
                if (ImGui::Button(listening ? "Press a key... (Esc cancels)" : ICON_FA_PLUS " Add Key", ImVec2(-1, 0)))
                    m_ListenAction = listening ? std::string() : m_InputContext + "/" + name;
                if (listening)
                    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key)
                        if (ImGui::IsKeyPressed((ImGuiKey)key, false))
                        {
                            if (key != ImGuiKey_Escape)
                            {
                                int code = GameInput::KeyCodeFromImGuiKey(key);
                                if (code >= 0 && std::find(a.Keys.begin(), a.Keys.end(), (KeyCode)code) == a.Keys.end())
                                {
                                    a.Keys.push_back((KeyCode)code);
                                    changed = true;
                                }
                            }
                            m_ListenAction.clear();
                            break;
                        }
                UI::EndProperty();
                // Gamepad
                static const char* buttons[] = { "A", "B", "X", "Y", "LB", "RB", "Back", "Start", "Guide", "L-Stick", "R-Stick", "D-Up", "D-Right", "D-Down", "D-Left" };
                for (size_t b = 0; b < a.GamepadButtons.size(); ++b)
                {
                    ImGui::PushID(100 + (int)b);
                    int btn = std::clamp(a.GamepadButtons[b], 0, 14);
                    if (UI::Combo(b == 0 ? "Gamepad Buttons" : "", btn, buttons, 15)) { a.GamepadButtons[b] = btn; changed = true; }
                    ImGui::PopID();
                }
                static const char* axes[] = { "Left Stick X", "Left Stick Y", "Right Stick X", "Right Stick Y", "Left Trigger", "Right Trigger" };
                for (size_t x = 0; x < a.GamepadAxes.size(); ++x)
                {
                    ImGui::PushID(200 + (int)x);
                    int axis = std::clamp(a.GamepadAxes[x], 0, 5);
                    if (UI::Combo(x == 0 ? "Gamepad Axes" : "", axis, axes, 6)) { a.GamepadAxes[x] = axis; changed = true; }
                    ImGui::PopID();
                }
                UI::BeginProperty("");
                if (ImGui::Button(ICON_FA_GAMEPAD " + Button"))
                {
                    a.GamepadButtons.push_back(0);
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button(ICON_FA_GAMEPAD " + Axis"))
                {
                    a.GamepadAxes.push_back(0);
                    a.Type = InputActionType::Axis1D;
                    changed = true;
                }
                UI::EndProperty();
                changed |= UI::DragFloat("Dead Zone", a.DeadZone, 0.01f, 0.0f, 0.95f);
                changed |= UI::DragFloat("Scale", a.Scale, 0.01f, -10.0f, 10.0f, "%.2f", "Multiplies the value (-1 inverts an axis).");
                changed |= UI::DragFloat("Hold Time", a.RequiredHoldTime, 0.01f, 0.0f, 10.0f, "%.2f s", "The action triggers after being held this long.");
                changed |= UI::DragInt("Player Index", a.PlayerIndex, 0.1f, 0, 15, "0 = any player; otherwise only that Player Input reads it.");
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        if (!removeAction.empty())
        {
            ctx->Actions.erase(removeAction);
            changed = true;
        }
        UI::BeginProperty("New Action");
        ImGui::SetNextItemWidth(-70.0f);
        ImGui::InputTextWithHint("##newaction", "e.g. Jump, Fire, Move", m_NewActionName, sizeof(m_NewActionName));
        ImGui::SameLine();
        if (ImGui::Button("Add##addaction", ImVec2(-1, 0)) && m_NewActionName[0] && !ctx->Actions.count(m_NewActionName))
        {
            InputAction a;
            a.Name = m_NewActionName;
            ctx->Actions[a.Name] = a;
            m_NewActionName[0] = 0;
            changed = true;
        }
        UI::EndProperty();
        if (changed)
        {
            ProjectSettings::CustomInput() = true;
            m_Dirty = true;
        }
    }

    void ProjectSettingsPanel::DrawNavigation()
    {
        auto& nav = ProjectSettings::Navigation();
        UI::SubHeader("Areas");
        UI::InfoBox("Agents prefer cheap areas: a path through an area with cost 3 is used only when it saves 3x the distance. "
                    "Not Walkable is never crossed.", UI::InfoType::Info);
        bool changed = false;
        for (int i = 0; i < 32; ++i)
        {
            auto& area = nav.Areas[(size_t)i];
            if (i >= 8 && area.Name.empty() && area.Cost == 1.0f)
                continue;
            ImGui::PushID(i);
            char label[32];
            std::snprintf(label, sizeof(label), "Area %d", i);
            UI::BeginProperty(label);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
            if (i <= 2)
                ImGui::TextUnformatted(area.Name.c_str());
            else
            {
                char buf[64] = {};
                std::strncpy(buf, area.Name.c_str(), sizeof(buf) - 1);
                if (ImGui::InputTextWithHint("##name", "unused", buf, sizeof(buf)))
                {
                    area.Name = buf;
                    changed = true;
                }
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            if (i == NavArea_NotWalkable)
                ImGui::TextDisabled("-");
            else
                changed |= ImGui::DragFloat("##cost", &area.Cost, 0.05f, 0.01f, 1000.0f, "cost %.2f");
            UI::EndProperty();
            ImGui::PopID();
        }
        if (changed)
            m_Dirty = true;
        UI::SubHeader("Bake");
        UI::InfoBox("Agent radius, height, max slope and step height are set on the NavMesh Surface component.", UI::InfoType::Info);
        if (m_Context && ImGui::Button(ICON_FA_MAP " Bake NavMesh", ImVec2(-1, 0)))
            NavAgents::Bake(*m_Context);
        if (m_Context)
            UI::Text("Baked Cells", "%zu", m_Context->GetNavMesh().GetCellCount());
    }

    void ProjectSettingsPanel::DrawEditorSettings()
    {
        auto& e = ProjectSettings::Editor();
        static const char* modes[] = { "3D", "2D" };
        m_Dirty |= UI::Combo("Default Behavior Mode", e.DefaultBehaviorMode, modes, 2,
                             "New scenes start in this mode: 2D uses an orthographic camera and the 2D Scene view.");
        m_Dirty |= UI::Checkbox("New Scene: Camera + Light", e.NewSceneWithCameraAndLight, "File > New Scene adds a Main Camera (and a Directional Light in 3D).");
        m_Dirty |= UI::DragInt("Auto Save (minutes)", e.AutoSaveMinutes, 0.1f, 0, 120, "Saves the open scene when it has unsaved changes (0 = off).");
        m_Dirty |= UI::InputText("External Script Editor", e.ExternalScriptEditor,
                                 "Command that opens scripts, e.g. code, kate, gedit, notepad++ (empty = built-in code editor).");
    }

    void ProjectSettingsPanel::DrawScriptOrder()
    {
        auto& order = ProjectSettings::ScriptOrder();
        UI::InfoBox("Scripts with a lower number run first (Start, Update, LateUpdate, FixedUpdate). Unlisted scripts use 0.", UI::InfoType::Info);
        bool changed = false;
        int remove = -1;
        for (size_t i = 0; i < order.size(); ++i)
        {
            ImGui::PushID((int)i);
            UI::BeginProperty(order[i].ClassName.c_str());
            ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - 6.0f);
            changed |= ImGui::DragInt("##order", &order[i].Order, 1.0f, -10000, 10000);
            ImGui::SameLine();
            if (ImGui::Button(ICON_FA_TRASH_CAN, ImVec2(ImGui::GetFrameHeight(), 0)))
                remove = (int)i;
            UI::EndProperty();
            ImGui::PopID();
        }
        if (remove >= 0)
        {
            order.erase(order.begin() + remove);
            changed = true;
        }
        UI::BeginProperty("Add Script");
        ImGui::SetNextItemWidth(-70.0f);
        ImGui::InputTextWithHint("##addscript", "class name", m_NewScriptOrder, sizeof(m_NewScriptOrder));
        ImGui::SameLine();
        if (ImGui::Button("Add##addorder", ImVec2(-1, 0)) && m_NewScriptOrder[0])
        {
            const std::string name = m_NewScriptOrder;
            if (std::none_of(order.begin(), order.end(), [&](const ScriptOrderEntry& e) { return e.ClassName == name; }))
            {
                order.push_back({ name, order.empty() ? -100 : order.back().Order + 100 });
                changed = true;
            }
            m_NewScriptOrder[0] = 0;
        }
        UI::EndProperty();
        if (changed)
        {
            std::stable_sort(order.begin(), order.end(), [](const ScriptOrderEntry& a, const ScriptOrderEntry& b) { return a.Order < b.Order; });
            ProjectSettings::InvalidateScriptOrderCache();
            m_Dirty = true;
        }

        // Scripting Define Symbols: go to the C / C++ scripts as -D, the Native Script Module constraints look at
        // them
        UI::SubHeader("Scripting Define Symbols");
        auto& defines = ProjectSettings::ScriptDefines();
        int removeDefine = -1;
        for (size_t i = 0; i < defines.size(); ++i)
        {
            ImGui::PushID(1000 + (int)i);
            UI::BeginProperty(defines[i].c_str());
            if (ImGui::Button(ICON_FA_TRASH_CAN, ImVec2(ImGui::GetFrameHeight(), 0)))
                removeDefine = (int)i;
            UI::EndProperty();
            ImGui::PopID();
        }
        if (removeDefine >= 0)
        {
            defines.erase(defines.begin() + removeDefine);
            m_Dirty = true;
        }
        static char s_NewDefine[96] = {};
        ImGui::SetNextItemWidth(-90.0f);
        ImGui::InputTextWithHint("##adddefine", "SYMBOL_NAME", s_NewDefine, sizeof(s_NewDefine));
        ImGui::SameLine();
        if (ImGui::Button("Add##adddefine", ImVec2(-1, 0)) && s_NewDefine[0])
        {
            if (std::find(defines.begin(), defines.end(), std::string(s_NewDefine)) == defines.end())
                defines.emplace_back(s_NewDefine);
            s_NewDefine[0] = 0;
            m_Dirty = true;
        }
    }
    // Godot Project Settings > Localization (Translations, Remaps, Locale Filter, POT Generation) and Unity Localization's language
    // choice
    void ProjectSettingsPanel::DrawLocalization()
    {
        auto& st = Localization::Settings();
        bool reload = false;
        static const std::vector<std::string> kTranslationExt = { ".csv", ".po" };

        // ---- Translation files
        UI::SubHeader("Translations");
        UI::InfoBox("CSV: first row \"keys,en,tr,...\", then one key and its translations per row (a \"?context\" column is optional).\n"
                    "PO (gettext): one file per language with msgctxt contexts and msgid_plural plural forms.\n"
                    "UI Text, Text Renderer and Dropdown show the translation when their text is a key (Auto Translate);\n"
                    "scripts use Tr(key), TrN(key, plural, n) and SetLocale(locale).");
        int removeAt = -1;
        for (size_t i = 0; i < st.Translations.size(); ++i)
        {
            ImGui::PushID((int)i);
            const std::string name = std::filesystem::path(st.Translations[i]).filename().string();
            UI::BeginProperty(("File " + std::to_string(i + 1)).c_str(), st.Translations[i].c_str());
            const float w = ImGui::GetContentRegionAvail().x - 2.0f * (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
            ImGui::Button((std::string(ICON_FA_LANGUAGE "  ") + name + "##tr").c_str(), ImVec2(w, 0.0f));
            if (ImGui::IsItemClicked())
                EditorState::Get().SelectAsset(AssetUI::Resolve(st.Translations[i]).string());
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                {
                    const std::filesystem::path dropped((const char*)p->Data);
                    if (dropped.extension() == ".csv" || dropped.extension() == ".po")
                    {
                        st.Translations[i] = AssetUI::ToProjectRelative(dropped);
                        reload = true;
                    }
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::SameLine();
            std::string picked;
            if (ObjectPicker::Button("##trPick", "Translation", kTranslationExt, st.Translations[i], picked) && !picked.empty())
            {
                st.Translations[i] = AssetUI::ToProjectRelative(picked);
                reload = true;
            }
            ImGui::SameLine();
            if (ImGui::Button(ICON_FA_XMARK "##trDel", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
                removeAt = (int)i;
            UI::EndProperty();
            ImGui::PopID();
        }
        if (removeAt >= 0)
        {
            st.Translations.erase(st.Translations.begin() + removeAt);
            reload = true;
        }
        {
            // A new row: a file is added by drag and drop or with ◎
            UI::BeginProperty("Add", "Drop a .csv or .po file from the Content Browser here, or pick one.");
            const float w = ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x;
            ImGui::Button(ICON_FA_PLUS "  Add Translation (.csv / .po)##trAdd", ImVec2(w, 0.0f));
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                {
                    const std::filesystem::path dropped((const char*)p->Data);
                    if (dropped.extension() == ".csv" || dropped.extension() == ".po")
                    {
                        st.Translations.push_back(AssetUI::ToProjectRelative(dropped));
                        reload = true;
                    }
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::SameLine();
            std::string picked;
            if (ObjectPicker::Button("##trAddPick", "Translation", kTranslationExt, std::string(), picked) && !picked.empty())
            {
                st.Translations.push_back(AssetUI::ToProjectRelative(picked));
                reload = true;
            }
            UI::EndProperty();
        }

        // ---- Language choice
        UI::SubHeader("Locale");
        const std::vector<std::string> loaded = Localization::GetLoadedLocales();
        auto localeCombo = [&](const char* label, std::string& value, const char* emptyName, const char* tooltip) {
            UI::BeginProperty(label, tooltip);
            ImGui::SetNextItemWidth(-1.0f);
            const std::string preview = value.empty() ? std::string(emptyName) : value;
            bool changed = false;
            if (ImGui::BeginCombo((std::string("##") + label).c_str(), preview.c_str()))
            {
                if (ImGui::Selectable(emptyName, value.empty())) { value.clear(); changed = true; }
                for (const auto& l : loaded)
                    if (ImGui::Selectable(l.c_str(), value == l)) { value = l; changed = true; }
                ImGui::EndCombo();
            }
            UI::EndProperty();
            return changed;
        };
        const std::string systemName = "System Language (" + Localization::SystemLocale() + ")";
        reload |= localeCombo("Locale", st.Locale, systemName.c_str(), "Language of the game. System Language picks the closest translation to the player's language.");
        if (UI::InputText("Fallback", st.Fallback, "Used for keys missing in the chosen language (and when no language matches)."))
            reload = true;
        reload |= localeCombo("Test Locale", st.TestLocale, "None", "Previews a language in the editor and in Play without changing Locale.");
        {
            std::string filter;
            for (size_t i = 0; i < st.LocaleFilter.size(); ++i)
                filter += (i ? ", " : "") + st.LocaleFilter[i];
            if (UI::InputText("Locale Filter", filter, "Comma separated languages the game may use (empty: all loaded languages)."))
            {
                st.LocaleFilter.clear();
                std::string item;
                for (char c : filter + ",")
                {
                    if (c == ',' || c == ' ')
                    {
                        if (!item.empty()) st.LocaleFilter.push_back(item);
                        item.clear();
                    }
                    else
                        item += c;
                }
                reload = true;
            }
        }
        {
            std::string langs;
            for (size_t i = 0; i < loaded.size(); ++i)
                langs += (i ? ", " : "") + loaded[i];
            UI::Text("In Use", "%s (%d keys)", Localization::GetLocale().c_str(), Localization::GetKeyCount());
            UI::Text("Loaded", "%s", langs.empty() ? "none" : langs.c_str());
        }

        // ---- Remaps: another texture / sound / font by language
        UI::SubHeader("Remaps");
        UI::InfoBox("Use another texture, sound or font file in a language (for example a flag image or voice lines).\n"
                    "Applied in the built game and while playing in the editor.");
        static const std::vector<std::string> kRemapExt = { ".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr", ".wav", ".ogg", ".mp3", ".flac", ".ttf", ".otf" };
        int removeRemap = -1;
        for (size_t r = 0; r < st.Remaps.size(); ++r)
        {
            auto& remap = st.Remaps[r];
            ImGui::PushID((int)(1000 + r));
            UI::BeginProperty("Resource", remap.Resource.c_str());
            {
                const float w = ImGui::GetContentRegionAvail().x - 2.0f * (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
                const std::string shown = remap.Resource.empty() ? std::string("None") : std::filesystem::path(remap.Resource).filename().string();
                ImGui::Button((std::string(ICON_FA_FILE "  ") + shown + "##res").c_str(), ImVec2(w, 0.0f));
                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                    {
                        remap.Resource = AssetUI::ToProjectRelative(std::filesystem::path((const char*)p->Data));
                        reload = true;
                    }
                    ImGui::EndDragDropTarget();
                }
                ImGui::SameLine();
                std::string picked;
                if (ObjectPicker::Button("##resPick", "Resource", kRemapExt, remap.Resource, picked))
                {
                    remap.Resource = picked.empty() ? std::string() : AssetUI::ToProjectRelative(picked);
                    reload = true;
                }
                ImGui::SameLine();
                if (ImGui::Button(ICON_FA_XMARK "##resDel", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
                    removeRemap = (int)r;
            }
            UI::EndProperty();
            int removeLocale = -1;
            for (size_t i = 0; i < remap.Locales.size(); ++i)
            {
                auto& [loc, file] = remap.Locales[i];
                ImGui::PushID((int)i);
                UI::BeginProperty("    Locale / File", "Language code (tr, ja, pt_BR ...) and the file used in that language.");
                ImGui::SetNextItemWidth(70.0f);
                char buf[32] = {};
                std::strncpy(buf, loc.c_str(), sizeof(buf) - 1);
                if (ImGui::InputText("##loc", buf, sizeof(buf)))
                {
                    loc = buf;
                    reload = true;
                }
                ImGui::SameLine();
                const float w = ImGui::GetContentRegionAvail().x - 2.0f * (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
                const std::string shown = file.empty() ? std::string("None") : std::filesystem::path(file).filename().string();
                ImGui::Button((shown + "##file").c_str(), ImVec2(w, 0.0f));
                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                    {
                        file = AssetUI::ToProjectRelative(std::filesystem::path((const char*)p->Data));
                        reload = true;
                    }
                    ImGui::EndDragDropTarget();
                }
                ImGui::SameLine();
                std::string picked;
                if (ObjectPicker::Button("##filePick", "Resource", kRemapExt, file, picked))
                {
                    file = picked.empty() ? std::string() : AssetUI::ToProjectRelative(picked);
                    reload = true;
                }
                ImGui::SameLine();
                if (ImGui::Button(ICON_FA_XMARK "##locDel", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
                    removeLocale = (int)i;
                UI::EndProperty();
                ImGui::PopID();
            }
            if (removeLocale >= 0)
            {
                remap.Locales.erase(remap.Locales.begin() + removeLocale);
                reload = true;
            }
            if (ImGui::Button(ICON_FA_PLUS "  Add Locale##addLoc"))
                remap.Locales.push_back({ loaded.empty() ? std::string("tr") : loaded.front(), std::string() });
            ImGui::PopID();
        }
        if (removeRemap >= 0)
        {
            st.Remaps.erase(st.Remaps.begin() + removeRemap);
            reload = true;
        }
        if (ImGui::Button(ICON_FA_PLUS "  Add Remap"))
            st.Remaps.push_back({});

        // ---- Pseudolocalisation (Godot Pseudolocalization)
        UI::SubHeader("Pseudolocalization");
        auto& ps = st.Pseudo;
        bool pseudo = false;
        pseudo |= UI::Checkbox("Enabled", ps.Enabled, "Shows every translated text changed, to find untranslated and overflowing texts.");
        ImGui::BeginDisabled(!ps.Enabled);
        pseudo |= UI::Checkbox("Accents", ps.Accents, "Replaces letters with accented look-alikes (checks font coverage).");
        pseudo |= UI::Checkbox("Double Vowels", ps.DoubleVowels, "Doubles vowels to imitate longer languages.");
        pseudo |= UI::Checkbox("Fake BiDi", ps.FakeBiDi, "Writes texts backwards to imitate right-to-left languages.");
        pseudo |= UI::Checkbox("Override", ps.Override, "Replaces every letter with '*' so texts that skip translation stand out.");
        pseudo |= UI::DragFloat("Expansion Ratio", ps.ExpansionRatio, 0.01f, 0.0f, 10.0f, "%.2f", "Makes texts this much longer (0.3 = 30 %) to find texts that overflow.");
        pseudo |= UI::InputText("Prefix", ps.Prefix, "Added before every text (shows where a text is cut).");
        pseudo |= UI::InputText("Suffix", ps.Suffix, "Added after every text.");
        pseudo |= UI::Checkbox("Skip Placeholders", ps.SkipPlaceholders, "Leaves %s, %d and {0} style placeholders unchanged.");
        ImGui::EndDisabled();
        if (pseudo)
        {
            Localization::PseudolocalizationChanged();
            m_Dirty = true;
        }

        // ---- POT generation (Godot POT Generation)
        UI::SubHeader("POT Generation");
        UI::InfoBox("Writes a translation template (.pot) with every text to translate: UI Text, Text Renderer and Dropdown options\n"
                    "in scenes and prefabs, and Tr / TrN calls in scripts. Translators make one .po file per language from it.");
        static std::string s_POTPath = "Assets/Localization/messages.pot";
        static std::string s_POTResult;
        UI::InputText("Output", s_POTPath, "Project relative path of the .pot file.");
        if (UI::AccentButton(ICON_FA_FILE_EXPORT "  Generate POT", ImVec2(-1, 0)))
        {
            const int n = Localization::GeneratePOT(s_POTPath, st.POTFiles);
            s_POTResult = n < 0 ? std::string("Could not write ") + s_POTPath : std::to_string(n) + " strings written to " + s_POTPath;
        }
        if (!s_POTResult.empty())
            ImGui::TextDisabled("%s", s_POTResult.c_str());

        if (reload)
        {
            Localization::Reload();
            m_Dirty = true;
        }
    }
    // Godot Project Settings > Autoload: global objects created before the scene when the game starts, which stay when
    // the scene changes
    void ProjectSettingsPanel::DrawAutoload()
    {
        auto& list = ProjectSettings::Autoloads();
        static const std::vector<std::string> kExt = { ".cqprefab", ".cqs", ".luaq", ".py", ".cs", ".java", ".cpp", ".cqgraph" };
        UI::InfoBox("Prefabs and scripts created when the game starts (Play, built game), before the first scene, in this order.\n"
                    "They stay when LoadScene changes scenes, with their script state and playing sounds (like Unity's DontDestroyOnLoad).\n"
                    "Scripts reach them with GetAutoload(\"Name\") or FindEntity(\"Name\"), then GetScriptField / SetScriptField / SendMessage.");
        auto accept = [](const std::filesystem::path& p) {
            return PrefabSerializer::IsPrefabPath(p.string()) || Scripting::ScriptRuntimes::IsScriptFile(p.string());
        };
        int removeAt = -1, moveUp = -1;
        for (size_t i = 0; i < list.size(); ++i)
        {
            auto& a = list[i];
            ImGui::PushID((int)i);
            // Row 1: on / name; row 2: file, picker, up, delete (so it does not overflow in a
            // narrow panel)
            UI::BeginProperty(("Autoload " + std::to_string(i + 1)).c_str(), "Name the scripts use with GetAutoload(\"Name\"); untick to skip it.");
            m_Dirty |= ImGui::Checkbox("##on", &a.Enabled);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1.0f);
            char name[96] = {};
            std::strncpy(name, a.Name.c_str(), sizeof(name) - 1);
            if (ImGui::InputTextWithHint("##name", "Name", name, sizeof(name)))
            {
                a.Name = name;
                m_Dirty = true;
            }
            UI::EndProperty();
            UI::BeginProperty("    Prefab / Script", a.Path.c_str());
            const float w = ImGui::GetContentRegionAvail().x - 3.0f * (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
            const std::string shown = a.Path.empty() ? std::string("None (Prefab or Script)") : std::filesystem::path(a.Path).filename().string();
            ImGui::Button((shown + "##path").c_str(), ImVec2(std::max(w, 40.0f), 0.0f));
            if (ImGui::IsItemClicked() && !a.Path.empty())
                EditorState::Get().SelectAsset(AssetUI::Resolve(a.Path).string());
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                {
                    const std::filesystem::path dropped((const char*)p->Data);
                    if (accept(dropped))
                    {
                        a.Path = AssetUI::ToProjectRelative(dropped);
                        if (a.Name.empty())
                            a.Name = dropped.stem().string();
                        m_Dirty = true;
                    }
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::SameLine();
            std::string picked;
            if (ObjectPicker::Button("##pick", "Prefab or Script", kExt, a.Path, picked))
            {
                a.Path = picked.empty() ? std::string() : AssetUI::ToProjectRelative(picked);
                if (a.Name.empty() && !picked.empty())
                    a.Name = std::filesystem::path(picked).stem().string();
                m_Dirty = true;
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(i == 0);
            if (ImGui::Button(ICON_FA_ARROW_UP "##up", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
                moveUp = (int)i;
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(ICON_FA_XMARK "##del", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
                removeAt = (int)i;
            UI::EndProperty();
            ImGui::PopID();
        }
        if (moveUp > 0)
        {
            std::swap(list[(size_t)moveUp], list[(size_t)moveUp - 1]);
            m_Dirty = true;
        }
        if (removeAt >= 0)
        {
            list.erase(list.begin() + removeAt);
            m_Dirty = true;
        }
        UI::BeginProperty("Add", "Drop a prefab or script from the Content Browser here, or pick one.");
        {
            const float w = ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x;
            ImGui::Button(ICON_FA_PLUS "  Add Autoload (Prefab or Script)##add", ImVec2(w, 0.0f));
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM"))
                {
                    const std::filesystem::path dropped((const char*)p->Data);
                    if (accept(dropped))
                    {
                        list.push_back({ dropped.stem().string(), AssetUI::ToProjectRelative(dropped), true });
                        m_Dirty = true;
                    }
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::SameLine();
            std::string picked;
            if (ObjectPicker::Button("##addPick", "Prefab or Script", kExt, std::string(), picked) && !picked.empty())
            {
                list.push_back({ std::filesystem::path(picked).stem().string(), AssetUI::ToProjectRelative(picked), true });
                m_Dirty = true;
            }
        }
        UI::EndProperty();
        // The same name twice: GetAutoload returns the first one
        for (size_t i = 0; i < list.size(); ++i)
            for (size_t j = i + 1; j < list.size(); ++j)
                if (!list[i].Name.empty() && list[i].Name == list[j].Name)
                {
                    UI::InfoBox(("Two autoloads are named \"" + list[i].Name + "\"; GetAutoload returns the first.").c_str(), UI::InfoType::Warning);
                    i = list.size();
                    break;
                }
    }
}
