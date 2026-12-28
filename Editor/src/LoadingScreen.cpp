#include "LoadingScreen.h"

#include "Core/Application.h"
#include "Core/Debug/StartupTrace.h"
#include "Core/Base/Version.h"
#include "Core/ImGui/ImGuiLayer.h"
#include "Core/Logging/Log.h"
#include "Core/Utils/LoadingProgress.h"
#include "Core/Base/WindowsSplash.h"
#include "Renderer/RHI/RendererAPI.h"
#include "Renderer/RHI/Texture.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <thread>
#include <memory>

namespace Conqueror::Editor::LoadingScreen
{
    namespace fs = std::filesystem;

    namespace
    {
        struct State
        {
            bool Active = false;
            std::string Project;
            std::string Step = "Opening project";
            std::string Detail;
            float Fraction = 0.0f;
            std::shared_ptr<Texture2D> Art;      // the project's thumbnail
            std::shared_ptr<Texture2D> Emblem;   // if there is no thumbnail
            std::shared_ptr<Texture2D> Logo;     // the logo with white text
            std::chrono::steady_clock::time_point LastDraw{};
            int Draws = 0;
            // A separate splash window (as in Unity): no title bar or buttons; the editor's main window is hidden during
            // loading
            GLFWwindow* Splash = nullptr;
            bool Transparent = false;   // rounded corners + a shadow; on Wayland the window covers the screen and only the card is visible
            bool FullArea = false;      // Wayland: the client cannot position the window, so the card stays in the middle of the screen
            bool Decorated = false;
            bool MainVisibleWhileLoading = false;
            int SplashW = 0, SplashH = 0;
        };

        constexpr float kCardW = 760.0f;
        constexpr float kShadow = 24.0f;   // the shadow margin around the card in a transparent window

        float BaseFontSize()
        {
            const ImGuiStyle& style = ImGui::GetStyle();
            float fs = style.FontSizeBase > 0.0f ? style.FontSizeBase : 0.0f;
            if (fs <= 0.0f && ImGui::GetIO().FontDefault)
                fs = ImGui::GetIO().FontDefault->LegacySize;
            if (fs <= 0.0f && !ImGui::GetIO().Fonts->Fonts.empty())
                fs = ImGui::GetIO().Fonts->Fonts[0]->LegacySize;
            return (fs > 0.0f ? fs : 16.0f) * (style.FontScaleMain > 0.0f ? style.FontScaleMain : 1.0f);
        }

        float CardArtH(float cardW) { return std::round(cardW * 9.0f / 16.0f * 0.92f); }
        float CardH(float cardW, float fs) { return CardArtH(cardW) + std::round(fs * 6.2f); }

        State& S()
        {
            static auto& s = *new State();
            return s;
        }

        std::shared_ptr<Texture2D> TryLoad(const fs::path& path)
        {
            std::error_code ec;
            if (!fs::exists(path, ec))
                return nullptr;
            auto tex = Texture2D::Create(path.string());
            return tex && tex->GetRendererID() && tex->GetWidth() > 1 ? tex : nullptr;
        }

        // Fills the box with the image keeping the aspect ratio (the overflowing edge is cropped)
        void ImageCover(ImDrawList* dl, const std::shared_ptr<Texture2D>& tex, ImVec2 a, ImVec2 b, float rounding, ImDrawFlags flags)
        {
            const float bw = b.x - a.x, bh = b.y - a.y;
            const float tw = (float)tex->GetWidth(), th = (float)tex->GetHeight();
            float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
            if (tw / th > bw / bh)
            {
                const float keep = (bw / bh) / (tw / th);
                u0 = (1.0f - keep) * 0.5f;
                u1 = 1.0f - u0;
            }
            else
            {
                const float keep = (tw / th) / (bw / bh);
                v0 = (1.0f - keep) * 0.5f;
                v1 = 1.0f - v0;
            }
            // Texture rows go bottom to top (OpenGL): v flipped
            dl->AddImageRounded((ImTextureID)(uint64_t)tex->GetRendererID(), a, b, ImVec2(u0, 1.0f - v0), ImVec2(u1, 1.0f - v1), IM_COL32_WHITE,
                                rounding, flags);
        }

