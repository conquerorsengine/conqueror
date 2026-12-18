#include "Core/Base/WindowsSplash.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <thread>

#include <windows.h>
#include <objidl.h>
using std::min;   // gdiplus.h uses min / max, which NOMINMAX removed
using std::max;
#include <gdiplus.h>

#include "Core/Base/Version.h"

#pragma comment(lib, "gdiplus.lib")

namespace Conqueror::WindowsSplash
{
    namespace
    {
        namespace fs = std::filesystem;

        struct State
        {
            std::mutex Lock;
            std::wstring Project, Step = L"Opening project", Detail;
            float Fraction = 0.0f;
            fs::path ProjectDir, ResourceDir;
            std::thread Thread;
            std::atomic<bool> Open{false};
            std::atomic<bool> StopRequested{false};
            HWND Window = nullptr;
            HWND Backdrop = nullptr;   // (card thread only)
        };

        State& S()
        {
            static auto* s = new State();
            return *s;
        }

        std::wstring Wide(const std::string& s)
        {
            if (s.empty())
                return L"";
            const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
            std::wstring w((size_t)std::max(n, 0), L'\0');
            if (n > 0)
                MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
            return w;
        }

        constexpr float kCardW = 760.0f;   // at 96 dpi, as the Linux card

        struct Images
        {
            std::unique_ptr<Gdiplus::Bitmap> Art, Emblem, Logo;
        };

        std::unique_ptr<Gdiplus::Bitmap> TryLoad(const fs::path& path)
        {
            std::error_code ec;
            if (!fs::exists(path, ec))
                return nullptr;
            auto bmp = std::make_unique<Gdiplus::Bitmap>(path.wstring().c_str());
            if (bmp->GetLastStatus() != Gdiplus::Ok || bmp->GetWidth() < 2)
                return nullptr;
            return bmp;
        }

