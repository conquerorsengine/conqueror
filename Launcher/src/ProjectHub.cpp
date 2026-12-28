#include "ProjectHub.h"
#include "Core/Utils/ShellCompat.h"
#include "HubTemplates.h"
#include "Core/Project/PlatformModules.h"
#include "HubLearn.h"
#include "Core/Logging/Log.h"
#include "Core/Base/Version.h"
#include "Core/Automation/Automation.h"
#include "Core/Utils/Platform.h"
#include "Addons/AddonManager.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <IconsFontAwesome6.h>
#include <nfd.h>
#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <functional>
#include <cmath>
#include <memory>
#include <tuple>

namespace Conqueror::Editor
{
    namespace
    {
        const char* const kDefaultProjectName = "My Game";
        namespace fs = std::filesystem;
        using Launcher::GetTemplates;
        using Launcher::HubTemplate;

        const ImVec4 kAccent(0.26f, 0.59f, 0.98f, 1.0f);
        const ImVec4 kAccentDim(0.2f, 0.45f, 0.78f, 1.0f);
        const ImVec4 kTextDim(0.62f, 0.64f, 0.68f, 1.0f);
        const ImU32 kCardBg = IM_COL32(32, 34, 39, 255);
        const ImU32 kCardHover = IM_COL32(40, 43, 50, 255);
        const ImU32 kSidebarBg = IM_COL32(22, 23, 27, 255);

        std::string Lower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            return s;
        }

        ImU32 Col(const glm::vec4& c) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a)); }

        bool AccentButton(const char* label, const ImVec2& size)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, kAccentDim);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccent);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.16f, 0.4f, 0.72f, 1.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
            bool pressed = ImGui::Button(label, size);
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(3);
            return pressed;
        }

        void RevealInFileManager(const fs::path& path)
        {
#ifdef CQ_PLATFORM_WINDOWS
            std::string cmd = "explorer \"" + path.string() + "\"";
#elif defined(CQ_PLATFORM_LINUX)
            std::string cmd = "xdg-open \"" + path.string() + "\" >/dev/null 2>&1 &";
#else
            std::string cmd = "open \"" + path.string() + "\"";
#endif
            int rc = RunShell(cmd.c_str());
            (void)rc;
        }

        // Name and start scene from the .cqproj
        bool ReadProjectFile(const fs::path& dir, std::string& name, std::string& startScene, std::string* editorVersion = nullptr)
        {
            std::error_code ec;
            if (!fs::is_directory(dir, ec))
                return false;
            for (auto& entry : fs::directory_iterator(dir, ec))
            {
                if (entry.path().extension() != ".cqproj")
                    continue;
                try
                {
                    YAML::Node n = YAML::LoadFile(entry.path().string());
                    if (n["Project"] && n["Project"]["Name"]) name = n["Project"]["Name"].as<std::string>();
                    if (n["Project"] && n["Project"]["StartScene"]) startScene = n["Project"]["StartScene"].as<std::string>();
                    if (editorVersion && n["Project"] && n["Project"]["EditorVersion"]) *editorVersion = n["Project"]["EditorVersion"].as<std::string>();
                }
                catch (...)
                {
                    name = entry.path().stem().string();
                }
                return true;
            }
            return false;
        }

        // Card image: the template's screenshot (as in Unreal; cropped to fill the box) + an icon badge in the template colour in the
        // corner. Without an image: the template gradient + a large icon.
        // The icon is centred exactly by its visible glyph bounds (not by the text box size: Font Awesome glyphs do not sit in the middle
        // of their line height and advance width)
        void DrawCenteredIcon(ImDrawList* dl, ImFont* font, float size, ImVec2 c, const std::string& icon, ImU32 col)
        {
            unsigned int cp = 0;
            ImTextCharFromUtf8(&cp, icon.c_str(), nullptr);
            ImFontBaked* baked = font->GetFontBaked(size);
            if (const ImFontGlyph* g = baked ? baked->FindGlyphNoFallback((ImWchar)cp) : nullptr)
            {
                const float k = size / baked->Size;
                dl->AddText(font, size, ImVec2(std::round(c.x - (g->X0 + g->X1) * 0.5f * k), std::round(c.y - (g->Y0 + g->Y1) * 0.5f * k)),
                            col, icon.c_str());
                return;
            }
            const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, icon.c_str());
            dl->AddText(font, size, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), col, icon.c_str());
        }

        void DrawTemplateArt(ImDrawList* dl, ImVec2 a, ImVec2 b, const HubTemplate& t, float iconScale, Texture2D* thumb)
        {
            ImFont* font = ImGui::GetFont();
            if (thumb && thumb->GetWidth() > 0 && thumb->GetHeight() > 0)
            {
                const float w = b.x - a.x, h = b.y - a.y;
                const float boxAspect = w / std::max(1.0f, h);
                const float texAspect = (float)thumb->GetWidth() / (float)thumb->GetHeight();
                float u0 = 0.0f, u1 = 1.0f, v0 = 0.0f, v1 = 1.0f;     // image space (v = 0 at the top)
                if (texAspect > boxAspect)
                {
                    const float f = boxAspect / texAspect;
                    u0 = (1.0f - f) * 0.5f;
                    u1 = 1.0f - u0;
                }
                else
                {
                    const float f = texAspect / boxAspect;
                    v0 = (1.0f - f) * 0.5f;
                    v1 = 1.0f - v0;
                }
                // The texture is flipped vertically when loaded (same as the project thumbnails): v is inverted
                dl->AddImageRounded((ImTextureID)(uint64_t)thumb->GetRendererID(), a, b, ImVec2(u0, 1.0f - v0), ImVec2(u1, 1.0f - v1),
                                    IM_COL32_WHITE, 6.0f);
                const float r = std::min(h * 0.15f, 22.0f);
                const ImVec2 c(a.x + r + 8.0f, b.y - r - 8.0f);
                ImVec4 col = ImVec4(t.ColorB.r, t.ColorB.g, t.ColorB.b, 0.92f);
                dl->AddCircleFilled(c, r, ImGui::ColorConvertFloat4ToU32(col));
                dl->AddCircle(c, r, Col(t.ColorA), 0, 1.5f);
                DrawCenteredIcon(dl, font, r * 1.05f, c, t.Icon, IM_COL32(255, 255, 255, 235));
                return;
            }
            dl->AddRectFilledMultiColor(a, b, Col(t.ColorA), Col(t.ColorA), Col(t.ColorB), Col(t.ColorB));
            DrawCenteredIcon(dl, font, ImGui::GetFontSize() * iconScale, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), t.Icon,
                             IM_COL32(255, 255, 255, 215));
        }
    }

    // ------------------------------------------------------------------ Setup

    fs::path ProjectHub::ConfigDirectory()
    {
        if (const char* overrideDir = std::getenv("CQ_HUB_CONFIG_DIR"); overrideDir && overrideDir[0])
            return fs::path(overrideDir);
#ifdef CQ_PLATFORM_WINDOWS
        if (const char* appdata = std::getenv("APPDATA"))
            return fs::path(appdata) / "ConquerorEngine";
#elif defined(__APPLE__)
        if (const char* home = std::getenv("HOME"))
            return fs::path(home) / "Library" / "Application Support" / "ConquerorEngine";
#else
        if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && xdg[0])
            return fs::path(xdg) / "ConquerorEngine";
        if (const char* home = std::getenv("HOME"))
            return fs::path(home) / ".config" / "ConquerorEngine";
