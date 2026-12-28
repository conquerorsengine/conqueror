#include "Renderer/GraphicsAPIs/OpenGL/OpenGLShader.h"
#include "ImGuiLayer.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Core/Application.h"
#include "Core/Events/ApplicationEvent.h"
#include "Core/Input/Input.h"
#include "Core/KeyCodes.h"
#include "Core/MouseCodes.h"
#include "Core/Automation/Automation.h"
#include "Core/Utils/FileSystem.h"
#include "Core/Utils/Platform.h"
#include "Renderer/RHI/GraphicsContext.h"
#include "Renderer/RHI/RendererAPI.h"

#include <glad/glad.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <unordered_map>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include <GLFW/glfw3.h>

namespace Conqueror
{
    // app_window_size (tests) on a maximized window: some window managers restore it frames later, to a size of their own. The wanted size is asked for again then
    struct WantedWindowSize { int Width = 0, Height = 0, Frames = 0; };
    static WantedWindowSize s_WantedSize;
    static void KeepWantedSize()
    {
        if (s_WantedSize.Frames <= 0)
            return;
        --s_WantedSize.Frames;
        auto* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
        int width = 0, height = 0;
        glfwGetWindowSize(window, &width, &height);
        if (!glfwGetWindowAttrib(window, GLFW_MAXIMIZED) && (width != s_WantedSize.Width || height != s_WantedSize.Height))
            glfwSetWindowSize(window, s_WantedSize.Width, s_WantedSize.Height);
    }

    ImGuiLayer::ImGuiLayer()
        : Layer("ImGuiLayer")
    {
    }

    void ImGuiLayer::OnAttach()
    {
        // layout_jumps clear | expect [most allowed]: no panel, popup or table column changes its width by itself in the frames after it appears (WatchPanelLayouts)
        Automation::RegisterCommand("layout_jumps", [](const Automation::CommandArgs& a, std::string& err) {
            if (a.size() > 1 && a[1] == "clear") { ClearLayoutJumps(); return true; }
            if (a.size() > 1 && a[1] == "expect")
            {
                const auto& jumps = GetLayoutJumps();
                for (const std::string& j : jumps)
                    Automation::Report("LAYOUT JUMP " + j);
                Automation::Report("LAYOUT JUMPS " + std::to_string(jumps.size()));
                if ((int)jumps.size() > (a.size() > 2 ? std::atoi(a[2].c_str()) : 0)) { err = jumps.front(); return false; }
                return true;
            }
            err = "layout_jumps clear | expect [most allowed]";
            return false;
        });
        // app_window_size <w> <h>: the size of the operating system window (to try what happens while the window
        // grows at startup)
        Automation::RegisterCommand("app_window_size", [](const Automation::CommandArgs& a, std::string& err) {
            if (a.size() < 3) { err = "app_window_size <w> <h>"; return false; }
            auto* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
            const int width = std::stoi(a[1]), height = std::stoi(a[2]);
            s_WantedSize = {};
            if (glfwGetWindowAttrib(window, GLFW_MAXIMIZED))
            {
                glfwRestoreWindow(window);
                s_WantedSize = { width, height, 60 };
            }
            glfwSetWindowSize(window, width, height);
            return true;
        });
        // Setup Dear ImGui context
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        // The window layout is kept beside the program; where that folder is read-only (.deb, .rpm, AppImage, Program Files) in the user's own
        if (std::error_code ec; !FileSystem::IsWritableDirectory(std::filesystem::current_path(ec).string()))
        {
            static std::string s_Ini;
            const std::filesystem::path dir = std::filesystem::path(Platform::GetUserAppDataDirectory()) / "ConquerorEngine";
            std::filesystem::create_directories(dir, ec);
            s_Ini = (dir / "imgui.ini").string();
            io.IniFilename = s_Ini.c_str();
        }
        // Multi-viewport needs extra GL contexts; platform windows are off on the back ends with a translation layer
        // (Vulkan / D3D11)
        const bool translated = RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL;
#if defined(CQ_PLATFORM_OHOS)
        // HarmonyOS: a single window (the XComponent surface), no extra platform window can be opened; panels must not be
        // dragged out of the main window
        constexpr bool singleWindow = true;
#else
        constexpr bool singleWindow = false;
#endif
        if (!translated && !singleWindow)
            io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

        CQ_CORE_INFO("ImGui: Loading fonts...");
        LoadFonts();

        CQ_CORE_INFO("ImGui: Setting up style...");
        ImGui::StyleColorsDark();
        SetDarkThemeColors();

        // With multi-viewport, the platform windows look the same as the main window
        ImGuiStyle& style = ImGui::GetStyle();
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            style.WindowRounding = 0.0f;
            style.Colors[ImGuiCol_WindowBg].w = 1.0f;
        }