        void Paint(HWND hwnd, HDC dc, Images& img, float scale)
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            const int W = rc.right - rc.left, H = rc.bottom - rc.top;
            if (W <= 0 || H <= 0)
                return;
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, W, H);
            HGDIOBJ old = SelectObject(mem, bmp);
            {
                Gdiplus::Graphics g(mem);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

                std::wstring project, step, detail;
                float fraction;
                {
                    std::lock_guard<std::mutex> lock(S().Lock);
                    project = S().Project; step = S().Step; detail = S().Detail; fraction = S().Fraction;
                }
                const float artH = std::round(W * 9.0f / 16.0f * 0.92f);
                // The card
                Gdiplus::SolidBrush card(Gdiplus::Color(255, 22, 24, 29));
                g.FillRectangle(&card, 0, 0, W, H);
                // The picture: the project's thumbnail (cropped to fill) or the four-corner gradient with the emblem
                if (img.Art)
                {
                    const float iw = (float)img.Art->GetWidth(), ih = (float)img.Art->GetHeight();
                    const float k = std::max((float)W / iw, artH / ih);
                    const float sw = (float)W / k, sh = artH / k;
                    Gdiplus::Rect dest(0, 0, W, (int)artH);
                    g.DrawImage(img.Art.get(), dest, (INT)((iw - sw) * 0.5f), (INT)((ih - sh) * 0.5f), (INT)sw, (INT)sh, Gdiplus::UnitPixel);
                }
                else
                {
                    Gdiplus::LinearGradientBrush grad(Gdiplus::Point(0, 0), Gdiplus::Point(0, (int)artH), Gdiplus::Color(255, 40, 62, 120), Gdiplus::Color(255, 16, 22, 40));
                    g.FillRectangle(&grad, 0, 0, W, (int)artH);
                    if (img.Emblem)
                    {
                        const float e = artH * 0.42f;
                        g.DrawImage(img.Emblem.get(), Gdiplus::RectF((W - e) * 0.5f, (artH - e) * 0.5f, e, e));
                    }
                }
                // The progress bar under the picture
                const float barH = std::max(4.0f, 5.0f * scale);
                Gdiplus::SolidBrush barBg(Gdiplus::Color(255, 48, 52, 60)), barFill(Gdiplus::Color(255, 64, 156, 255));
                g.FillRectangle(&barBg, 0.0f, artH, (float)W, barH);
                g.FillRectangle(&barFill, 0.0f, artH, (float)W * std::clamp(fraction, 0.0f, 1.0f), barH);

                const float fs = 15.0f * scale;
                const float pad = fs * 1.2f;
                Gdiplus::FontFamily family(L"Segoe UI");
                Gdiplus::Font regular(&family, fs * 0.92f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
                Gdiplus::Font bold(&family, fs * 1.15f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
                Gdiplus::Font boldSmall(&family, fs * 1.05f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
                Gdiplus::StringFormat right;
                right.SetAlignment(Gdiplus::StringAlignmentFar);
                right.SetTrimming(Gdiplus::StringTrimmingEllipsisPath);
                right.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
                const std::wstring status = detail.empty() ? step : step + L" - " + detail;
                Gdiplus::SolidBrush grey(Gdiplus::Color(255, 150, 155, 165)), white(Gdiplus::Color(255, 236, 238, 242));
                float y = artH + barH + fs * 0.9f;
                g.DrawString(status.c_str(), -1, &regular, Gdiplus::RectF(pad, y, W - 2 * pad, fs * 1.4f), &right, &grey);
                y += fs * 1.35f;
                g.DrawString(project.c_str(), -1, &bold, Gdiplus::RectF(pad, y, W - 2 * pad, fs * 1.6f), &right, &white);
                // The logo (bottom left) and the version (bottom right)
                const float logoH = fs * 2.3f;
                if (img.Logo)
                {
                    const float logoW = logoH * (float)img.Logo->GetWidth() / (float)img.Logo->GetHeight();
                    g.DrawImage(img.Logo.get(), Gdiplus::RectF(pad, H - pad - logoH, logoW, logoH));
                }
                const std::wstring version = Wide(CQ_ENGINE_VERSION);
                g.DrawString(version.c_str(), -1, &boldSmall, Gdiplus::RectF(pad, H - pad - fs * 1.4f, W - 2 * pad, fs * 1.5f), &right, &white);
            }
            BitBlt(dc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }

        // Windows fades a window in when it is shown (a grey, half transparent veil on the desktop for a moment, and the card appeared transparent):
        // no transition for the card and the backdrop. dwmapi is loaded at run time.
        void NoTransition(HWND hwnd)
        {
            if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll"))
            {
                using SetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
                if (auto setAttr = reinterpret_cast<SetAttrFn>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute"))))
                {
                    const BOOL disable = TRUE;
                    setAttr(hwnd, 3 /* DWMWA_TRANSITIONS_FORCEDISABLED */, &disable, sizeof(disable));
                }
                FreeLibrary(dwm);
            }
        }

        struct Context
        {
            Images Img;
            float Scale = 1.0f;
        };

        LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
        {
            Context* ctx = reinterpret_cast<Context*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            switch (msg)
            {
                case WM_ERASEBKGND:
                    return 1;
                case WM_PAINT:
                {
                    PAINTSTRUCT ps;
                    HDC dc = BeginPaint(hwnd, &ps);
                    if (ctx)
                        Paint(hwnd, dc, ctx->Img, ctx->Scale);
                    EndPaint(hwnd, &ps);
                    return 0;
                }
                case WM_TIMER:
                    if (S().StopRequested.load())
                        DestroyWindow(hwnd);
                    else
                        InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case WM_NCHITTEST:
                    return HTCLIENT;
                case WM_APP + 1:   // Cover(): the dark backdrop behind the card
                {
                    State& st = S();
                    if (!st.Backdrop)
                    {
                        WNDCLASSEXW bc{};
                        bc.cbSize = sizeof(bc);
                        bc.lpfnWndProc = DefWindowProcW;
                        bc.hInstance = GetModuleHandleW(nullptr);
                        bc.hbrBackground = CreateSolidBrush(RGB(22, 24, 29));
                        bc.lpszClassName = L"ConquerorSplashBackdrop";
                        RegisterClassExW(&bc);
                        st.Backdrop = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, bc.lpszClassName, L"", WS_POPUP, 0, 0,
                                                      GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, bc.hInstance, nullptr);
                        if (st.Backdrop)
                        {
                            NoTransition(st.Backdrop);
                            ShowWindow(st.Backdrop, SW_SHOWNOACTIVATE);
                            UpdateWindow(st.Backdrop);
                            SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);   // the card above the backdrop (neither is topmost: clicking another window brings that one to the front, like the other cards)
                        }
                    }
                    return 0;
                }
                case WM_DESTROY:
                    if (S().Backdrop)
                    {
                        DestroyWindow(S().Backdrop);
                        S().Backdrop = nullptr;
                    }
                    PostQuitMessage(0);
                    return 0;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        }

        void ThreadMain()
        {
            State& s = S();
            // Per-monitor DPI aware for this thread: the process may not be aware yet when the card opens (the window library sets it later), then the
            // work area and the sizes were virtualised and the card was off centre on a scaled screen
            if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
            {
                using SetCtxFn = void* (WINAPI*)(void*);
                if (auto fn = reinterpret_cast<SetCtxFn>(reinterpret_cast<void*>(GetProcAddress(user32, "SetThreadDpiAwarenessContext"))))
                    fn(reinterpret_cast<void*>(static_cast<INT_PTR>(-4)));   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
            }
            Gdiplus::GdiplusStartupInput input;
            ULONG_PTR token = 0;
            if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
            {
                s.Open = false;
                return;
            }
            {
                Context ctx;
                // The sizes at the screen's dpi (the editor is per-monitor aware; the card is on the primary monitor)
                HDC screen = GetDC(nullptr);
                const int dpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
                if (screen) ReleaseDC(nullptr, screen);
                ctx.Scale = std::max(1.0f, (float)dpi / 96.0f);
                ctx.Img.Art = TryLoad(s.ProjectDir / "Library" / "thumbnail.png");
                if (!ctx.Img.Art)
                    ctx.Img.Emblem = TryLoad(s.ResourceDir / "Resources" / "Logo" / "AppIcon" / "conqueror_256.png");
                ctx.Img.Logo = TryLoad(s.ResourceDir / "Resources" / "Logo" / "Conqueror_Logo.png");

                HINSTANCE inst = GetModuleHandleW(nullptr);
                WNDCLASSEXW wc{};
                wc.cbSize = sizeof(wc);
                wc.lpfnWndProc = Proc;
                wc.hInstance = inst;
                wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
                wc.lpszClassName = L"ConquerorSplash";
                RegisterClassExW(&wc);
                const int cardW = (int)(kCardW * ctx.Scale);
                const int artH = (int)std::round(cardW * 9.0f / 16.0f * 0.92f);
                const int cardH = artH + (int)std::round(15.0f * ctx.Scale * 6.2f);
                RECT work{};
                SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
                const int x = work.left + ((work.right - work.left) - cardW) / 2, y = work.top + ((work.bottom - work.top) - cardH) / 2;
                HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Conqueror's Engine", WS_POPUP, x, y, cardW, cardH, nullptr, nullptr, inst, nullptr);
                if (!hwnd)
                {
                    s.Open = false;
                    Gdiplus::GdiplusShutdown(token);
                    return;
                }
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&ctx));
                // Rounded corners
                HRGN rgn = CreateRoundRectRgn(0, 0, cardW + 1, cardH + 1, (int)(14 * ctx.Scale), (int)(14 * ctx.Scale));
                SetWindowRgn(hwnd, rgn, TRUE);
                s.Window = hwnd;
                NoTransition(hwnd);
                ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                UpdateWindow(hwnd);
                SetTimer(hwnd, 1, 33, nullptr);
                s.Open = true;
                MSG msg;
                while (GetMessageW(&msg, nullptr, 0, 0) > 0)
                {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
                s.Open = false;
                s.Window = nullptr;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                UnregisterClassW(wc.lpszClassName, inst);
            }
            Gdiplus::GdiplusShutdown(token);
        }
    }

    void Start(const std::string& projectName, const fs::path& projectDir, const fs::path& resourceDir)
    {
        State& s = S();
        if (s.Thread.joinable())
            return;
        {
            std::lock_guard<std::mutex> lock(s.Lock);
            s.Project = Wide(projectName);
            s.ProjectDir = projectDir;
            s.ResourceDir = resourceDir;
            s.Fraction = 0.0f;
        }
        s.StopRequested = false;
        s.Open = true;   // the card is on its way; a Close right away still stops it
        s.Thread = std::thread(ThreadMain);
    }

    void Update(const std::string& step, const std::string& detail, float fraction)
    {
        State& s = S();
        std::lock_guard<std::mutex> lock(s.Lock);
        if (!step.empty())
            s.Step = Wide(step);
        s.Detail = Wide(detail);
        if (fraction >= 0.0f)
            s.Fraction = std::max(s.Fraction, std::min(fraction, 1.0f));
    }

    void SetProject(const std::string& projectName)
    {
        std::lock_guard<std::mutex> lock(S().Lock);
        S().Project = Wide(projectName);
    }

    void Close()
    {
        State& s = S();
        if (!s.Thread.joinable())
            return;
        s.StopRequested = true;
        if (s.Window)
            PostMessageW(s.Window, WM_CLOSE, 0, 0);
        s.Thread.join();
        s.Open = false;
    }

    bool IsOpen() { return S().Open.load() && S().Thread.joinable(); }

    void Cover()
    {
        State& s = S();
        if (s.Window && s.Open.load())
            PostMessageW(s.Window, WM_APP + 1, 0, 0);
    }
}
#endif