#endif
        return fs::current_path();
    }

    std::string ProjectHub::NowString()
    {
        std::time_t t = std::time(nullptr);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", std::localtime(&t));
        return buf;
    }

    std::string ProjectHub::RelativeTime(const std::string& stamp)
    {
        std::tm tm{};
        if (stamp.size() < 16 || std::sscanf(stamp.c_str(), "%d-%d-%d %d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min) != 5)
            return stamp.empty() ? "Never opened" : stamp;
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        tm.tm_isdst = -1;
        std::time_t then = std::mktime(&tm);
        double seconds = std::difftime(std::time(nullptr), then);
        if (seconds < 90) return "Just now";
        if (seconds < 3600) return std::to_string((int)(seconds / 60)) + " minutes ago";
        if (seconds < 86400) return std::to_string((int)(seconds / 3600)) + " hours ago";
        if (seconds < 86400 * 30) return std::to_string((int)(seconds / 86400)) + " days ago";
        return stamp.substr(0, 10);
    }

    ProjectHub::ProjectHub()
    {
        std::error_code ec;
        fs::create_directories(ConfigDirectory(), ec);
        m_ConfigFile = ConfigDirectory() / "hub.yaml";
        // User folder: on Windows the Known Folder (FOLDERID_Profile = C:\Users\<name>; not the HOME that Git Bash / MSYS set),
        // $HOME on Linux / macOS / BSD. Unity Hub and Unreal also take the default location from the user folder.
        if (const std::string home = Platform::GetUserHomeDirectory(); !home.empty())
            m_DefaultLocation = (fs::path(home) / "ConquerorsProjects").string();
        else
            m_DefaultLocation = (fs::current_path() / "Projects").string();
        const std::string oldBuiltInLocation = fs::path(Platform::GetUserHomeDirectory()).empty() ? std::string() : (fs::path(Platform::GetUserHomeDirectory()) / "ConquerorProjects").string();
        LoadConfig();
        // The built-in default folder is ConquerorsProjects now (like the ConquerorsEngine data folder); a saved location that is still the old built-in one moves to it
        // (the projects already in the list keep their own paths; a folder the user chose himself is never changed)
        if (!oldBuiltInLocation.empty() && fs::path(m_DefaultLocation) == fs::path(oldBuiltInLocation))
            m_DefaultLocation = (fs::path(Platform::GetUserHomeDirectory()) / "ConquerorsProjects").string();
        m_NewLocation = m_DefaultLocation;
        RefreshProjectStates();

        fs::path logoPath = fs::current_path() / "Resources" / "Logo" / "Conqueror_Logo.png";
        if (fs::exists(logoPath, ec))
            m_LogoTexture = Texture2D::Create(logoPath.string());
        RegisterAutomation();
        RegisterInstallsAutomation();
        // Installs (47): installed editors; if ConquerorX is installed it updates to the latest commit build every time the Hub starts
        ReloadInstalls();
        if (std::any_of(m_Installs.begin(), m_Installs.end(), [](const Installs::Install& i) { return i.Kind == Installs::Channel::ConquerorX && !i.Bundled; }))
            FetchReleases(false);
        CQ_CORE_INFO("[Hub] {0} projects, {1} editor install(s), config {2}", m_Projects.size(), m_Installs.size(), m_ConfigFile.string());
    }

    Texture2D* ProjectHub::TemplateThumbnail(const std::string& id, bool now)
    {
        auto it = m_TemplateThumbs.find(id);
        if (it != m_TemplateThumbs.end())
            return it->second.get();
        return now ? LoadTemplateThumbnail(id) : nullptr;
    }

    void ProjectHub::PumpTemplateThumbnails()
    {
        if (m_TemplateThumbsReady)
            return;
        const auto start = std::chrono::steady_clock::now();
        for (const auto& t : GetTemplates())
        {
            if (m_TemplateThumbs.count(t.Id))
                continue;
            LoadTemplateThumbnail(t.Id);
            if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > 4.0)
                return;
        }
        m_TemplateThumbsReady = true;
    }

    Texture2D* ProjectHub::LoadTemplateThumbnail(const std::string& id)
    {
        auto it = m_TemplateThumbs.find(id);
        if (it == m_TemplateThumbs.end())
        {
            // Tried once (otherwise an empty entry stays, the disk is not checked every frame)
            std::shared_ptr<Texture2D> tex;
            std::error_code ec;
            for (const char* ext : { ".jpg", ".png" })
            {
                const fs::path path = fs::path("Resources") / "Templates" / "Thumbnails" / (id + ext);
                if (fs::exists(path, ec))
                {
                    tex = Texture2D::Create(path.string());
                    break;
                }
            }
            it = m_TemplateThumbs.emplace(id, tex).first;
        }
        return it->second.get();
    }

    ProjectHub::~ProjectHub()
    {
        for (const char* cmd : { "hub", "installs" })
            Automation::UnregisterCommand(cmd);
    }

    void ProjectHub::LoadConfig()
    {
        m_Projects.clear();
        std::error_code ec;
        fs::path file = m_ConfigFile;
        // Old version: recent_projects.yaml in the working folder (moved once)
        const bool legacy = !fs::exists(file, ec) && fs::exists(fs::current_path() / "recent_projects.yaml", ec);
        if (legacy)
            file = fs::current_path() / "recent_projects.yaml";
        if (!fs::exists(file, ec))
            return;
        try
        {
            YAML::Node n = YAML::LoadFile(file.string());
            if (auto s = n["Settings"])
            {
                if (s["DefaultLocation"]) m_DefaultLocation = s["DefaultLocation"].as<std::string>();
                if (s["UIScale"]) m_UIScale = std::clamp(s["UIScale"].as<float>(), 0.75f, 2.0f);
                if (s["ShowMissing"]) m_ShowMissing = s["ShowMissing"].as<bool>();
                if (s["GridView"]) m_GridView = s["GridView"].as<bool>();
                if (s["SortMode"]) m_SortMode = std::clamp(s["SortMode"].as<int>(), 0, 2);
                if (s["InstallsLocation"] && !s["InstallsLocation"].as<std::string>().empty())
                    Installs::SetInstallRoot(s["InstallsLocation"].as<std::string>());
            }
            auto list = n["Projects"] ? n["Projects"] : n["RecentProjects"];
            if (list && list.IsSequence())
                for (auto p : list)
                {
                    if (!p["Path"])
                        continue;
                    ProjectInfo info;
                    info.Path = p["Path"].as<std::string>();
                    info.Name = p["Name"] ? p["Name"].as<std::string>() : info.Path.filename().string();
                    info.LastOpened = p["LastOpened"] ? p["LastOpened"].as<std::string>() : "";
                    if (info.LastOpened == "Recently" || info.LastOpened == "Unknown")
                        info.LastOpened.clear();
                    info.Favorite = p["Favorite"] && p["Favorite"].as<bool>();
                    m_Projects.push_back(info);
                }
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("[Hub] Cannot read {0}: {1}", file.string(), e.what());
        }
        if (legacy)
            SaveConfig();
    }

    void ProjectHub::SaveConfig()
    {
        YAML::Emitter out;
        out << YAML::BeginMap;
        out << YAML::Key << "Settings" << YAML::Value << YAML::BeginMap;
        out << YAML::Key << "DefaultLocation" << YAML::Value << m_DefaultLocation;
        out << YAML::Key << "UIScale" << YAML::Value << m_UIScale;
        out << YAML::Key << "ShowMissing" << YAML::Value << m_ShowMissing;
        out << YAML::Key << "GridView" << YAML::Value << m_GridView;
        out << YAML::Key << "SortMode" << YAML::Value << m_SortMode;
        out << YAML::Key << "InstallsLocation" << YAML::Value << Installs::InstallRoot().string();
        out << YAML::EndMap;
        out << YAML::Key << "Projects" << YAML::Value << YAML::BeginSeq;
        for (const auto& p : m_Projects)
        {
            out << YAML::BeginMap;
            out << YAML::Key << "Name" << YAML::Value << p.Name;
            out << YAML::Key << "Path" << YAML::Value << p.Path.string();
            out << YAML::Key << "LastOpened" << YAML::Value << p.LastOpened;
            out << YAML::Key << "Favorite" << YAML::Value << p.Favorite;
            out << YAML::EndMap;
        }
        out << YAML::EndSeq << YAML::EndMap;
        // Atomic write: first a temporary file, then a rename. Another Hub open at the same time (or the tests) does not read the file
        // half-written and show only part of the list.
        std::error_code ec;
        const fs::path tmp = m_ConfigFile.string() + ".tmp" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        {
            std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
            f << out.c_str() << "\n";
            if (!f.good())
            {
                f.close();
                fs::remove(tmp, ec);
                CQ_CORE_ERROR("[Hub] Cannot write {0}", m_ConfigFile.string());
                return;
            }
        }
        fs::rename(tmp, m_ConfigFile, ec);
        if (ec)
        {
            CQ_CORE_ERROR("[Hub] Cannot replace {0}: {1}", m_ConfigFile.string(), ec.message());
            fs::remove(tmp, ec);
        }
    }

    void ProjectHub::RefreshProjectStates()
    {
        for (auto& p : m_Projects)
        {
            std::string name, scene;
            p.Missing = !ReadProjectFile(p.Path, name, scene, &p.EditorVersion);
            if (!name.empty())
                p.Name = name;
            p.StartScene = scene;
        }
    }

    void ProjectHub::AddToRecentProjects(const ProjectInfo& project)
    {
        ProjectInfo info = project;
        info.LastOpened = NowString();
        auto it = std::find_if(m_Projects.begin(), m_Projects.end(), [&](const ProjectInfo& p) { return p.Path == info.Path; });
        if (it != m_Projects.end())
        {
            info.Favorite = it->Favorite;
            m_Projects.erase(it);
        }
        info.Missing = false;
        m_Projects.insert(m_Projects.begin(), info);
        if (m_Projects.size() > 64)
            m_Projects.resize(64);
        SaveConfig();
    }

    std::vector<int> ProjectHub::VisibleProjects() const
    {
        std::vector<int> out;
        const std::string q = Lower(m_Search);
        for (int i = 0; i < (int)m_Projects.size(); ++i)
        {
            const auto& p = m_Projects[(size_t)i];
            if (!m_ShowMissing && p.Missing)
                continue;
            if (!q.empty() && Lower(p.Name).find(q) == std::string::npos && Lower(p.Path.string()).find(q) == std::string::npos)
                continue;
            out.push_back(i);
        }
        std::stable_sort(out.begin(), out.end(), [&](int a, int b) {
            const auto& pa = m_Projects[(size_t)a];
            const auto& pb = m_Projects[(size_t)b];
            if (pa.Favorite != pb.Favorite)
                return pa.Favorite;   // starred ones first
            if (m_SortMode == 1) return Lower(pa.Name) < Lower(pb.Name);
            if (m_SortMode == 2) return pa.Path.string() < pb.Path.string();
            return pa.LastOpened > pb.LastOpened;
        });
        return out;
    }

    // ------------------------------------------------------------------ Actions

    void ProjectHub::OpenProject(const ProjectInfo& projectRef)
    {
        // A copy: the card passes a reference into m_Projects, AddToRecentProjects erases that entry and inserts it at the front, so the
        // reference would then name the project that slid into its place (clicking the 2nd card opened the 1st)
        const ProjectInfo project = projectRef;
        std::error_code ec;
        if (!fs::exists(project.Path, ec))
        {
            m_Status = "Project folder not found: " + project.Path.string();
            m_StatusIsError = true;
            return;
        }
        m_SelectedProject = project;
        m_ProjectSelected = true;
        AddToRecentProjects(project);
        if (m_ProjectOpenCallback)
            m_ProjectOpenCallback(project);

        // With the version that last saved the project if it is installed (like Unity Hub), otherwise with this Hub's editor; an "Open with" choice applies once
        std::string enginePath = EditorForProject(project).string();
        m_OpenWithEditor.clear();
        if (!enginePath.empty() && fs::exists(enginePath, ec))
            m_LaunchCommand = "\"" + enginePath + "\" \"" + project.Path.string() + "\"";
        else
            CQ_CORE_ERROR("[Hub] The editor (conquerorsengine) was not found at {0}", enginePath);
        m_ShouldClose = true;
    }

    void ProjectHub::AddExistingProject()
    {
        nfdu8char_t* outPath = nullptr;
        if (NFD_PickFolderU8(&outPath, m_DefaultLocation.c_str()) != NFD_OKAY || !outPath)
            return;
        fs::path dir = outPath;
        NFD_FreePathU8(outPath);
        std::string name, scene;
        if (!ReadProjectFile(dir, name, scene))
        {
            m_Status = "No .cqproj file in " + dir.string();
            m_StatusIsError = true;
            return;
        }
        ProjectInfo info(name.empty() ? dir.filename().string() : name, dir, "");
        auto it = std::find_if(m_Projects.begin(), m_Projects.end(), [&](const ProjectInfo& p) { return p.Path == dir; });
        if (it == m_Projects.end())
            m_Projects.insert(m_Projects.begin(), info);
        SaveConfig();
        m_Status = "Added " + info.Name;
        m_StatusIsError = false;
    }

    bool ProjectHub::CreateFromTemplate(const std::string& templateId, const std::string& name, const fs::path& location, bool open)
    {
        Launcher::NewProjectOptions o;
        o.Name = name;
        o.Location = location;
        o.TemplateId = templateId;
        o.PhysicsBackend = m_PhysicsBackend;
        o.InstallAddons = m_InstallAddons;
        fs::path dir;
        std::string error;
        if (!Launcher::CreateProject(o, dir, error))
        {
            m_Status = error;
            m_StatusIsError = true;
            return false;
        }
        ProjectInfo info(name, dir, "");
        m_Status = "Created " + name;
        m_StatusIsError = false;
        if (open)
            OpenProject(info);
        else
        {
            AddToRecentProjects(info);
            RefreshProjectStates();
        }
        return true;
    }

    // ------------------------------------------------------------------ Drawing

    void ProjectHub::OnImGuiRender()
    {
        PollInstalls();
        PumpTemplateThumbnails();
        ImGuiIO& io = ImGui::GetIO();
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        // 304: when the Hub opened right under the cursor (e.g. started from the app grid or a terminal) the card under it came up
        // marked with a blue frame, a light colour and the path tooltip without the user doing anything: as the window appeared under the
        // cursor the system reported the cursor position and the item counted as hovered; the tooltip also opened on a one-pixel move.
        // Now this frame's items (card, row, sidebar, button, tooltip) ignore the cursor until the mouse moves more than kPointerMoveMin
        // pixels after the Hub opened, a click happens or the wheel turns; a click is handled in the same frame
        if (!m_PointerMoved)
        {
            const bool deliberate = io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2] || io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f;
            if (deliberate)
                m_PointerMoved = true;
            else if (ImGui::IsMousePosValid())
            {
                const float rx = io.MousePos.x - viewport->Pos.x, ry = io.MousePos.y - viewport->Pos.y;
                const bool windowMoved = m_PointerHasStart && (viewport->Pos.x != m_PointerViewX || viewport->Pos.y != m_PointerViewY);
                if (!m_PointerHasStart || windowMoved || ImGui::GetTime() < kPointerSettle || ImGui::GetFrameCount() < kPointerSettleFrames)
                {
                    m_PointerStartX = rx;
                    m_PointerStartY = ry;
                    m_PointerHasStart = true;
                }
                else
                {
                    const float dx = rx - m_PointerStartX, dy = ry - m_PointerStartY, lim = kPointerMoveMin * m_UIScale;
                    if (dx * dx + dy * dy > lim * lim)
                        m_PointerMoved = true;
                }
                m_PointerViewX = viewport->Pos.x;
                m_PointerViewY = viewport->Pos.y;
            }
        }
        const ImVec2 realMousePos = io.MousePos;
        const bool hidePointer = !m_PointerMoved;
        if (hidePointer)
            io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
        m_HoverCardNow = -1;
        m_TipNow = false;
        DrawHub(viewport);
        m_HoverCard = m_HoverCardNow;
        m_TipShown = m_TipNow;
        if (hidePointer)
            io.MousePos = realMousePos;
    }

    void ProjectHub::DrawHub(ImGuiViewport* viewport)
    {
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(viewport->Size);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoScrollbar;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::GetStyle().FontScaleMain = m_UIScale;
        ImGui::Begin("Conqueror Hub", nullptr, flags);
        ImGui::PopStyleVar(2);

        const float sidebarW = 230.0f * m_UIScale;
        DrawSidebar(sidebarW);
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28.0f, 22.0f));
        ImGui::BeginChild("##hubpage", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
        switch (m_Page)
        {
            case Page::Projects: DrawProjectsPage(); break;
            case Page::NewProject: DrawNewProjectPage(); break;
            case Page::Learn: DrawLearnPage(); break;
            case Page::Addons: DrawAddonsPage(); break;
            case Page::Settings: DrawSettingsPage(); break;
            case Page::Installs: DrawInstallsPage(); break;
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::End();
    }

    void ProjectHub::DrawSidebar(float width)
    {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(kSidebarBg));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 18.0f));
        // The sidebar does not scroll (like Unity Hub): the content is fixed, the version info is placed to fit at the bottom of the window
        ImGui::BeginChild("##sidebar", ImVec2(width, 0), ImGuiChildFlags_AlwaysUseWindowPadding,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        if (m_LogoTexture)
        {
            float w = width - 28.0f;
            float h = w * (float)m_LogoTexture->GetHeight() / std::max(1.0f, (float)m_LogoTexture->GetWidth());
            ImGui::Image((ImTextureID)(uint64_t)m_LogoTexture->GetRendererID(), ImVec2(w, h), ImVec2(0, 1), ImVec2(1, 0));
        }
        else
        {
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.4f);
            ImGui::TextUnformatted("Conqueror's Launcher");
            ImGui::PopFont();
        }
        ImGui::Spacing();
        ImGui::Spacing();
        struct Item { const char* Icon; const char* Label; Page P; };
        const Item items[] = {
            { ICON_FA_FOLDER_OPEN, "Projects", Page::Projects }, { ICON_FA_SQUARE_PLUS, "New Project", Page::NewProject },
            { ICON_FA_CUBES, "Installs", Page::Installs }, { ICON_FA_GRADUATION_CAP, "Learn", Page::Learn }, { ICON_FA_PUZZLE_PIECE, "Addons", Page::Addons },
            { ICON_FA_GEAR, "Settings", Page::Settings },
        };
        for (const auto& it : items)
        {
            const bool active = m_Page == it.P;
            ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.2f, 0.36f, 0.6f, 0.55f));
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.25f, 0.27f, 0.32f, 1.0f));
            std::string label = std::string("  ") + it.Icon + "   " + it.Label;
            if (ImGui::Selectable(label.c_str(), active, 0, ImVec2(0, 34.0f * m_UIScale)))
                m_Page = it.P;
            ImGui::PopStyleColor(2);
        }
        // Bottom: version (separator + two lines, inside the bottom padding; under the menu if the window is very short)
        const ImGuiStyle& style = ImGui::GetStyle();
        const float footerH = style.ItemSpacing.y + 1.0f + ImGui::GetTextLineHeightWithSpacing() + ImGui::GetTextLineHeight();
        ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowHeight() - style.WindowPadding.y - footerH));
        ImGui::Separator();
        ImGui::TextDisabled("Conqueror's Engine");
        ImGui::TextDisabled("Version %s", EngineVersion);
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }

    void ProjectHub::DrawHeader(const char* title, const char* subtitle)
    {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.7f);
        ImGui::TextUnformatted(title);
        ImGui::PopFont();
        if (subtitle && subtitle[0])
        {
            ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
            ImGui::TextUnformatted(subtitle);
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
    }

    // ---- Projects

    void ProjectHub::DrawProjectsPage()
    {
        DrawHeader("Projects", "Open a project, or create a new one from a template.");
        // Toolbar: search, sort, view, add, new
        const float rowH = 34.0f * m_UIScale;
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 8.0f));
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%s", m_Search.c_str());
        ImGui::SetNextItemWidth(std::max(160.0f, ImGui::GetContentRegionAvail().x - 600.0f * m_UIScale));
        if (ImGui::InputTextWithHint("##hubsearch", ICON_FA_MAGNIFYING_GLASS "  Search projects", buf, sizeof(buf)))
            m_Search = buf;
        ImGui::SameLine();
        const char* sorts[] = { "Last opened", "Name", "Location" };
        ImGui::SetNextItemWidth(150.0f * m_UIScale);
        if (ImGui::Combo("##sort", &m_SortMode, sorts, 3))
            SaveConfig();
        ImGui::SameLine();
        if (ImGui::Button(m_GridView ? ICON_FA_LIST : ICON_FA_TABLE_CELLS_LARGE, ImVec2(rowH, 0)))
        {
            m_GridView = !m_GridView;
            SaveConfig();
        }
        if (m_PointerMoved && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) ImGui::SetTooltip(m_GridView ? "List view" : "Grid view");
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_FOLDER_PLUS "  Add", ImVec2(0, 0)))
            AddExistingProject();
        if (m_PointerMoved && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) ImGui::SetTooltip("Add an existing project folder");
        ImGui::SameLine();
        if (AccentButton(ICON_FA_PLUS "  New Project", ImVec2(0, 0)))
            m_Page = Page::NewProject;
        ImGui::PopStyleVar(2);
        ImGui::Spacing();
        if (!m_Status.empty())
        {
            ImGui::TextColored(m_StatusIsError ? ImVec4(1.0f, 0.45f, 0.45f, 1.0f) : ImVec4(0.45f, 0.85f, 0.55f, 1.0f), "%s", m_Status.c_str());
            ImGui::Spacing();
        }

        std::vector<int> visible = VisibleProjects();
        if (visible.empty())
        {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
            ImGui::TextWrapped(m_Projects.empty() ? "No projects yet. Create your first one from a template - the 2D Platformer and First-Person templates are playable right away."
                                                  : "No project matches the search.");
            ImGui::PopStyleColor();
            if (m_Projects.empty())
            {
                ImGui::Spacing();
                if (AccentButton(ICON_FA_WAND_MAGIC_SPARKLES "  Browse Templates", ImVec2(220, 40)))
                    m_Page = Page::NewProject;
            }
            return;
        }

        ImGui::BeginChild("##projects", ImVec2(0, 0));
        if (m_GridView)
        {
            const float cardW = 250.0f * m_UIScale, cardH = 210.0f * m_UIScale, gap = 16.0f;
            const int columns = std::max(1, (int)((ImGui::GetContentRegionAvail().x + gap) / (cardW + gap)));
            for (int i = 0; i < (int)visible.size(); ++i)
            {
                if (i % columns != 0)
                    ImGui::SameLine(0.0f, gap);
                DrawProjectCard(m_Projects[(size_t)visible[(size_t)i]], visible[(size_t)i], cardW, cardH);
                if (m_PendingRemove >= 0 || m_ShouldClose)
                    break;
            }
        }
        else
        {
            for (int idx : visible)
            {
                DrawProjectRow(m_Projects[(size_t)idx], idx);
                if (m_PendingRemove >= 0 || m_ShouldClose)
                    break;
            }
        }
        ImGui::EndChild();
        if (m_PendingRemove >= 0 && m_PendingRemove < (int)m_Projects.size())
        {
            m_Projects.erase(m_Projects.begin() + m_PendingRemove);
            SaveConfig();
        }
        m_PendingRemove = -1;
    }

    void ProjectHub::DrawProjectContextMenu(ProjectInfo& project, int index)
    {
        if (!ImGui::BeginPopupContextItem("##projctx"))
            return;
        ImGui::TextDisabled("%s", project.Name.c_str());
        ImGui::Separator();
        if (ImGui::MenuItem(ICON_FA_FOLDER_OPEN "  Open", nullptr, false, !project.Missing))
            OpenProject(project);
        if (ImGui::BeginMenu(ICON_FA_CUBES "  Open with", !project.Missing))
        {
            for (const auto& inst : m_Installs)
            {
                const fs::path exe = Installs::EditorExecutable(inst.Path);
                if (exe.empty())
                    continue;
                const std::string label = "Conqueror's Engine " + inst.Version + "  (" + Installs::ChannelName(inst.Kind) + (inst.Bundled ? ", this Hub" : "") + ")";
                if (ImGui::MenuItem(label.c_str(), nullptr, inst.Version == project.EditorVersion))
                {
                    m_OpenWithEditor = exe;
                    OpenProject(project);
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(project.Favorite ? ICON_FA_STAR "  Unpin" : ICON_FA_STAR "  Pin to Top"))
        {
            project.Favorite = !project.Favorite;
            SaveConfig();
        }
        if (ImGui::MenuItem(ICON_FA_UP_RIGHT_FROM_SQUARE "  Show in File Manager", nullptr, false, !project.Missing))
            RevealInFileManager(project.Path);
        if (ImGui::MenuItem(ICON_FA_COPY "  Copy Path"))
            ImGui::SetClipboardText(project.Path.string().c_str());
        ImGui::Separator();
        if (ImGui::MenuItem(ICON_FA_XMARK "  Remove from List"))
            m_PendingRemove = index;
        ImGui::EndPopup();
    }

    void ProjectHub::DrawProjectCard(ProjectInfo& project, int index, float width, float height)
    {
        ImGui::PushID(index);
        ImVec2 a = ImGui::GetCursorScreenPos();
        ImVec2 b(a.x + width, a.y + height);
        const bool clicked = ImGui::InvisibleButton("##card", ImVec2(width, height));
        const bool hovered = ImGui::IsItemHovered();
        // 284: the card's path / tooltip box appears only after the mouse has stayed on the card for 0.6 seconds (it opened and closed
        // at once while passing over the cards); moving to another card restarts the timer
        const double now = ImGui::GetTime();
        if (hovered && m_TipCard != index)
        {
            m_TipCard = index;
            m_TipSince = now;
        }
        else if (!hovered && m_TipCard == index)
            m_TipCard = -1;
        const bool showTip = m_PointerMoved && hovered && m_TipCard == index && now - m_TipSince >= kCardTipDelay;
        DrawProjectContextMenu(project, index);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, hovered ? kCardHover : kCardBg, 10.0f);

        // Thumbnail: Library/thumbnail.png (the editor writes it when saving the scene) or an initial-letter badge
        const float thumbH = height * 0.58f;
        ImVec2 ta(a.x + 8, a.y + 8), tb(b.x - 8, a.y + thumbH);
        if (!project.ThumbnailTried)
        {
            project.ThumbnailTried = true;
            std::error_code ec;
            fs::path thumb = project.Path / "Library" / "thumbnail.png";
            if (fs::exists(thumb, ec))
                project.Thumbnail = Texture2D::Create(thumb.string());
        }
        if (project.Thumbnail)
        {
            dl->AddImageRounded((ImTextureID)(uint64_t)project.Thumbnail->GetRendererID(), ta, tb, ImVec2(0, 1), ImVec2(1, 0), IM_COL32_WHITE, 6.0f);
        }
        else
        {
            const ImU32 hue = ImColor::HSV((float)(std::hash<std::string>{}(project.Name) % 1000) / 1000.0f, 0.45f, 0.55f);
            dl->AddRectFilledMultiColor(ta, tb, hue, hue, IM_COL32(28, 30, 36, 255), IM_COL32(28, 30, 36, 255));
            std::string initials;
            for (size_t i = 0; i < project.Name.size() && initials.size() < 2; ++i)
                if (std::isalnum((unsigned char)project.Name[i]) && (i == 0 || project.Name[i - 1] == ' '))
                    initials += (char)std::toupper((unsigned char)project.Name[i]);
            ImFont* font = ImGui::GetFont();
            float size = ImGui::GetFontSize() * 2.6f;
            ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, initials.c_str());
            dl->AddText(font, size, ImVec2((ta.x + tb.x - ts.x) * 0.5f, (ta.y + tb.y - ts.y) * 0.5f), IM_COL32(255, 255, 255, 200), initials.c_str());
        }
        if (project.Favorite)
            dl->AddText(ImVec2(tb.x - 22, ta.y + 6), IM_COL32(255, 210, 80, 255), ICON_FA_STAR);
        // Text
        float y = a.y + thumbH + 8.0f;
        dl->PushClipRect(a, b, true);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.1f, ImVec2(a.x + 12, y), IM_COL32(235, 236, 240, 255), project.Name.c_str());
        y += ImGui::GetFontSize() * 1.35f;
        std::string when = project.Missing ? std::string(ICON_FA_TRIANGLE_EXCLAMATION " Missing folder") : RelativeTime(project.LastOpened);
        dl->AddText(ImVec2(a.x + 12, y), project.Missing ? IM_COL32(255, 120, 110, 255) : IM_COL32(150, 154, 162, 255), when.c_str());
        y += ImGui::GetTextLineHeightWithSpacing();
        dl->AddText(ImVec2(a.x + 12, y), IM_COL32(110, 114, 122, 255), project.Path.string().c_str());
        dl->PopClipRect();
        if (hovered)
            dl->AddRect(a, b, ImGui::GetColorU32(kAccent), 10.0f, 0, 1.5f);
        if (hovered)
            m_HoverCardNow = index;
        if (showTip)
        {
            m_TipNow = true;
            ImGui::SetTooltip("%s\n%s", project.Path.string().c_str(), project.Missing ? "The folder no longer exists" : "Click to open, right-click for options");
        }
        if (clicked && !project.Missing)
            OpenProject(project);
        ImGui::PopID();
    }

    void ProjectHub::DrawProjectRow(ProjectInfo& project, int index)
    {
        ImGui::PushID(index);
        const float h = 56.0f * m_UIScale;
        ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        const bool clicked = ImGui::InvisibleButton("##row", ImVec2(w, h));
        const bool hovered = ImGui::IsItemHovered();
        if (hovered)
            m_HoverCardNow = index;
        DrawProjectContextMenu(project, index);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), hovered ? kCardHover : kCardBg, 8.0f);
        dl->AddText(ImVec2(a.x + 14, a.y + 9), project.Favorite ? IM_COL32(255, 210, 80, 255) : IM_COL32(120, 160, 230, 255),
                    project.Favorite ? ICON_FA_STAR : ICON_FA_CUBE);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.05f, ImVec2(a.x + 42, a.y + 8), IM_COL32(235, 236, 240, 255), project.Name.c_str());
        dl->AddText(ImVec2(a.x + 42, a.y + 30), IM_COL32(120, 124, 132, 255), project.Path.string().c_str());
        std::string when = project.Missing ? std::string(ICON_FA_TRIANGLE_EXCLAMATION " Missing") : RelativeTime(project.LastOpened);
        ImVec2 ws = ImGui::CalcTextSize(when.c_str());
        dl->AddText(ImVec2(a.x + w - ws.x - 16, a.y + (h - ws.y) * 0.5f), project.Missing ? IM_COL32(255, 120, 110, 255) : IM_COL32(150, 154, 162, 255),
                    when.c_str());
        // Editor version column (Unity Hub): a warning if it is not installed, the project then opens with this Hub's editor
        if (!project.Missing)
        {
            const bool known = !project.EditorVersion.empty();
            const bool installed = known && std::any_of(m_Installs.begin(), m_Installs.end(), [&](const Installs::Install& i) { return i.Version == project.EditorVersion; });
            const std::string ver = !known ? std::string("-") : installed ? project.EditorVersion : std::string(ICON_FA_TRIANGLE_EXCLAMATION " ") + project.EditorVersion;
            const ImVec2 vs = ImGui::CalcTextSize(ver.c_str());
            dl->AddText(ImVec2(a.x + w - 200.0f * m_UIScale - vs.x, a.y + (h - vs.y) * 0.5f), installed || !known ? IM_COL32(150, 154, 162, 255) : IM_COL32(250, 185, 70, 255), ver.c_str());
            if (hovered && known && !installed && m_PointerMoved && ImGui::IsMouseHoveringRect(ImVec2(a.x + w - 200.0f * m_UIScale - vs.x, a.y), ImVec2(a.x + w - 200.0f * m_UIScale, a.y + h)))
                ImGui::SetTooltip("Editor %s is not installed: the project opens with this Hub's editor (%s). Install it from Installs.",
                                  project.EditorVersion.c_str(), EngineVersion);
        }
        if (clicked && !project.Missing)
            OpenProject(project);
        ImGui::Dummy(ImVec2(0, 4));
        ImGui::PopID();
    }

    // ---- New project

    void ProjectHub::DrawNewProjectPage()
    {
        DrawHeader("New Project", "Pick a template. Sample templates are playable right away.");
        const float panelW = 330.0f * m_UIScale;
        // Left column: industries (Unreal: Games, Film / Video & Live Events, Architecture, Automotive, Simulation)
        // Narrow column: two template cards fit side by side when the window first opens (a long name wraps to two lines)
        const float industryW = 150.0f * m_UIScale;
        ImGui::BeginChild("##industries", ImVec2(industryW, 0));
        auto industryIcon = [](const std::string& n) {
            if (n == "Games") return ICON_FA_GAMEPAD;
            if (n == "Architecture") return ICON_FA_BUILDING;
            if (n == "Automotive") return ICON_FA_CAR;
            if (n == "Simulation") return ICON_FA_GLOBE;
            return ICON_FA_FILM;
        };
        // 403: the selected row is highlighted after the list is done, behind it (draw list channel 0): a click is handled when its row
        // is drawn, so the rows above it had already been drawn with the old selection and Games stayed blue for a frame
        ImDrawList* industryDl = ImGui::GetWindowDrawList();
        ImDrawListSplitter industrySplit;
        industrySplit.Split(industryDl, 2);
        industrySplit.SetCurrentChannel(industryDl, 1);
        std::vector<std::pair<std::string, std::pair<ImVec2, ImVec2>>> industryRows;
        for (const auto& ind : Launcher::GetIndustries())
        {
            std::string text = ind;
            if (const size_t amp = text.find(" & "); amp != std::string::npos && ImGui::CalcTextSize(text.c_str()).x > industryW - 40.0f * m_UIScale)
                text = text.substr(0, amp + 2) + "\n      " + text.substr(amp + 3);
            const std::string label = std::string(industryIcon(ind)) + "  " + text + "##" + ind;
            const bool twoLines = text.find('\n') != std::string::npos;
            if (ImGui::Selectable(label.c_str(), false, 0, ImVec2(0, (twoLines ? 48.0f : 34.0f) * m_UIScale)))
            {
                m_Industry = ind;
                for (const auto& t : GetTemplates())
                    if (t.Industry == ind)
                    {
                        m_TemplateId = t.Id;
                        break;
                    }
            }
            industryRows.push_back({ ind, { ImGui::GetItemRectMin(), ImGui::GetItemRectMax() } });
        }
        industrySplit.SetCurrentChannel(industryDl, 0);
        for (const auto& row : industryRows)
            if (row.first == m_Industry)
                industryDl->AddRectFilled(row.second.first, row.second.second, ImGui::GetColorU32(kAccent));
        industrySplit.Merge(industryDl);
        ImGui::EndChild();
        ImGui::SameLine(0.0f, 14.0f);
        const float templatesW = ImGui::GetContentRegionAvail().x - panelW - 20.0f;
        std::vector<HubTemplate> templates;
        for (const auto& t : GetTemplates())
            if (t.Industry == m_Industry)
                templates.push_back(t);
        {
            // 403: the grid's height is known before it is drawn: the scrollbar is decided from it in this frame, not from the previous
            // category's content (Games' scrollbar stayed for a frame after switching to Architecture)
            const float gapPre = 14.0f, availPre = templatesW - ImGui::GetStyle().ScrollbarSize, minPre = 200.0f * m_UIScale;
            const int colsPre = std::max(1, (int)((availPre + gapPre) / (minPre + gapPre)));
            const float cardWPre = std::min(280.0f * m_UIScale, (availPre - gapPre * (float)(colsPre - 1)) / (float)colsPre);
            const int rowsPre = ((int)templates.size() + colsPre - 1) / colsPre;
            ImGui::SetNextWindowContentSize(ImVec2(0.0f, (float)rowsPre * (cardWPre * 0.95f + gapPre)));
        }
        ImGui::BeginChild("##templates", ImVec2(templatesW, 0));
        // Flexible card width: at least 200 px; as many cards as fit per row fill the area exactly. The width is the child's own width
        // minus a scrollbar, whether or not a scrollbar shows this frame (403): ImGui decides the scrollbar from the previous frame's
        // content, and switching from Games (a scrollbar) to Architecture (one card) laid the card out a scrollbar narrower in the first
        // frame and wider in the next
        const float gap = 14.0f;
        const float avail = ImGui::GetWindowWidth() - ImGui::GetStyle().ScrollbarSize;
        const float minCardW = 200.0f * m_UIScale;
        const int columns = std::max(1, (int)((avail + gap) / (minCardW + gap)));
        const float cardW = std::min(280.0f * m_UIScale, (avail - gap * (float)(columns - 1)) / (float)columns);
        const float cardH = cardW * 0.95f;
        m_LayoutCardW = cardW;
        m_LayoutIndustry = m_Industry;
        for (int i = 0; i < (int)templates.size(); ++i)
        {
            const auto& t = templates[(size_t)i];
            if (i % columns != 0)
                ImGui::SameLine(0.0f, gap);
            ImGui::PushID(t.Id.c_str());
            ImVec2 a = ImGui::GetCursorScreenPos();
            ImVec2 b(a.x + cardW, a.y + cardH);
            if (ImGui::InvisibleButton("##tmpl", ImVec2(cardW, cardH)))
                m_TemplateId = t.Id;
            const bool hovered = ImGui::IsItemHovered();
            const bool selected = m_TemplateId == t.Id;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(a, b, hovered ? kCardHover : kCardBg, 10.0f);
            const float artBottom = a.y + cardH * 0.5f;
            DrawTemplateArt(dl, ImVec2(a.x + 8, a.y + 8), ImVec2(b.x - 8, artBottom), t, 3.2f, TemplateThumbnail(t.Id));
            ImFont* font = ImGui::GetFont();
            const float fs = ImGui::GetFontSize();
            dl->AddText(font, fs * 1.1f, ImVec2(a.x + 12, artBottom + 8), IM_COL32(235, 236, 240, 255), t.Name.c_str());
            const ImU32 badge = t.Category == "Sample" ? IM_COL32(70, 170, 100, 255) : IM_COL32(80, 110, 170, 255);
            ImVec2 bs = ImGui::CalcTextSize(t.Category.c_str());
            ImVec2 ba(b.x - bs.x - 22, artBottom + 10);
            dl->AddRectFilled(ba, ImVec2(ba.x + bs.x + 12, ba.y + bs.y + 4), badge, 6.0f);
            dl->AddText(ImVec2(ba.x + 6, ba.y + 2), IM_COL32(255, 255, 255, 235), t.Category.c_str());
            ImVec4 clip(a.x, a.y, b.x, b.y - 6);
            dl->AddText(font, fs * 0.92f, ImVec2(a.x + 12, artBottom + 10 + fs * 1.5f), IM_COL32(150, 154, 162, 255), t.Description.c_str(), nullptr,
                        cardW - 24.0f, &clip);
            if (selected)
                dl->AddRect(a, b, ImGui::GetColorU32(kAccent), 10.0f, 0, 2.5f);
            else if (hovered)
                dl->AddRect(a, b, IM_COL32(255, 255, 255, 60), 10.0f, 0, 1.0f);
            if (i % columns == columns - 1)
                ImGui::Dummy(ImVec2(0, gap - ImGui::GetStyle().ItemSpacing.y));
            ImGui::PopID();
        }
        ImGui::EndChild();

        // Right panel: selected template + options
        ImGui::SameLine(0.0f, 20.0f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(kCardBg));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
        ImGui::BeginChild("##newproject", ImVec2(panelW, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
        // 403: every width in the panel comes from the panel's own width minus a scrollbar, not from the space left this frame: the
        // scrollbar follows the previous frame's content, so a template with a longer text (Architecture) was laid out without it in the
        // first frame and re-wrapped, with a smaller image and a shifted form, a frame later
        const float layoutW = ImGui::GetWindowWidth() - 2.0f * ImGui::GetStyle().WindowPadding.x - ImGui::GetStyle().ScrollbarSize;
        m_LayoutPanelW = layoutW;
        const float panelX = ImGui::GetCursorPosX();
        auto wrapped = [&](const char* text) {
            ImGui::PushTextWrapPos(panelX + layoutW);
            ImGui::TextUnformatted(text);
            ImGui::PopTextWrapPos();
        };
        const HubTemplate* t = Launcher::FindTemplate(m_TemplateId);
        if (t)
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 a = ImGui::GetCursorScreenPos();
            // Selected template: large 16:9 image
            const float artW = layoutW;
            const float artH = TemplateThumbnail(t->Id, true) ? std::round(artW * 9.0f / 16.0f) : 120.0f;
            DrawTemplateArt(dl, a, ImVec2(a.x + artW, a.y + artH), *t, 4.0f, TemplateThumbnail(t->Id, true));
            ImGui::Dummy(ImVec2(0, artH + 8.0f));
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.3f);
            ImGui::TextUnformatted(t->Name.c_str());
            ImGui::PopFont();
            ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
            wrapped(t->Description.c_str());
            ImGui::PopStyleColor();
            for (const auto& f : t->Features)
            {
                ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.55f, 1.0f), ICON_FA_CHECK);
                ImGui::SameLine();
                wrapped(f.c_str());
            }
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
        }
        ImGui::TextUnformatted("Project name");
        // Like Unity Hub: unless the user typed a name, the box shows the first free name at this location ("My Game", if taken "My Game (1)" ...)
        if (!m_NewNameEdited && !m_ShouldClose && --m_NewNameRefresh <= 0)
        {
            m_NewName = Launcher::UniqueProjectName(m_NewLocation, kDefaultProjectName);
            m_NewNameRefresh = 30;
        }
        char nameBuf[128];
        std::snprintf(nameBuf, sizeof(nameBuf), "%s", m_NewName.c_str());
        ImGui::SetNextItemWidth(layoutW);
        if (ImGui::InputText("##pname", nameBuf, sizeof(nameBuf)))
        {
            m_NewName = nameBuf;
            m_NewNameEdited = true;
        }
        ImGui::TextUnformatted("Location");
        char locBuf[512];
        std::snprintf(locBuf, sizeof(locBuf), "%s", m_NewLocation.c_str());
        ImGui::SetNextItemWidth(layoutW - 40.0f);
        if (ImGui::InputText("##ploc", locBuf, sizeof(locBuf)))
        {
            m_NewLocation = locBuf;
            m_NewNameRefresh = 0;
        }
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_FOLDER "##browse", ImVec2(40.0f - ImGui::GetStyle().ItemSpacing.x, 0)))
        {
            nfdu8char_t* out = nullptr;
            if (NFD_PickFolderU8(&out, m_NewLocation.c_str()) == NFD_OKAY && out)
            {
                m_NewLocation = out;
                m_NewNameRefresh = 0;
                NFD_FreePathU8(out);
            }
        }
        ImGui::Spacing();
        const char* backends[] = { "Jolt (fast, default)", "MuJoCo (articulated)" };
        ImGui::TextUnformatted("3D physics engine");
        ImGui::SetNextItemWidth(layoutW);
        ImGui::Combo("##physics", &m_PhysicsBackend, backends, 2);
        if (t && !t->Addons.empty())
        {
            ImGui::Checkbox("Install recommended addons", &m_InstallAddons);
            std::string list;
            for (auto& a : t->Addons) list += (list.empty() ? "" : ", ") + a;
            ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
            wrapped(list.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
        std::string why;
        const bool valid = Launcher::IsValidProjectName(m_NewName, &why);
        // If the typed name is taken the project is created with the next free number; the path below shows the real target
        // (once the project is created and the window closes the folder exists: the name does not jump to the next number, it stays as created)
        const std::string finalName = m_ShouldClose && !m_CreatedName.empty() ? m_CreatedName
                                    : valid ? Launcher::UniqueProjectName(m_NewLocation, m_NewName) : m_NewName;
        const fs::path target = fs::path(m_NewLocation) / finalName;
        if (!valid)
            ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", why.c_str());
        else
        {
            ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
            wrapped(target.string().c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Spacing();
        ImGui::BeginDisabled(!valid || !t);
        if (AccentButton(ICON_FA_ROCKET "  Create Project", ImVec2(layoutW, 40.0f)))
        {
            m_CreatedName = finalName;
            CreateFromTemplate(m_TemplateId, finalName, m_NewLocation, true);
            m_NewNameEdited = false;
            m_NewNameRefresh = 0;
        }
        ImGui::EndDisabled();
        if (!m_Status.empty() && m_StatusIsError)
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", m_Status.c_str());
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor();
    }

    // ---- Learn

    void ProjectHub::DrawLearnPage()
    {
        DrawHeader("Learn", "Guides for the editor and a searchable reference of every script function.");
        const auto& guides = Launcher::GetGuides();
        const float listW = 260.0f * m_UIScale;
        ImGui::BeginChild("##learnlist", ImVec2(listW, 0));
        for (int i = 0; i <= (int)guides.size(); ++i)
        {
            const bool api = i == (int)guides.size();
            const char* icon = api ? ICON_FA_BOOK : guides[(size_t)i].Icon.c_str();
            const char* title = api ? "Script API Reference" : guides[(size_t)i].Title.c_str();
            const char* summary = api ? "Every engine function available to scripts." : guides[(size_t)i].Summary.c_str();
            ImGui::PushID(i);
            ImVec2 a = ImGui::GetCursorScreenPos();
            const float h = 64.0f * m_UIScale;
            // The card fills the list's width left of its scrollbar (the scrollbar no longer covers the card's right edge)
            const float cardW = std::max(ImGui::GetContentRegionAvail().x - 4.0f, 40.0f);
            if (ImGui::InvisibleButton("##guide", ImVec2(cardW, h)))
                m_LearnTopic = i;
            const bool hovered = ImGui::IsItemHovered();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(a, ImVec2(a.x + cardW, a.y + h), m_LearnTopic == i ? IM_COL32(40, 62, 98, 255) : hovered ? kCardHover : kCardBg, 8.0f);
            dl->AddText(ImVec2(a.x + 12, a.y + 10), IM_COL32(140, 180, 255, 255), icon);
            // Title and summary end with "..." when they do not fit (the whole summary is the hover tooltip)
            const float textW = cardW - 40.0f - 10.0f;
            auto fit = [textW](const char* text) {
                std::string s = text;
                if (ImGui::CalcTextSize(s.c_str()).x <= textW)
                    return s;
                const float dotsW = ImGui::CalcTextSize("...").x;
                while (!s.empty() && ImGui::CalcTextSize(s.c_str()).x + dotsW > textW)
                    s.pop_back();
                while (!s.empty() && (s.back() == ' ' || s.back() == ',' || ((unsigned char)s.back() & 0xC0) == 0x80))
                    s.pop_back();
                if (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0xC0)
                    s.pop_back();   // a cut multi-byte character
                return s + "...";
            };
            const std::string titleFit = fit(title), summaryFit = fit(summary);
            dl->AddText(ImVec2(a.x + 40, a.y + 9), IM_COL32(235, 236, 240, 255), titleFit.c_str());
            dl->AddText(ImVec2(a.x + 40, a.y + 32), IM_COL32(140, 144, 152, 255), summaryFit.c_str());
            if (hovered && (summaryFit != summary || titleFit != title) && ImGui::BeginTooltip())
            {
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
                ImGui::TextUnformatted(title);
                ImGui::TextDisabled("%s", summary);
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
            ImGui::Dummy(ImVec2(0, 2));
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::SameLine(0.0f, 20.0f);
        // Every guide has its own window: it opens at its top (it used to open where the last one was scrolled to) and is still where it was left when one
        // comes back to it
        ImGui::BeginChild(("##learnbody" + std::to_string(m_LearnTopic)).c_str(), ImVec2(0, 0));
        if (m_LearnTopic >= (int)guides.size())
        {
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
            ImGui::TextUnformatted("Script API Reference");
            ImGui::PopFont();
            Launcher::DrawApiReference(m_ApiSearch);
        }
        else
        {
            const auto& g = guides[(size_t)m_LearnTopic];
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
            ImGui::Text("%s  %s", g.Icon.c_str(), g.Title.c_str());
            ImGui::PopFont();
            ImGui::Separator();
            Launcher::DrawMarkup(g.Body);
        }
        ImGui::EndChild();
    }

    // ---- Addons

    void ProjectHub::DrawAddonsPage()
    {
        DrawHeader("Addons", "Built-in addons. Add one to any of your projects here, or from Addons > Addon Manager inside the editor.");
        const auto& catalog = AddonManager::GetCatalog();
        if (catalog.empty())
        {
            ImGui::TextDisabled("The addon catalog (Resources/Addons) is empty.");
            return;
        }
        // 387: add-ons installed in projects (like Unreal's Fab / Vault: the card shows which projects have it and adds it to a project
        // without opening the editor). The page used to be only a showcase: the cards offered no way to install
        if (m_AddonInstallsDirty)
        {
            m_AddonInstalls.clear();
            for (const auto& p : m_Projects)
                if (!p.Missing)
                    m_AddonInstalls[p.Path.string()] = AddonManager::InstalledIdsIn(p.Path);
            m_AddonInstallsDirty = false;
        }
        auto installedIn = [&](const std::string& id) {
            std::vector<const ProjectInfo*> list;
            for (const auto& p : m_Projects)
                if (auto it = m_AddonInstalls.find(p.Path.string()); it != m_AddonInstalls.end() &&
                    std::find(it->second.begin(), it->second.end(), id) != it->second.end())
                    list.push_back(&p);
            return list;
        };
        if (!m_AddonStatus.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, m_AddonStatusError ? ImVec4(1.0f, 0.45f, 0.4f, 1.0f) : ImVec4(0.45f, 0.85f, 0.5f, 1.0f));
            ImGui::TextWrapped("%s", m_AddonStatus.c_str());
            ImGui::PopStyleColor();
            ImGui::Spacing();
        }
        const float cardW = 360.0f * m_UIScale, cardH = 178.0f * m_UIScale, gap = 14.0f;
        const int columns = std::max(1, (int)((ImGui::GetContentRegionAvail().x + gap) / (cardW + gap)));
        for (int i = 0; i < (int)catalog.size(); ++i)
        {
            const auto& m = catalog[(size_t)i];
            if (i % columns != 0)
                ImGui::SameLine(0.0f, gap);
            ImGui::PushID(i);
            ImVec2 a = ImGui::GetCursorScreenPos();
            ImVec2 b(a.x + cardW, a.y + cardH);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImFont* font = ImGui::GetFont();
            const float fs = ImGui::GetFontSize();
            dl->AddRectFilled(a, b, kCardBg, 10.0f);
            dl->AddText(font, fs * 1.9f, ImVec2(a.x + 16, a.y + 16), IM_COL32(120, 180, 255, 255), ICON_FA_PUZZLE_PIECE);
            dl->AddText(font, fs * 1.1f, ImVec2(a.x + 64, a.y + 14), IM_COL32(235, 236, 240, 255), m.Name.c_str());
            std::string sub = "v" + m.Version + "  |  " + m.Category + "  |  " + m.Author;
            dl->AddText(ImVec2(a.x + 64, a.y + 38), IM_COL32(130, 134, 142, 255), sub.c_str());
            const float footerH = ImGui::GetFrameHeight() + 16.0f;
            // The description only in whole lines (the last line is not cut in half)
            const float descTop = a.y + 66.0f, descSize = fs * 0.92f;
            const float lineH = descSize;   // ImDrawList::AddText's line spacing is the font size
            const float lines = std::floor((b.y - footerH - 4.0f - descTop) / lineH);
            ImVec4 clip(a.x, a.y, b.x, descTop + std::max(lines, 1.0f) * lineH);
            dl->AddText(font, descSize, ImVec2(a.x + 16, descTop), IM_COL32(150, 154, 162, 255), m.Description.c_str(), nullptr, cardW - 32.0f, &clip);
            // The full description on hover when it does not fit
            if (font->CalcTextSizeA(descSize, FLT_MAX, cardW - 32.0f, m.Description.c_str()).y > clip.w - descTop + 0.5f &&
                ImGui::IsMouseHoveringRect(ImVec2(a.x, descTop), ImVec2(b.x, clip.w)) && ImGui::IsWindowHovered())
            {
                ImGui::SetNextWindowSize(ImVec2(cardW, 0.0f));
                ImGui::BeginTooltip();
                ImGui::TextWrapped("%s", m.Description.c_str());
                ImGui::EndTooltip();
            }
            // Bottom line: the projects it is installed in and "Add to Project"
            const auto inProjects = installedIn(m.Id);
            const float footerY = b.y - footerH + 8.0f;
            std::string where = inProjects.empty() ? std::string("Not in any of your projects")
                              : inProjects.size() == 1 ? "Installed in " + inProjects[0]->Name
                                                       : "Installed in " + std::to_string(inProjects.size()) + " projects";
            const float buttonW = ImGui::CalcTextSize(ICON_FA_PLUS "  Add to Project").x + ImGui::GetStyle().FramePadding.x * 2.0f;
            ImGui::SetCursorScreenPos(ImVec2(b.x - 12.0f - buttonW, footerY));
            ImGui::PushStyleColor(ImGuiCol_Button, kAccentDim);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccent);
            if (ImGui::Button(ICON_FA_PLUS "  Add to Project"))
                ImGui::OpenPopup("##addto");
            ImGui::PopStyleColor(2);
            ImVec4 whereClip(a.x, a.y, b.x - buttonW - 24.0f, b.y);
            dl->AddText(font, fs * 0.92f, ImVec2(a.x + 16, footerY + ImGui::GetStyle().FramePadding.y), inProjects.empty() ? IM_COL32(120, 124, 132, 255) : IM_COL32(110, 200, 130, 255),
                        where.c_str(), nullptr, 0.0f, &whereClip);
            if (inProjects.size() > 1 && ImGui::IsMouseHoveringRect(ImVec2(a.x + 16, footerY), ImVec2(b.x - buttonW - 24.0f, footerY + ImGui::GetFrameHeight())))
            {
                ImGui::BeginTooltip();
                for (const auto* p : inProjects)
                    ImGui::TextUnformatted(p->Name.c_str());
                ImGui::EndTooltip();
            }
            if (ImGui::BeginPopup("##addto"))
            {
                ImGui::TextDisabled("Add %s to", m.Name.c_str());
                ImGui::Separator();
                int shown = 0;
                for (const auto& p : m_Projects)
                {
                    if (p.Missing)
                        continue;
                    ++shown;
                    const bool has = std::find(inProjects.begin(), inProjects.end(), &p) != inProjects.end();
                    ImGui::PushID(p.Path.string().c_str());
                    std::string label = std::string(has ? ICON_FA_CHECK "  " : "     ") + p.Name;
                    if (ImGui::Selectable(label.c_str(), false, has ? ImGuiSelectableFlags_Disabled : 0))
                    {
                        std::string err;
                        if (AddonManager::InstallInto(p.Path, m.Id, &err))
                        {
                            m_AddonStatus = m.Name + " was added to " + p.Name + ". It loads the next time the project opens in the editor.";
                            m_AddonStatusError = false;
                        }
                        else
                        {
                            m_AddonStatus = "Could not add " + m.Name + " to " + p.Name + ": " + err;
                            m_AddonStatusError = true;
                        }
                        m_AddonInstallsDirty = true;
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s%s", p.Path.string().c_str(), has ? "\nAlready installed" : "");
                    ImGui::PopID();
                }
                if (shown == 0)
                    ImGui::TextDisabled("No projects yet: create or add one on the Projects page.");
                ImGui::EndPopup();
            }
            // Card area (layout: the grid's next card goes next to / under it)
            ImGui::SetCursorScreenPos(a);
            ImGui::Dummy(ImVec2(cardW, cardH));
            if (i % columns == columns - 1)
                ImGui::Dummy(ImVec2(0, gap - ImGui::GetStyle().ItemSpacing.y));
            ImGui::PopID();
        }
    }

    // ---- Settings

    void ProjectHub::DrawSettingsPage()
    {
        DrawHeader("Settings", nullptr);
        // As wide as the window, like the other pages (720 pixels left more than half of a maximized window empty)
        ImGui::BeginChild("##settings", ImVec2(0, 0));
        ImGui::SeparatorText("Projects");
        ImGui::TextUnformatted("Default location for new projects");
        char locBuf[512];
        std::snprintf(locBuf, sizeof(locBuf), "%s", m_DefaultLocation.c_str());
        ImGui::SetNextItemWidth(-40.0f);
        if (ImGui::InputText("##defloc", locBuf, sizeof(locBuf)))
        {
            m_DefaultLocation = locBuf;
            SaveConfig();
        }
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_FOLDER "##defbrowse", ImVec2(-1, 0)))
        {
            nfdu8char_t* out = nullptr;
            if (NFD_PickFolderU8(&out, m_DefaultLocation.c_str()) == NFD_OKAY && out)
            {
                m_DefaultLocation = out;
                NFD_FreePathU8(out);
                SaveConfig();
            }
        }
        if (ImGui::Checkbox("Show projects whose folder is missing", &m_ShowMissing))
            SaveConfig();
        if (ImGui::Button(ICON_FA_TRASH "  Clear project list"))
        {
            m_Projects.clear();
            SaveConfig();
        }
        ImGui::SeparatorText("Appearance");
        if (ImGui::SliderFloat("UI Scale", &m_UIScale, 0.75f, 1.75f, "%.2fx"))
            SaveConfig();
        // Platform modules (Unity Hub "Installs > Modules"): which platforms this computer can build for, and what to install if missing
        ImGui::SeparatorText("Platform Modules");
        ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
        ImGui::TextWrapped("Build support for each platform (no consoles). Build Settings > Build All Ready Platforms builds every "
                           "platform marked Ready in one click.");
        ImGui::PopStyleColor();
        if (ImGui::BeginTable("##modules", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Platform", ImGuiTableColumnFlags_WidthFixed, 150.0f * m_UIScale);
            ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthFixed, 120.0f * m_UIScale);
            ImGui::TableSetupColumn("Toolchain");
            for (const auto& m : PlatformModules::Detect())
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(m.Platform.c_str());
                ImGui::TableNextColumn();
                const bool ready = m.State == PlatformModules::Status::Ready;
                const ImVec4 col = ready ? ImVec4(0.35f, 0.85f, 0.45f, 1.0f)
                                 : m.State == PlatformModules::Status::Missing ? ImVec4(0.98f, 0.72f, 0.25f, 1.0f) : kTextDim;
                ImGui::TextColored(col, "%s %s", ready ? ICON_FA_CIRCLE_CHECK : m.State == PlatformModules::Status::Missing ? ICON_FA_TRIANGLE_EXCLAMATION : ICON_FA_CIRCLE_INFO,
                                   PlatformModules::StatusName(m.State));
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s", m.Toolchain.c_str());
                ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
                if (!m.Detail.empty())
                    ImGui::TextWrapped("%s", m.Detail.c_str());
                if (!m.Install.empty())
                    ImGui::TextWrapped("Install: %s", m.Install.c_str());
                ImGui::PopStyleColor();
            }
            ImGui::EndTable();
        }
        ImGui::SeparatorText("About");
        ImGui::Text("Conqueror's Engine %s", EngineVersion);
        ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
        ImGui::TextWrapped("Rendering: OpenGL 4.6 (shaders compiled through SPIR-V). Scripting: ConquerorScript (JIT), LuaQ, C#, Python, Java, "
                           "C++, C, Rust, Zig, Visual Scripting. Physics: Jolt and MuJoCo (3D), Box2D (2D).");
        ImGui::TextWrapped("Third-party: Dear ImGui, ImGuizmo, imnodes, GLFW, glad, glm, EnTT, yaml-cpp, spdlog, stb, FreeType, Assimp, "
                           "Jolt Physics, Box2D, MuJoCo, Luau, sljit, glslang, SPIRV-Cross, Native File Dialog.");
        ImGui::PopStyleColor();
        ImGui::Spacing();
        ImGui::TextDisabled("Hub settings: %s", m_ConfigFile.string().c_str());
        ImGui::EndChild();
    }

    // ------------------------------------------------------------------ Automation

    void ProjectHub::RegisterAutomation()
    {
        Automation::RegisterCommand("hub", [this](const Automation::CommandArgs& a, std::string& err) {
            // hub page <projects|new|learn|addons|settings> | template <id> | create <template> <name> <location>
            //     | expect_projects <n> | search <text> | learn <index> | view <grid|list>
            if (a.size() < 2) { err = "hub page|template|create|expect_projects|search|learn|view"; return false; }
            if (a[1] == "page" && a.size() > 2)
            {
                static const char* names[] = { "projects", "new", "learn", "addons", "settings", "installs" };
                for (int i = 0; i < 6; ++i)
                    if (a[2] == names[i]) { m_Page = (Page)i; return true; }
                err = "unknown page";
                return false;
            }
            if (a[1] == "template" && a.size() > 2)
            {
                const HubTemplate* t = Launcher::FindTemplate(a[2]);
                m_TemplateId = a[2];
                if (t)
                    m_Industry = t->Industry;
                return t != nullptr;
            }
            if (a[1] == "create" && a.size() > 4)
            {
                if (!CreateFromTemplate(a[2], a[3], a[4], false)) { err = m_Status; return false; }
                return true;
            }
            // Same as create, then opens the project in the editor like the Create Project button (the Launcher starts the editor and closes):
            // CI checks that the editor really comes up from the Launcher (Tools/Release/check_launcher_opens_editor.sh)
            if (a[1] == "create_open" && a.size() > 4)
            {
                if (!CreateFromTemplate(a[2], a[3], a[4], true)) { err = m_Status; return false; }
                return true;
            }
            // Automatic name of the New Project page (test): location, expected name, creating with the name in the box
            if (a[1] == "location" && a.size() > 2)
            {
                m_NewLocation = a[2];
                m_NewNameEdited = false;
                m_NewNameRefresh = 0;
                return true;
            }
            if (a[1] == "expect_name" && a.size() > 2)
            {
                if (m_NewName != a[2]) { err = "project name is '" + m_NewName + "'"; return false; }
                return true;
            }
            if (a[1] == "create_named")
            {
                if (!CreateFromTemplate(m_TemplateId, Launcher::UniqueProjectName(m_NewLocation, m_NewName), m_NewLocation, false)) { err = m_Status; return false; }
                m_NewNameRefresh = 0;
                return true;
            }
            if (a[1] == "expect_projects" && a.size() > 2)
            {
                int n = (int)VisibleProjects().size();
                if (n != std::atoi(a[2].c_str())) { err = "projects " + std::to_string(n); return false; }
                return true;
            }
            // hub open_check <visible index> <project name>: opens that card exactly like a click and checks that the launch command names the
            // project of the card (Liste 1: clicking the 2nd card opened the 1st: OpenProject kept a reference into m_Projects); then forgets the launch
            if (a[1] == "open_check" && a.size() > 3)
            {
                const auto vis = VisibleProjects();
                const int at = std::atoi(a[2].c_str());
                if (at < 0 || at >= (int)vis.size()) { err = "no card " + a[2]; return false; }
                const ProjectInfo& card = m_Projects[(size_t)vis[(size_t)at]];
                if (card.Name != a[3]) { err = "card " + a[2] + " is " + card.Name; return false; }
                const std::string wantPath = card.Path.string();
                OpenProject(card);
                const bool ok = m_LaunchCommand.find("\"" + wantPath + "\"") != std::string::npos;
                const std::string got = m_LaunchCommand;
                m_LaunchCommand.clear();
                m_ShouldClose = false;
                m_ProjectSelected = false;
                if (!ok) { err = "opened " + got + " instead of " + wantPath; return false; }
                return true;
            }
            if (a[1] == "search") { m_Search = a.size() > 2 ? a[2] : ""; return true; }
            // 387: hub addon_expect <project name> <add-on id> <0|1>: whether the add-on is installed in that project's Packages folder
            if (a[1] == "addon_expect" && a.size() > 4)
            {
                for (const auto& p : m_Projects)
                    if (p.Name == a[2])
                    {
                        const auto ids = AddonManager::InstalledIdsIn(p.Path);
                        const bool has = std::find(ids.begin(), ids.end(), a[3]) != ids.end();
                        if (has != (a[4] == "1")) { err = a[3] + (has ? " is installed in " : " is not installed in ") + a[2]; return false; }
                        return true;
                    }
                err = "no project " + a[2];
                return false;
            }
            // 304: hub expect_hover <card index | -1> / expect_tip <0|1>: the project card drawn under the cursor in the last frame and the path tooltip
            if (a[1] == "expect_hover" && a.size() > 2)
            {
                const int want = std::atoi(a[2].c_str());
                if (m_HoverCard != want) { err = "hovered card " + std::to_string(m_HoverCard) + " (pointer moved: " + (m_PointerMoved ? "yes" : "no") + ")"; return false; }
                return true;
            }
            if (a[1] == "expect_page" && a.size() > 2)
            {
                static const char* names[] = { "projects", "new", "learn", "addons", "settings", "installs" };
                if (a[2] != names[(int)m_Page]) { err = std::string("page is ") + names[(int)m_Page]; return false; }
                return true;
            }
            if (a[1] == "expect_tip" && a.size() > 2)
            {
                const bool want = a[2] == "1";
                if (m_TipShown != want) { err = std::string("card tooltip ") + (m_TipShown ? "shown" : "hidden"); return false; }
                return true;
            }
            if (a[1] == "layout_stable" && a.size() > 2)
            {
                // 403: over the next N frames the template cards and the right panel keep their width while the industry stays the same
                // (switching Games -> Architecture laid the card out narrower and the panel without its scrollbar for a frame)
                auto prev = std::make_shared<std::tuple<std::string, float, float>>();
                Automation::AddFrameCheck("hub layout stable", std::max(1, std::atoi(a[2].c_str())), [this, prev](uint32_t, uint32_t, std::string& e) {
                    auto& [ind, cw, pw] = *prev;
                    if (!ind.empty() && ind == m_LayoutIndustry && (std::abs(cw - m_LayoutCardW) > 0.01f || std::abs(pw - m_LayoutPanelW) > 0.01f))
                    {
                        e = "New Project layout changed without a new industry: card " + std::to_string(cw) + " -> " + std::to_string(m_LayoutCardW) +
                            ", panel " + std::to_string(pw) + " -> " + std::to_string(m_LayoutPanelW);
                        return false;
                    }
                    *prev = { m_LayoutIndustry, m_LayoutCardW, m_LayoutPanelW };
                    return true;
                });
                return true;
            }
            if (a[1] == "learn" && a.size() > 2) { m_LearnTopic = std::atoi(a[2].c_str()); return true; }
            if (a[1] == "view" && a.size() > 2) { m_GridView = a[2] == "grid"; return true; }
            if (a[1] == "api_search") { m_ApiSearch = a.size() > 2 ? a[2] : ""; return true; }
            err = "unknown hub command";
            return false;
        });
    }
}