        std::string Ellipsize(const std::string& text, float maxWidth, ImFont* font, float size)
        {
            if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x <= maxWidth)
                return text;
            // Shorten from the start: the end of the file path (the file name) stays visible
            for (size_t cut = 1; cut < text.size(); ++cut)
            {
                const std::string t = "..." + text.substr(cut);
                if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, t.c_str()).x <= maxWidth)
                    return t;
            }
            return "...";
        }

        // Splash window: with OpenGL a context shared with the main window (textures, the ImGui font atlas shared); Vulkan and Metal show the card's picture in a
        // window without a context (an opaque one of the card's size; the main window stood there empty and still while a project opened). No title bar (no
        // close / minimise / maximise buttons either). On Wayland, since the client cannot centre the window, the window covers the
        // work area, is fully transparent and passes clicks through to the windows below: only the card in the middle shows on
        // screen. On other systems it is the card's size, in the middle of the screen, always on top
        void CreateSplash()
        {
            State& s = S();
            const bool ownContext = RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL;
#if defined(CQ_PLATFORM_WINDOWS)
            if (!ownContext)
                return;   // Windows has a card of its own (WindowsSplash)
#endif
            GLFWwindow* main = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
            bool wayland = false;
#if defined(GLFW_PLATFORM_WAYLAND)
            wayland = ownContext && glfwGetPlatform() == GLFW_PLATFORM_WAYLAND;
#endif
            const float fs = BaseFontSize();
            const int cardW = (int)kCardW, cardH = (int)CardH(kCardW, fs);
            int wx = 0, wy = 0, ww = 0, wh = 0;
            if (GLFWmonitor* mon = glfwGetPrimaryMonitor())
                glfwGetMonitorWorkarea(mon, &wx, &wy, &ww, &wh);
            const int shadow = ownContext ? (int)kShadow : 0;
            int w = cardW + 2 * shadow, h = cardH + 2 * shadow;
            if (wayland && ww > 0 && wh > 0)
            {
                w = ww;
                h = wh;
            }
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
            glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
            glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_TRUE);
            glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, ownContext ? GLFW_TRUE : GLFW_FALSE);
            if (!ownContext)
                glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
            glfwWindowHint(GLFW_MAXIMIZED, wayland ? GLFW_TRUE : GLFW_FALSE);
            glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, wayland ? GLFW_TRUE : GLFW_FALSE);
            glfwWindowHint(GLFW_FLOATING, wayland ? GLFW_FALSE : GLFW_TRUE);
            s.Splash = glfwCreateWindow(w, h, "Conqueror's Engine", nullptr, ownContext ? main : nullptr);
            if (!s.Splash && ownContext)
            {
                glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_FALSE);
                glfwWindowHint(GLFW_MAXIMIZED, GLFW_FALSE);
                glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, GLFW_FALSE);
                s.Splash = glfwCreateWindow(cardW, cardH, "Conqueror's Engine", nullptr, main);
            }
            // The hints back to the defaults: so the following windows (panels dragged out) do not
            // inherit them
            glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);
            glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
            glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
            glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_FALSE);
            glfwWindowHint(GLFW_MAXIMIZED, GLFW_FALSE);
            glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, GLFW_FALSE);
            glfwWindowHint(GLFW_FLOATING, GLFW_FALSE);
            if (!ownContext)
                glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
            if (!s.Splash)
            {
                CQ_CORE_WARN("[Loading] Could not open the splash window; the editor opens without it");
                return;
            }
            s.Transparent = ownContext && glfwGetWindowAttrib(s.Splash, GLFW_TRANSPARENT_FRAMEBUFFER) == GLFW_TRUE;
            s.FullArea = wayland && s.Transparent;
            if (!s.Transparent)
            {
                // No transparency (X11 without a compositor): a plain window the size of the card; on Wayland
                // the maximise is removed too
                glfwRestoreWindow(s.Splash);
                glfwSetWindowSize(s.Splash, cardW, cardH);
                w = cardW;
                h = cardH;
            }
            if (!wayland && ww > 0 && wh > 0)
                glfwSetWindowPos(s.Splash, wx + (ww - w) / 2, wy + (wh - h) / 2);
            glfwShowWindow(s.Splash);
            if (ownContext)
            {
                GLFWwindow* previous = glfwGetCurrentContext();
                glfwMakeContextCurrent(s.Splash);
                glfwSwapInterval(0);   // so loading does not wait for vsync
                glfwMakeContextCurrent(previous);
            }
            s.Decorated = glfwGetWindowAttrib(s.Splash, GLFW_DECORATED) == GLFW_TRUE;
            glfwGetWindowSize(s.Splash, &s.SplashW, &s.SplashH);
            CQ_CORE_INFO("[Loading] Splash window {0}x{1} ({2})", s.SplashW, s.SplashH,
                         s.FullArea ? "transparent, covers the work area" : s.Transparent ? "transparent" : "opaque");
        }

        void Draw()
        {
            State& s = S();
            if (!s.Splash)
                return;
            Application& app = Application::Get();
            glfwPollEvents();
            int ww = 0, wh = 0, fbw = 0, fbh = 0;
            glfwGetWindowSize(s.Splash, &ww, &wh);
            glfwGetFramebufferSize(s.Splash, &fbw, &fbh);
            if (ww <= 0 || wh <= 0 || fbw <= 0 || fbh <= 0)
                return;
            s.SplashW = ww;
            s.SplashH = wh;
            ImGuiLayer::OverrideNextDisplaySize((float)ww, (float)wh, (float)fbw / (float)ww, (float)fbh / (float)wh);
            ImGuiLayer* imgui = app.GetImGuiLayer();
            imgui->Begin();
            ImGuiViewport* vp = ImGui::GetMainViewport();
            ImDrawList* dl = ImGui::GetForegroundDrawList(vp);
            ImFont* regular = ImGui::GetFont();
            ImFont* bold = ImGuiLayer::GetFont(ImGuiLayer::FontRole::Bold);
            if (!bold)
                bold = regular;
            const float fs = ImGui::GetFontSize();

            // Card: a 16:9 image + a bottom strip (at the ratio of Unity's splash window). In a card-sized window it fills the
            // window (apart from the shadow margin); in the screen-covering transparent window on Wayland it is in the middle
            const float margin = s.FullArea ? 0.0f : (s.Transparent ? kShadow : 0.0f);
            const float cardW = s.FullArea ? std::min(kCardW, vp->Size.x - 80.0f) : vp->Size.x - 2.0f * margin;
            const float artH = CardArtH(cardW);
            const float cardH = s.FullArea ? artH + std::round(fs * 6.2f) : vp->Size.y - 2.0f * margin;
            const float rounding = s.Transparent ? 10.0f : 0.0f;
            const ImVec2 a(std::round(vp->Pos.x + (vp->Size.x - cardW) * 0.5f), std::round(vp->Pos.y + (vp->Size.y - cardH) * 0.5f));
            const ImVec2 b(a.x + cardW, a.y + cardH);
            if (s.Transparent)
                for (int i = 1; i <= 6; ++i)   // soft shadow
                    dl->AddRectFilled(ImVec2(a.x - i * 2.0f, a.y - i * 2.0f + 6.0f), ImVec2(b.x + i * 2.0f, b.y + i * 2.0f + 6.0f),
                                      IM_COL32(0, 0, 0, 22), rounding + i * 2.0f);
            dl->AddRectFilled(a, b, IM_COL32(22, 24, 29, 255), rounding);

            // Image area
            const ImVec2 artB(b.x, a.y + artH);
            if (s.Art)
                ImageCover(dl, s.Art, a, artB, rounding, ImDrawFlags_RoundCornersTop);
            else
            {
            {
                // A four-corner gradient; for the rounded top corners the topmost thin strip is rounded and painted with a
                // horizontal gradient
                const ImU32 tl = IM_COL32(38, 60, 118, 255), tr = IM_COL32(58, 42, 112, 255);
                dl->AddRectFilledMultiColor(ImVec2(a.x, a.y + rounding), artB, tl, tr, IM_COL32(18, 20, 32, 255), IM_COL32(16, 22, 40, 255));
                if (rounding > 0.0f)
                {
                    const int v0 = dl->VtxBuffer.Size;
                    dl->AddRectFilled(a, ImVec2(b.x, a.y + rounding + 2.0f), IM_COL32_WHITE, rounding, ImDrawFlags_RoundCornersTop);
                    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, a, ImVec2(b.x, a.y), tl, tr);
                }
            }
                if (s.Emblem)
                {
                    const float e = artH * 0.42f;
                    const ImVec2 c((a.x + b.x) * 0.5f, a.y + artH * 0.5f);
                    dl->AddImage((ImTextureID)(uint64_t)s.Emblem->GetRendererID(), ImVec2(c.x - e * 0.5f, c.y - e * 0.5f), ImVec2(c.x + e * 0.5f, c.y + e * 0.5f),
                                 ImVec2(0, 1), ImVec2(1, 0), IM_COL32(255, 255, 255, 230));
                }
            }

            // Progress bar (right under the image, full width)
            const float barH = 5.0f;
            dl->AddRectFilled(ImVec2(a.x, artB.y), ImVec2(b.x, artB.y + barH), IM_COL32(48, 52, 60, 255));
            const float f = std::clamp(s.Fraction, 0.0f, 1.0f);
            dl->AddRectFilled(ImVec2(a.x, artB.y), ImVec2(a.x + cardW * f, artB.y + barH), IM_COL32(64, 156, 255, 255));

            // Stage + detail (right-aligned, as in Unity) and the project name
            const float pad = fs * 1.2f;
            const std::string status = s.Detail.empty() ? s.Step : s.Step + " - " + s.Detail;
            const std::string shown = Ellipsize(status, cardW * 0.62f, regular, fs * 0.92f);
            const ImVec2 st = regular->CalcTextSizeA(fs * 0.92f, FLT_MAX, 0.0f, shown.c_str());
            float y = artB.y + barH + fs * 0.9f;
            dl->AddText(regular, fs * 0.92f, ImVec2(b.x - pad - st.x, y), IM_COL32(150, 155, 165, 255), shown.c_str());
            y += fs * 1.35f;
            const ImVec2 pt = bold->CalcTextSizeA(fs * 1.15f, FLT_MAX, 0.0f, s.Project.c_str());
            dl->AddText(bold, fs * 1.15f, ImVec2(b.x - pad - pt.x, y), IM_COL32(236, 238, 242, 255), s.Project.c_str());

            // The logo (bottom left) and the version (bottom right)
            const float logoH = fs * 2.3f;
            if (s.Logo)
            {
                const float logoW = logoH * (float)s.Logo->GetWidth() / (float)s.Logo->GetHeight();
                const ImVec2 la(a.x + pad, b.y - pad - logoH);
                dl->AddImage((ImTextureID)(uint64_t)s.Logo->GetRendererID(), la, ImVec2(la.x + logoW, la.y + logoH), ImVec2(0, 1), ImVec2(1, 0));
            }
            const char* version = CQ_ENGINE_VERSION;
            const ImVec2 vt = bold->CalcTextSizeA(fs * 1.05f, FLT_MAX, 0.0f, version);
            dl->AddText(bold, fs * 1.05f, ImVec2(b.x - pad - vt.x, b.y - pad - vt.y), IM_COL32(236, 238, 242, 255), version);

            // In a transparent window the outside of the card is fully transparent; otherwise the
            // card's colour
            const bool onScreen = s.Transparent ? imgui->EndInto(s.Splash, 0.0f, 0.0f, 0.0f, 0.0f)
                                               : imgui->EndInto(s.Splash, 22.0f / 255.0f, 24.0f / 255.0f, 29.0f / 255.0f, 1.0f);
            if (onScreen)
            {
                s.LastDraw = std::chrono::steady_clock::now();
                ++s.Draws;
            }
        }
    }

    void Begin(const std::string& projectName, const fs::path& projectDir)
    {
        State& s = S();
        s.Active = true;
        s.Project = projectName;
        s.Step = "Opening project";
        s.Detail.clear();
        s.Fraction = 0.0f;
        s.Draws = 0;
        GLFWwindow* main = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
        // Windows: the card is already on screen (WindowsSplash, started at the editor's entry); the main window stays hidden until its first frame
        const bool nativeCard = WindowsSplash::IsOpen();
        if (nativeCard)
            WindowsSplash::SetProject(projectName);
        else
            CreateSplash();
        if (!s.Splash && !nativeCard)
            glfwShowWindow(main);   // without a splash window the editor window stays visible during loading
        s.MainVisibleWhileLoading = glfwGetWindowAttrib(main, GLFW_VISIBLE) == GLFW_TRUE;
        // The project's thumbnail in the Hub; otherwise the emblem. The logo comes with the engine
        s.Art = TryLoad(projectDir / "Library" / "thumbnail.png");
        if (!s.Art)
            s.Emblem = TryLoad(fs::current_path() / "Resources" / "Logo" / "AppIcon" / "conqueror_256.png");
        s.Logo = TryLoad(fs::current_path() / "Resources" / "Logo" / "Conqueror_Logo.png");
        LoadingProgress::SetHandler([](const std::string& step, const std::string& detail, float fraction) {
            State& st = S();
            if (!step.empty() && step != st.Step)
                StartupTrace::Mark("loading: " + step + (detail.empty() ? std::string() : " (" + detail + ")"));
            if (WindowsSplash::IsOpen())
            {
                // The card draws itself in its own thread (30 times a second); this only hands over the numbers
                if (!step.empty())
                    st.Step = step;
                st.Detail = detail;
                if (fraction >= 0.0f)
                    st.Fraction = std::max(st.Fraction, fraction);
                WindowsSplash::Update(step, detail, fraction);
                return;
            }
            if (!step.empty())
                st.Step = step;
            st.Detail = detail;
            if (fraction >= 0.0f)
                st.Fraction = std::max(st.Fraction, fraction);
            // At most ~30 draws per second (does not slow loading); the finish and the first draw
            // always
            const auto now = std::chrono::steady_clock::now();
            if (st.Draws > 1 && fraction < 1.0f && now - st.LastDraw < std::chrono::milliseconds(33))
                return;
            Draw();
        });
        Draw();
        // Vulkan and Metal: a new window hands out its first picture a moment later (never waited for elsewhere: loading does not stop for the card)
        for (int i = 0; i < 40 && s.Splash && s.Draws == 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            Draw();
        }
        CQ_CORE_INFO("[Loading] Opening '{0}'", projectName);
        StartupTrace::Mark("loading: opening project " + projectName);
        if (!StartupTrace::PreviousProblem().empty())
            CQ_CORE_WARN("[Startup] {0}", StartupTrace::PreviousProblem());
    }

    void End()
    {
        State& s = S();
        if (!s.Active)
            return;
        // The last frame: stays on screen until the editor's first settled frame comes (nothing is shown until those
        // frames)
        s.Fraction = 1.0f;
        s.Step = "Starting editor";
        s.Detail.clear();
        if (WindowsSplash::IsOpen())
            WindowsSplash::Update("Starting editor", "", 1.0f);
        else
            Draw();
        LoadingProgress::SetHandler(nullptr);
        s.Active = false;
        GLFWwindow* main = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
        s.MainVisibleWhileLoading = s.MainVisibleWhileLoading || glfwGetWindowAttrib(main, GLFW_VISIBLE) == GLFW_TRUE;
        CQ_CORE_INFO("[Loading] Done ({0} frames drawn)", s.Draws);
        s.Art.reset();
        s.Emblem.reset();
        s.Logo.reset();
    }

    void Finish()
    {
        State& s = S();
        WindowsSplash::Close();   // the Windows card (nothing if it never opened)
        if (!s.Splash)
            return;
        GLFWwindow* main = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());
        if (glfwGetCurrentContext() == s.Splash)
            glfwMakeContextCurrent(main);
        Application::Get().GetImGuiLayer()->ForgetWindow(s.Splash);
        glfwDestroyWindow(s.Splash);
        s.Splash = nullptr;
        CQ_CORE_INFO("[Loading] Splash window closed");
    }

    bool IsActive() { return S().Active; }
    bool HadSplashWindow() { return S().SplashW > 0; }
    bool SplashDecorated() { return S().Decorated; }
    bool SplashOpen() { return S().Splash != nullptr; }
    bool MainVisibleWhileLoading() { return S().MainVisibleWhileLoading; }
    int SplashWidth() { return S().SplashW; }
    int SplashHeight() { return S().SplashH; }
    int DrawCount() { return S().Draws; }
    float LastFraction() { return S().Fraction; }
}
