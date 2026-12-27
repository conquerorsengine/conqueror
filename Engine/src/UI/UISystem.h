#pragma once

#include "Core/Base/Base.h"
#include "Scene/Entity.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;

    // A frame's UI input (pixels, bottom-left origin)
    struct UIInputState
    {
        bool Valid = false;                 // the cursor is inside the view
        glm::vec2 MousePosition{ 0.0f };
        bool MouseDown = false;
        bool MousePressed = false;
        bool MouseReleased = false;
        float Scroll = 0.0f;
        std::vector<uint32_t> Characters;   // typed characters (UTF-32)
        bool Backspace = false, Delete = false, Enter = false, Escape = false, Tab = false;
        bool Left = false, Right = false, Home = false, End = false;
        bool Up = false, Down = false, Space = false;   // keyboard navigation (the gamepad is read inside UISystem)
    };

    struct UIEvent
    {
        std::string Name;     // the OnClick/OnValueChanged name (the entity name if empty)
        std::string Type;     // "Click", "ValueChanged", "Submit"
        Entity Source;
        float Value = 0.0f;
    };

    // A Canvas Render Target draw command (top-left origin, pixels)
    struct CanvasCommand
    {
        enum class Kind { Clear, Rect, Text, Image } Type = Kind::Clear;
        glm::vec4 Color{ 1.0f };
        glm::vec4 Box{ 0.0f };   // x, y, w, h
        std::string Text;        // text or a texture path
        float Size = 24.0f;
    };

    // The counterpart of Unity UGUI: RectTransform layout, Canvas Scaler, widgets, the event system
    // and drawing (screen space / world space / editor).
    class CQ_API UISystem
    {
    public:
        // Layout + input (screen-space canvases). screenSize: pixels.
        static void Update(Scene& scene, const glm::vec2& screenSize, const UIInputState& input, float dt);
        // Before the scripts of a frame: is the place a finger or button just went down at over the UI (IsPointerOverUI)
        static void UpdatePointerOver(Scene& scene, const glm::vec2& screenSize, const UIInputState& input);
        // Draw the screen-space canvases into the current framebuffer (after post-processing)
        static void RenderScreenSpace(Scene& scene, const glm::vec2& screenSize);
        // Draw the world-space canvases (and, in the editor, the screen-space ones inside the
        // scene)
        static void RenderWorldSpace(Scene& scene, const glm::mat4& viewProjection, bool includeOverlayCanvases, const glm::vec2& editorScreenSize);
        // Editor: draw the screen-space canvases in the scene view after the grid (so the grid does not cover the UI). 274 / 294:
        // in the Viewport (3D) "Screen UI in Scene" is drawn after anti-aliasing and tone mapping (over the final image as in the
        // Game view; like the grid in 273b): the scene pass defers the canvases, and after post-processing the Viewport copies the
        // scene's depth into its own buffer and draws them with RenderDeferredEditorOverlay
        static void DeferEditorOverlayCanvases(Scene& scene, const glm::mat4& viewProjection, const glm::vec2& editorScreenSize);
        static bool HasDeferredEditorOverlay();
        static void RenderDeferredEditorOverlay();
        static void RenderEditorOverlayCanvases(Scene& scene, const glm::mat4& viewProjection, const glm::vec2& editorScreenSize,
                                                bool depthTest = false);
        // Editor: compute the layout and set the UI entities' WorldTransform for the scene view
        static void UpdateEditorTransforms(Scene& scene, const glm::vec2& referenceScreenSize);

        // Events (cleared every frame)
        static const std::vector<UIEvent>& GetEvents();
        // Add to the event queue (Godot controls: UIControls)
        static void QueueEvent(Entity e, const std::string& configured, const char* type, float value);
        static bool WasClicked(const std::string& nameOrEntity);
        static bool IsPointerOverUI();
        // On-screen keyboard (Steam Deck / gamepad / touch): 0 automatic, 1 always, 2 off (cvar ui.OnScreenKeyboard)
        static void SetOnScreenKeyboardMode(int mode);
        static int GetOnScreenKeyboardMode();
        static bool IsOnScreenKeyboardOpen();
        // Automation: the screen rectangle of the labelled key (x, y, w, h; bottom-left origin); false if
        // the keyboard is closed
        static bool GetOnScreenKeyRect(const std::string& label, glm::vec4& rect);
        // Keyboard / gamepad navigation: the selected element
        static Entity GetSelected(Scene& scene);
        static void SetSelected(Scene& scene, Entity element);

        // A world matrix from canvas pixels (the editor scene view)
        static glm::mat4 GetCanvasWorldMatrix(Entity canvas, const glm::vec2& screenSize);
        static float GetCanvasScaleFactor(Entity canvas, const glm::vec2& screenSize);
        static glm::vec2 GetCanvasSize(Entity canvas, const glm::vec2& screenSize);

        // Ready UI elements (the Hierarchy menu, scripts): parent must be a canvas or a UI element
        static Entity CreateCanvas(Scene& scene, const std::string& name = "Canvas");
        static Entity CreateElement(Scene& scene, const std::string& type, Entity parent);
        // Move a UI element in the scene view (world delta -> AnchoredPosition)
        static void MoveElementWorld(Entity element, const glm::vec3& worldDelta, const glm::vec2& screenSize);

        // Draw into a Canvas Render Target (framebuffer: the target's FBO)
        static void DrawCanvas(uint32_t framebuffer, uint32_t width, uint32_t height, const std::vector<CanvasCommand>& commands);

        static void Shutdown();

        // UI Editor (199): only this canvas is laid out / drawn (0: all). Used while the design surface draws into its own
        // framebuffer
        static void SetSoloCanvas(uint64_t canvasUUID);
        // Keyboard / gamepad navigation (the UI Editor's arrows): is the element selectable, which element is
        // reached in a direction
        static bool IsSelectable(Entity e);
        static struct UISelectableState* GetSelectableState(Entity e);
        static Entity NavigationTarget(Scene& scene, Entity from, const glm::ivec2& dir);

    private:
        static void RenderCanvasesInWorld(Scene& scene, const glm::mat4& viewProjection, bool includeWorld, bool includeOverlay, const glm::vec2& editorScreenSize,
                                          bool depthTest = false);
    };
}
