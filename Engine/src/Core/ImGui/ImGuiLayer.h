#pragma once

#include "Core/Layer.h"
#include "Core/Events/Event.h"
#include "Core/Events/ApplicationEvent.h"
#include "Core/Events/KeyEvent.h"
#include "Core/Events/MouseEvent.h"

#include <string>
#include <vector>

struct ImFont;

namespace Conqueror
{
    class ImGuiLayer : public Layer
    {
    public:
        ImGuiLayer();
        virtual ~ImGuiLayer() = default;

        virtual void OnAttach() override;
        virtual void OnDetach() override;
        virtual void OnEvent(Event& e) override;

        void Begin();
        void End();

        void BlockEvents(bool block) { m_BlockEvents = block; }
        
        void SetDarkThemeColors();

        enum class FontRole { Regular = 0, Bold, Large, Mono, Count };
        // Editor fonts (the Font Awesome icons are merged into Regular / Bold / Large)
        static ::ImFont* GetFont(FontRole role);
        // Should the window not show this frame (read once). On ImGui's first frame the panels are not visible yet (only the menu
        // bar, the rest black): that frame is not presented, the window first appears with the full layout (238)
        static bool ConsumeSkipPresent();
        // This frame is not sent to the screen (until the layout settles while the editor opens)
        static void RequestSkipPresent();
        // This frame starts by clearing the window with that style colour (ImGuiCol) instead of a rectangle a background window lays over all of it
        static void ClearThisFrame(int styleColor);
        // Panels and popups that changed their width by themselves right after they appeared (each is also in the log)
        static const std::vector<std::string>& GetLayoutJumps();
        static void ClearLayoutJumps();
        // Splash window (270): on the next Begin ImGui's display size becomes this (instead of the main window's); EndInto
        // draws the frame into that window and shows it (OpenGL: a context of its own shared with the main one; the other graphics APIs show a texture in
        // it). false: the window was not ready and keeps its picture. ForgetWindow: before that window is destroyed
        static void OverrideNextDisplaySize(float width, float height, float fbScaleX, float fbScaleY);
        bool EndInto(void* nativeWindow, float clearR, float clearG, float clearB, float clearA);
        void ForgetWindow(void* nativeWindow);

    private:
        void LoadFonts();
        static ::ImFont* s_Fonts[(int)FontRole::Count];

        bool m_BlockEvents = true;
    };
}