        CQ_CORE_INFO("ImGui: Initializing platform backends...");

        Application& app = Application::Get();
        GLFWwindow* window = static_cast<GLFWwindow*>(app.GetWindow().GetNativeWindow());

        // Setup Platform/Renderer backends
        [[maybe_unused]] bool glfwInitResult = translated ? ImGui_ImplGlfw_InitForOther(window, true) : ImGui_ImplGlfw_InitForOpenGL(window, true);
        CQ_CORE_ASSERT(glfwInitResult, "Failed to initialize ImGui GLFW backend!");
        
        // The GLSL version by the context (ES: 300 es, 3.3 core: 330); the emulated back ends offer
        // the 4.5 surface
        [[maybe_unused]] bool openglInitResult = ImGui_ImplOpenGL3_Init(GLProfile::ImGuiGLSLVersion());
        CQ_CORE_ASSERT(openglInitResult, "Failed to initialize ImGui OpenGL3 backend!");

        CQ_CORE_INFO("ImGui: Initialization complete");
    }

    ImFont* ImGuiLayer::s_Fonts[(int)ImGuiLayer::FontRole::Count] = {};

    ImFont* ImGuiLayer::GetFont(FontRole role)
    {
        ImFont* f = s_Fonts[(int)role];
        return f ? f : ImGui::GetFont();
    }

    void ImGuiLayer::LoadFonts()
    {
        ImGuiIO& io = ImGui::GetIO();
        const float baseSize = 16.0f;

        auto resolve = [](const char* relative) -> std::string
        {
            std::string path = FileSystem::ResolveResourcePath(relative);
            std::error_code ec;
            return std::filesystem::exists(path, ec) ? path : std::string();
        };

        const std::string regularPath = resolve("Resources/Fonts/opensans/OpenSans-Regular.ttf");
        const std::string boldPath = resolve("Resources/Fonts/opensans/OpenSans-Bold.ttf");
        const std::string iconPath = resolve("Resources/Fonts/fontawesome/fa-solid-900.ttf");
        const std::string monoPath = resolve("Resources/Fonts/jetbrainsmono/JetBrainsMono-Regular.ttf");

        auto addWithIcons = [&](const std::string& path, float size) -> ImFont*
        {
            ImFont* font = nullptr;
            if (!path.empty())
                font = io.Fonts->AddFontFromFileTTF(path.c_str(), size);
            if (!font)
            {
                ImFontConfig cfg;
                cfg.SizePixels = size;
                font = io.Fonts->AddFontDefault(&cfg);
            }
            if (!iconPath.empty())
            {
                // The icons are merged into the same font: the ICON_FA_* macros can be used inside
                // text
                ImFontConfig iconCfg;
                iconCfg.MergeMode = true;
                iconCfg.PixelSnapH = true;
                iconCfg.GlyphMinAdvanceX = size * 1.1f;
                iconCfg.GlyphOffset = ImVec2(0.0f, 1.0f);
                io.Fonts->AddFontFromFileTTF(iconPath.c_str(), size * 0.88f, &iconCfg);
            }
            return font;
        };

        s_Fonts[(int)FontRole::Regular] = addWithIcons(regularPath, baseSize);
        s_Fonts[(int)FontRole::Bold] = addWithIcons(boldPath.empty() ? regularPath : boldPath, baseSize);
        s_Fonts[(int)FontRole::Large] = addWithIcons(boldPath.empty() ? regularPath : boldPath, baseSize * 1.35f);
        s_Fonts[(int)FontRole::Mono] = !monoPath.empty() ? io.Fonts->AddFontFromFileTTF(monoPath.c_str(), baseSize * 0.95f) : nullptr;
        if (!s_Fonts[(int)FontRole::Mono])
            s_Fonts[(int)FontRole::Mono] = s_Fonts[(int)FontRole::Regular];

        io.FontDefault = s_Fonts[(int)FontRole::Regular];
        if (regularPath.empty())
            CQ_CORE_WARN("ImGui: OpenSans not found (Resources/Fonts/opensans), using the built-in font");
        if (iconPath.empty())
            CQ_CORE_WARN("ImGui: Font Awesome not found (Resources/Fonts/fontawesome), icons disabled");
    }

    void ImGuiLayer::OnDetach()
    {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }

    void ImGuiLayer::OnEvent(Event& e)
    {
        if (m_BlockEvents)
        {
            ImGuiIO& io = ImGui::GetIO();
            e.Handled |= e.IsInCategory(EventCategoryMouse) & io.WantCaptureMouse;
            e.Handled |= e.IsInCategory(EventCategoryKeyboard) & io.WantCaptureKeyboard;
        }
    }

    namespace
    {
        // Liste 6 item 1: ImGui's keyboard navigation frame (a blue frame around the focused widget) only after a navigation key. A field
        // focused by the program (ImGui::SetKeyboardFocusHere: the search box of Add Component, of the Hierarchy "+" menu and of the
        // other search popups when they open) counts as activated by navigation, and InputText then made the frame visible: the search
        // box opened blue-selected. Typing still goes into the focused field; the arrow keys, Tab, Page Up / Down, Home / End and a gamepad
        // still show the frame (378: add_component_hover_no_nav)
        bool s_NavCursorWasVisible = false;
        int s_LastNavKeyFrame = -1000;
        void NoteNavigationKeys()
        {
            static const ImGuiKey navKeys[] = { ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_Tab,
                                                ImGuiKey_PageUp, ImGuiKey_PageDown, ImGuiKey_Home, ImGuiKey_End,
                                                ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadRight,
                                                ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown, ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight };
            for (ImGuiKey k : navKeys)
                if (ImGui::IsKeyDown(k))
                    s_LastNavKeyFrame = ImGui::GetFrameCount();
        }

        void KeepNavCursorForNavigationKeys()
        {
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (!g)
                return;
            NoteNavigationKeys();
            // The navigation move a key starts is applied in the next frame(s): a few frames of grace after the key
            if (g->NavCursorVisible && !s_NavCursorWasVisible && ImGui::GetFrameCount() - s_LastNavKeyFrame > 3)
                ImGui::SetNavCursorVisible(false);
            s_NavCursorWasVisible = g->NavCursorVisible;
        }

        // The check above runs after the frame is laid out, so the first frame of a menu whose search box takes the focus was still drawn with
        // the blue frame (a flash of one frame at every opening). ImGui may therefore make the cursor visible by itself only shortly after a
        // navigation key; while it is visible the option stays on, so a mouse click still hides it
        void AllowNavCursorForNavigationKeys()
        {
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (!g)
                return;
            NoteNavigationKeys();
            g->IO.ConfigNavCursorVisibleAuto = g->NavCursorVisible || ImGui::GetFrameCount() - s_LastNavKeyFrame <= 3;
        }
    }

    namespace
    {
        bool s_DisplayOverride = false;
        ImVec2 s_OverrideSize, s_OverrideScale;
        bool s_ClearFrame = false;
        ImU32 s_ClearColor = 0;
    }

    void ImGuiLayer::ClearThisFrame(int styleColor)
    {
        s_ClearFrame = true;
        s_ClearColor = ImGui::GetColorU32((ImGuiCol)styleColor);
    }

    void ImGuiLayer::OverrideNextDisplaySize(float width, float height, float fbScaleX, float fbScaleY)
    {
        s_DisplayOverride = true;
        s_OverrideSize = ImVec2(width, height);
        s_OverrideScale = ImVec2(fbScaleX, fbScaleY);
    }

    namespace
    {
        // The picture EndInto draws for a window without a context of its own
        GLuint s_IntoTexture = 0, s_IntoFramebuffer = 0;
        int s_IntoWidth = 0, s_IntoHeight = 0;

        void DropIntoPicture()
        {
            if (s_IntoFramebuffer)
                glDeleteFramebuffers(1, &s_IntoFramebuffer);
            if (s_IntoTexture)
                glDeleteTextures(1, &s_IntoTexture);
            s_IntoFramebuffer = s_IntoTexture = 0;
            s_IntoWidth = s_IntoHeight = 0;
        }
    }

    bool ImGuiLayer::EndInto(void* nativeWindow, float clearR, float clearG, float clearB, float clearA)
    {
        KeepNavCursorForNavigationKeys();
        ImGui::Render();
        GLFWwindow* target = static_cast<GLFWwindow*>(nativeWindow);
        if (GraphicsContext* graphics = Application::Get().GetWindow().GetGraphicsContext(); graphics && !graphics->HasWindowContexts())
        {
            int width = 0, height = 0;
            glfwGetFramebufferSize(target, &width, &height);
            if (width <= 0 || height <= 0)
                return false;
            if (width != s_IntoWidth || height != s_IntoHeight)
            {
                DropIntoPicture();
                glGenTextures(1, &s_IntoTexture);
                glBindTexture(GL_TEXTURE_2D, s_IntoTexture);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glBindTexture(GL_TEXTURE_2D, 0);
                glGenFramebuffers(1, &s_IntoFramebuffer);
                glBindFramebuffer(GL_FRAMEBUFFER, s_IntoFramebuffer);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_IntoTexture, 0);
                s_IntoWidth = width;
                s_IntoHeight = height;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, s_IntoFramebuffer);
            glViewport(0, 0, width, height);
            glDisable(GL_SCISSOR_TEST);
            glClearColor(clearR, clearG, clearB, clearA);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            const bool shown = graphics->ShowInWindow(target, s_IntoTexture, nullptr);
            glFinish();   // handed to the screen now: the main window's next frame may be seconds away
            OpenGLShader::ForgetCurrentProgram();
            return shown;
        }
        GLFWwindow* previous = glfwGetCurrentContext();
        glfwMakeContextCurrent(target);
        int fbw = 0, fbh = 0;
        glfwGetFramebufferSize(target, &fbw, &fbh);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbw, fbh);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(clearR, clearG, clearB, clearA);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(target);
        glfwMakeContextCurrent(previous);
        OpenGLShader::ForgetCurrentProgram();
        if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
            ImGui::UpdatePlatformWindows();
        return true;
    }

    void ImGuiLayer::ForgetWindow(void* nativeWindow)
    {
        if (GraphicsContext* graphics = Application::Get().GetWindow().GetGraphicsContext(); graphics && !graphics->HasWindowContexts())
        {
            DropIntoPicture();
            graphics->ReleaseWindow(static_cast<GLFWwindow*>(nativeWindow));
        }
    }

    void ImGuiLayer::Begin()
    {
        KeepWantedSize();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        if (s_DisplayOverride)
        {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = s_OverrideSize;
            io.DisplayFramebufferScale = s_OverrideScale;
            s_DisplayOverride = false;
        }
        Automation::InjectImGuiInput();
        Automation::BeforeImGuiNewFrame();
        ImGui::NewFrame();
        // 378: the keyboard navigation cursor (a blue frame) shows only while navigating with the keyboard; it hides when the mouse
        // moves. In a popup whose search box was given focus (Add Component), moving the mouse over a category used to show the
        // submenu's first item selected with a blue frame (ImGui hides the cursor only on a click); the arrow keys still show the cursor
        if (ImGui::GetIO().MouseDelta.x != 0.0f || ImGui::GetIO().MouseDelta.y != 0.0f)
            ImGui::SetNavCursorVisible(false);
        AllowNavCursorForNavigationKeys();
        ImGuizmo::BeginFrame();
    }

    namespace { bool s_SkipPresent = false; }

    void ImGuiLayer::RequestSkipPresent() { s_SkipPresent = true; }

    bool ImGuiLayer::ConsumeSkipPresent()
    {
        const bool skip = s_SkipPresent;
        s_SkipPresent = false;
        return skip;
    }

    namespace { std::vector<std::string> s_LayoutJumps; }

    const std::vector<std::string>& ImGuiLayer::GetLayoutJumps() { return s_LayoutJumps; }
    void ImGuiLayer::ClearLayoutJumps() { s_LayoutJumps.clear(); }

    // ImGui decides whether a window has a scrollbar from the content height of its PREVIOUS frame. A panel that opens for the first time (or whose content
    // grows or shrinks, like the Inspector with another object selected) is laid out once at the wrong width and only the next frame is right: the panel was
    // seen a scrollbar wider for a moment. Once the frame is built the next frame's answer is known: true if a visible window will gain or lose its scrollbar.
    // Only windows that appeared in the last frames, or all of them right after a click with the free pointer: a list of live values (Profiler, Log) must not
    // hold frames back while a game runs
    static bool ScrollbarsWillChange()
    {
        static std::unordered_map<ImGuiID, std::pair<int, int>> s_Shown;   // window: last frame, frame it appeared in
        static int s_LastClick = -1000;
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        GLFWwindow* native = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
        const bool locked = native && glfwGetInputMode(native, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
        for (int b = 0; b < ImGuiMouseButton_COUNT; ++b)
            if (!locked && (g.IO.MouseClicked[b] || g.IO.MouseReleased[b]))
                s_LastClick = g.FrameCount;
        bool change = false;
        for (const ImGuiWindow* w : g.Windows)
        {
            if (w->Active && !w->Hidden)
            {
                auto& [last, appeared] = s_Shown.try_emplace(w->ID, -2, 0).first->second;
                if (last != g.FrameCount - 1)
                    appeared = g.FrameCount;
                last = g.FrameCount;
                if (g.FrameCount - appeared > 10 && g.FrameCount - s_LastClick > 5)
                    continue;
            }
            if (!w->Active || w->Hidden || w->SkipItems || w->Collapsed ||
                (w->Flags & (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_AlwaysVerticalScrollbar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_Tooltip)))
                continue;
            if (w->AutoFitFramesX > 0 || w->AutoFitFramesY > 0)
                continue;
            // The same sizes as in ImGui::Begin ("SCROLLBAR VISIBILITY")
            const float content = w->ContentSizeExplicit.y != 0.0f ? w->ContentSizeExplicit.y : std::trunc(w->DC.CursorMaxPos.y - w->DC.CursorStartPos.y);
            const float needed = content + w->WindowPadding.y * 2.0f;
            const float available = w->InnerRect.GetHeight() + w->ScrollbarSizes.y;
            const bool next = needed > available || (w->ScrollbarX && needed > available - ImGui::GetStyle().ScrollbarSize);
            change |= next != w->ScrollbarY;
        }
        return change;
    }

    // A panel or popup that opens must have its final width from its first shown frame (a page of the Hub and a tab of the editor were seen opening a little
    // wider and then narrower). ScrollbarsWillChange keeps such a frame from the screen; every change that is still shown in the first 45 frames of a window
    // is written to the log, unless the user pressed something, scrolled or resized since. The test command layout_jumps reads the list
    static void WatchPanelLayouts()
    {
        struct Seen { int Frame = -2, Age = 0; float Inner = 0.0f, Outer = 0.0f; ImVec2 Content; bool Bar = false, Touched = false; };
        static std::unordered_map<ImGuiID, Seen> s_Seen;
        static ImVec2 s_Display;
        static int s_Frame = 0;   // frames that reached the screen
        ++s_Frame;
        ImGuiContext& g = *ImGui::GetCurrentContext();
        const ImGuiIO& io = g.IO;
        bool touched = g.MovingWindow != nullptr || io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f || io.InputQueueCharacters.Size > 0 ||
                       io.DisplaySize.x != s_Display.x || io.DisplaySize.y != s_Display.y;
        for (bool clicked : io.MouseClicked)
            touched |= clicked;
        s_Display = io.DisplaySize;
        for (const ImGuiWindow* w : g.Windows)
        {
            if (!w->Active || w->Hidden || (w->Flags & (ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_ChildMenu)))
                continue;
            Seen& s = s_Seen[w->ID];
            const float inner = w->InnerRect.GetWidth(), outer = w->SizeFull.x;
            const ImVec2 content(w->DC.CursorMaxPos.x - w->DC.CursorStartPos.x, w->DC.CursorMaxPos.y - w->DC.CursorStartPos.y);
            // Other content (another object in the Inspector, live rows, a number with one digit less in a window that fits its text) is no jump
            const bool other = std::fabs(content.y - s.Content.y) > 1.0f || ((w->Flags & ImGuiWindowFlags_AlwaysAutoResize) && std::fabs(content.x - s.Content.x) > 1.0f);
            if (s.Frame != s_Frame - 1)
                s = Seen{};
            else
            {
                ++s.Age;
                s.Touched |= touched;
                if (s.Age <= 45 && !s.Touched && !other && std::fabs(inner - s.Inner) > 0.5f && s_LayoutJumps.size() < 60)
                {
                    char line[320];
                    std::snprintf(line, sizeof(line), "'%s' changed its width %d frames after it appeared: %.0f -> %.0f (window %.0f -> %.0f, scrollbar %s -> %s)", w->Name, s.Age,
                                  s.Inner, inner, s.Outer, outer, s.Bar ? "on" : "off", w->ScrollbarY ? "on" : "off");
                    s_LayoutJumps.push_back(line);
                    CQ_CORE_INFO("[UI] {0}", line);
                }
            }
            s.Frame = s_Frame;
            s.Inner = inner;
            s.Outer = outer;
            s.Content = content;
            s.Bar = w->ScrollbarY;
        }
        // The same for the columns of tables: ImGui fits them to what was drawn the frame before
        struct SeenTable { int Frame = -2, Age = 0, Rows = 0; float Width = 0.0f; bool Touched = false; std::vector<float> Columns; };
        static std::unordered_map<ImGuiID, SeenTable> s_SeenTables;
        for (int n = 0; n < g.Tables.GetMapSize(); ++n)
        {
            const ImGuiTable* t = g.Tables.TryGetMapData(n);
            if (!t || t->LastFrameActive != g.FrameCount || !t->OuterWindow || t->OuterWindow->Hidden || t->OuterWindow->SkipItems)
                continue;
            SeenTable& s = s_SeenTables[t->ID];
            const float width = t->WorkRect.GetWidth();
            std::vector<float> columns((size_t)t->ColumnsCount);
            for (size_t c = 0; c < columns.size(); ++c)
                columns[c] = t->Columns[(int)c].WidthGiven;
            if (s.Frame != s_Frame - 1 || s.Columns.size() != columns.size())
                s = SeenTable{};
            else
            {
                ++s.Age;
                s.Touched |= touched;
                for (size_t c = 0; c < columns.size() && s.Age <= 45 && !s.Touched && s.Rows == t->CurrentRow && s.Width == width; ++c)
                    if (std::fabs(columns[c] - s.Columns[c]) > 1.5f)
                    {
                        if (s_LayoutJumps.size() < 60)
                        {
                            char line[320];
                            std::snprintf(line, sizeof(line), "column %d of a table in '%s' changed its width %d frames after it appeared: %.0f -> %.0f", (int)c + 1, t->OuterWindow->Name,
                                          s.Age, s.Columns[c], columns[c]);
                            s_LayoutJumps.push_back(line);
                            CQ_CORE_INFO("[UI] {0}", line);
                        }
                        break;
                    }
            }
            s.Frame = s_Frame;
            s.Rows = t->CurrentRow;
            s.Width = width;
            s.Columns = std::move(columns);
        }
    }

    void ImGuiLayer::End()
    {
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::GetFrameCount() <= 1)
            s_SkipPresent = true;
        Application& app = Application::Get();
        io.DisplaySize = ImVec2((float)app.GetWindow().GetWidth(), (float)app.GetWindow().GetHeight());

        // Rendering
        KeepNavCursorForNavigationKeys();
        // A frame laid out with a wrong scrollbar is not shown; the previous picture stays for one frame more. At most three in a row (a panel inside a panel
        // settles one after the other), so a layout that never settles is shown as it is
        static int s_Unsettled = 0;
        const bool unsettled = ScrollbarsWillChange();
        s_Unsettled = unsettled ? s_Unsettled + 1 : 0;
        const bool hold = unsettled && s_Unsettled <= 3;
        if (hold)
            s_SkipPresent = true;
        else
            WatchPanelLayouts();
        ImGui::Render();
        if (std::exchange(s_ClearFrame, false))
        {
            // The same eight bits per channel ImGui would draw
            const ImVec4 color = ImGui::ColorConvertU32ToFloat4(s_ClearColor);
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glClearColor(color.x, color.y, color.z, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // (a frame that is not shown does not exist for the tests either: they check what is on the screen)
        if (Automation::IsActive() && !hold)
        {
            int fbWidth = 0, fbHeight = 0;
            glfwGetFramebufferSize(static_cast<GLFWwindow*>(app.GetWindow().GetNativeWindow()), &fbWidth, &fbHeight);
            Automation::OnFrameRendered((uint32_t)fbWidth, (uint32_t)fbHeight);
        }

        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            GLFWwindow* backup_current_context = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            // Panels moved into a separate window accept file drops too
            for (ImGuiViewport* vp : ImGui::GetPlatformIO().Viewports)
                if (vp != ImGui::GetMainViewport() && vp->PlatformHandle)
                    glfwSetDropCallback(static_cast<GLFWwindow*>(vp->PlatformHandle), [](GLFWwindow*, int count, const char* paths[]) {
                        WindowFileDropEvent event(std::vector<std::string>(paths, paths + count));
                        Application::Get().OnEvent(event);
                    });
            if (!hold)
                ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backup_current_context);
            OpenGLShader::ForgetCurrentProgram();
        }
    }

    void ImGuiLayer::SetDarkThemeColors()
    {
        ImGuiStyle& style = ImGui::GetStyle();

        // Layout
        style.WindowPadding = ImVec2(8.0f, 8.0f);
        style.FramePadding = ImVec2(6.0f, 4.0f);
        style.CellPadding = ImVec2(6.0f, 3.0f);
        style.ItemSpacing = ImVec2(7.0f, 5.0f);
        style.ItemInnerSpacing = ImVec2(5.0f, 4.0f);
        style.IndentSpacing = 16.0f;
        style.ScrollbarSize = 12.0f;
        style.GrabMinSize = 10.0f;

        // Borders and corners
        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 0.0f;
        style.TabBorderSize = 0.0f;
        style.WindowRounding = 4.0f;
        style.ChildRounding = 4.0f;
        style.FrameRounding = 4.0f;
        style.PopupRounding = 4.0f;
        style.ScrollbarRounding = 6.0f;
        style.GrabRounding = 3.0f;
        style.TabRounding = 4.0f;
        style.WindowTitleAlign = ImVec2(0.02f, 0.5f);
        style.WindowMenuButtonPosition = ImGuiDir_None;
        style.SeparatorTextBorderSize = 1.0f;
        style.DockingSeparatorSize = 2.0f;

        // Colours: layered dark greys + a blue accent
        auto& c = style.Colors;
        const ImVec4 bg0 = ImVec4(0.086f, 0.090f, 0.098f, 1.0f);   // the darkest (behind the dock)
        const ImVec4 bg1 = ImVec4(0.110f, 0.115f, 0.125f, 1.0f);   // window
        const ImVec4 bg2 = ImVec4(0.145f, 0.150f, 0.163f, 1.0f);   // frame / title
        const ImVec4 bg3 = ImVec4(0.190f, 0.197f, 0.214f, 1.0f);   // hover
        const ImVec4 bg4 = ImVec4(0.235f, 0.244f, 0.265f, 1.0f);   // active
        const ImVec4 accent = ImVec4(0.259f, 0.533f, 0.961f, 1.0f);
        const ImVec4 accentDim = ImVec4(0.200f, 0.400f, 0.720f, 1.0f);
        const ImVec4 text = ImVec4(0.900f, 0.910f, 0.930f, 1.0f);
        const ImVec4 textDim = ImVec4(0.520f, 0.540f, 0.570f, 1.0f);
        const ImVec4 border = ImVec4(0.050f, 0.052f, 0.058f, 1.0f);

        c[ImGuiCol_Text] = text;
        c[ImGuiCol_TextDisabled] = textDim;
        c[ImGuiCol_WindowBg] = bg1;
        c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_PopupBg] = ImVec4(0.120f, 0.125f, 0.135f, 0.98f);
        c[ImGuiCol_Border] = border;
        c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_FrameBg] = bg2;
        c[ImGuiCol_FrameBgHovered] = bg3;
        c[ImGuiCol_FrameBgActive] = bg4;
        c[ImGuiCol_TitleBg] = bg0;
        c[ImGuiCol_TitleBgActive] = bg0;
        c[ImGuiCol_TitleBgCollapsed] = bg0;
        c[ImGuiCol_MenuBarBg] = bg0;
        c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_ScrollbarGrab] = bg3;
        c[ImGuiCol_ScrollbarGrabHovered] = bg4;
        c[ImGuiCol_ScrollbarGrabActive] = accentDim;
        c[ImGuiCol_CheckMark] = accent;
        c[ImGuiCol_SliderGrab] = accentDim;
        c[ImGuiCol_SliderGrabActive] = accent;
        c[ImGuiCol_Button] = bg2;
        c[ImGuiCol_ButtonHovered] = bg3;
        c[ImGuiCol_ButtonActive] = bg4;
        c[ImGuiCol_Header] = bg2;
        c[ImGuiCol_HeaderHovered] = bg3;
        c[ImGuiCol_HeaderActive] = ImVec4(accentDim.x, accentDim.y, accentDim.z, 0.55f);
        c[ImGuiCol_Separator] = ImVec4(0.180f, 0.186f, 0.200f, 1.0f);
        c[ImGuiCol_SeparatorHovered] = accentDim;
        c[ImGuiCol_SeparatorActive] = accent;
        c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_ResizeGripHovered] = accentDim;
        c[ImGuiCol_ResizeGripActive] = accent;
        c[ImGuiCol_Tab] = bg0;
        c[ImGuiCol_TabHovered] = bg3;
        c[ImGuiCol_TabSelected] = bg1;
        c[ImGuiCol_TabSelectedOverline] = accent;
        c[ImGuiCol_TabDimmed] = bg0;
        c[ImGuiCol_TabDimmedSelected] = bg1;
        c[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(0.35f, 0.37f, 0.40f, 1.0f);
        c[ImGuiCol_DockingPreview] = ImVec4(accent.x, accent.y, accent.z, 0.6f);
        c[ImGuiCol_DockingEmptyBg] = bg0;
        c[ImGuiCol_PlotLines] = accent;
        c[ImGuiCol_PlotHistogram] = accent;
        c[ImGuiCol_TableHeaderBg] = bg2;
        c[ImGuiCol_TableBorderStrong] = border;
        c[ImGuiCol_TableBorderLight] = ImVec4(0.16f, 0.165f, 0.18f, 1.0f);
        c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.025f);
        c[ImGuiCol_TextSelectedBg] = ImVec4(accent.x, accent.y, accent.z, 0.35f);
        c[ImGuiCol_DragDropTarget] = accent;
        c[ImGuiCol_NavCursor] = accent;
        c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.55f);
    }
}
