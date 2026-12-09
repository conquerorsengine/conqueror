#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Texture2D;

    // Unity RectTransform: anchors relative to the parent rectangle + pivot + position / size.
    // Unit: canvas pixels (at the reference resolution scale).
    struct RectTransformComponent
    {
        glm::vec2 AnchorMin{ 0.5f, 0.5f };
        glm::vec2 AnchorMax{ 0.5f, 0.5f };
        glm::vec2 Pivot{ 0.5f, 0.5f };
        glm::vec2 AnchoredPosition{ 0.0f, 0.0f };
        glm::vec2 SizeDelta{ 160.0f, 40.0f };
        float Rotation = 0.0f;                  // degrees (Z)
        glm::vec2 Scale{ 1.0f, 1.0f };

        // Runtime: the rectangle computed in canvas space (bottom-left origin, pixels)
        glm::vec4 ComputedRect{ 0.0f };         // x, y, w, h
        glm::mat4 CanvasMatrix{ 1.0f };         // local (pivot-centred) -> canvas pixels
        bool Visible = true;
    };

    enum class UIImageType : int { Simple = 0, Sliced, Tiled, Filled };
    enum class UIFillMethod : int { Horizontal = 0, Vertical, Radial360 };

    struct UIImageComponent
    {
        glm::vec4 Color{ 1.0f };
        std::string TexturePath;               // a solid colour if empty
        std::string SpriteName;                // a sprite sheet slice
        UIImageType Type = UIImageType::Simple;
        glm::vec4 Border{ 0.0f };              // For Sliced (pixels; Border is used with a sheet slice)
        float PixelsPerUnitMultiplier = 1.0f;  // Sliced corner scale
        UIFillMethod FillMethod = UIFillMethod::Horizontal;
        float FillAmount = 1.0f;
        bool FillClockwise = true;
        bool PreserveAspect = false;
        bool RaycastTarget = true;
        float CornerRadius = 0.0f;             // a rounded rectangle if there is no texture (pixels)
        // Unity Graphic.material: a .cqmat (a UI shader in the Shader field, Create > Shader > UI Shader); empty = the
        // default
        std::string MaterialPath;

        std::shared_ptr<Texture2D> RuntimeTexture;
        std::string LoadedPath;
    };

    enum class UITextAlignH : int { Left = 0, Center, Right };
    enum class UITextAlignV : int { Top = 0, Middle, Bottom };

    struct UITextComponent
    {
        std::string Text = "New Text";
        std::string FontPath;                  // empty: the default font
        float FontSize = 32.0f;
        glm::vec4 Color{ 0.12f, 0.12f, 0.14f, 1.0f };
        UITextAlignH AlignH = UITextAlignH::Left;
        UITextAlignV AlignV = UITextAlignV::Middle;
        bool WordWrap = true;
        bool BestFit = false;
        float MinSize = 10.0f, MaxSize = 72.0f;
        float LineSpacing = 1.0f;
        bool Outline = false;
        glm::vec4 OutlineColor{ 0.0f, 0.0f, 0.0f, 1.0f };
        bool Shadow = false;
        glm::vec2 ShadowOffset{ 2.0f, -2.0f };
        glm::vec4 ShadowColor{ 0.0f, 0.0f, 0.0f, 0.5f };
        bool RaycastTarget = false;
        bool RichText = false;                 // BBCode / TMP tags ([b] [color=red] [wave] ...)
        std::string ColorGradient;             // .cqcolorgradient: a colour gradient per letter
        bool AutoTranslate = true;             // Godot auto_translate: if the text is a translation key, its translation in the active language is shown
    };

    enum class UITransition : int { None = 0, ColorTint, Scale };

    // The shared state of selectables (Button/Toggle/Slider/...)
    struct UISelectableState
    {
        bool Interactable = true;
        UITransition Transition = UITransition::ColorTint;
        glm::vec4 NormalColor{ 1.0f };
        glm::vec4 HighlightedColor{ 0.92f, 0.92f, 0.92f, 1.0f };
        glm::vec4 PressedColor{ 0.75f, 0.75f, 0.75f, 1.0f };
        glm::vec4 DisabledColor{ 0.78f, 0.78f, 0.78f, 0.5f };
        float FadeDuration = 0.1f;
        // Keyboard / gamepad navigation (Unity Selectable.Navigation, 199): 0 Automatic, 1 Horizontal, 2 Vertical, 3 None, 4 Explicit
        int NavigationMode = 0;
        uint64_t SelectOnUp = 0, SelectOnDown = 0, SelectOnLeft = 0, SelectOnRight = 0;   // Explicit: the UUIDs of the target elements
        // Runtime
        bool GroupInteractable = true;          // a Canvas Group above may turn off the interaction
        bool Selected = false;                  // selected with keyboard / gamepad navigation
        bool Hovered = false;
        bool Pressed = false;
        glm::vec4 CurrentTint{ 1.0f };
        float CurrentScale = 1.0f;
    };

    struct UIButtonComponent
    {
        UISelectableState Selectable;
        std::string OnClick;                   // the event name (scripts read it with UI.WasClicked/Event)
        // Runtime
        uint32_t ClickCount = 0;
        bool ClickedThisFrame = false;
    };

    struct UIToggleComponent
    {
        UISelectableState Selectable;
        bool IsOn = true;
        int Group = 0;                         // 0: no group; only one in the same group is on
        std::string OnValueChanged;
        bool ChangedThisFrame = false;
    };

    enum class UISliderDirection : int { LeftToRight = 0, RightToLeft, BottomToTop, TopToBottom };

    struct UISliderComponent
    {
        UISelectableState Selectable;
        float MinValue = 0.0f, MaxValue = 1.0f, Value = 0.5f;
        bool WholeNumbers = false;
        UISliderDirection Direction = UISliderDirection::LeftToRight;
        glm::vec4 BackgroundColor{ 0.8f, 0.8f, 0.82f, 1.0f };
        glm::vec4 FillColor{ 0.26f, 0.59f, 0.98f, 1.0f };
        glm::vec4 HandleColor{ 1.0f };
        float HandleSize = 22.0f;
        std::string OnValueChanged;
        bool Dragging = false;
        bool ChangedThisFrame = false;
    };

    enum class UIContentType : int { Standard = 0, IntegerNumber, DecimalNumber, Alphanumeric, Password };

    struct UIInputFieldComponent
    {
        UISelectableState Selectable;
        std::string Text;
        std::string Placeholder = "Enter text...";
        int CharacterLimit = 0;                // 0 unlimited
        UIContentType ContentType = UIContentType::Standard;
        float FontSize = 26.0f;
        glm::vec4 TextColor{ 0.1f, 0.1f, 0.12f, 1.0f };
        glm::vec4 PlaceholderColor{ 0.5f, 0.5f, 0.55f, 1.0f };
        glm::vec4 BackgroundColor{ 1.0f };
        std::string OnSubmit;
        // Runtime
        bool Focused = false;
        int Caret = 0;                          // code point index
        float CaretBlink = 0.0f;
        bool SubmittedThisFrame = false;
    };

    struct UIDropdownComponent
    {
        UISelectableState Selectable;
        std::vector<std::string> Options{ "Option A", "Option B", "Option C" };
        int Value = 0;
        bool AutoTranslate = true;   // if the options are translation keys their translations are shown (like Godot's OptionButton)
        float FontSize = 26.0f;
        std::string OnValueChanged;
        bool Expanded = false;
        bool ChangedThisFrame = false;
        int HoveredOption = -1;
    };

    struct UIScrollRectComponent
    {
        bool Horizontal = false;
        bool Vertical = true;
        float ScrollSensitivity = 40.0f;
        bool Mask = true;                      // clip the content to the rectangle
        glm::vec2 NormalizedPosition{ 0.0f, 1.0f };  // 0..1 (1 = top)
        bool ShowScrollbar = true;
        // Runtime
        glm::vec2 ContentOffset{ 0.0f };       // pixels
        glm::vec2 ContentSize{ 0.0f };
        bool Dragging = false;
        // The bound Scrollbar entities (synced both ways)
        uint64_t HorizontalScrollbar = 0;
        uint64_t VerticalScrollbar = 0;
    };

    // Unity CanvasGroup: the subtree's alpha, interaction and click blocking
    struct UICanvasGroupComponent
    {
        float Alpha = 1.0f;
        bool Interactable = true;
        bool BlocksRaycasts = true;
        bool IgnoreParentGroups = false;
    };

    // Unity RectMask2D: clips the children to its own rectangle (can be narrowed with padding)
    struct UIRectMask2DComponent
    {
        glm::vec4 Padding{ 0.0f };             // left, right, top, bottom
    };

    // Unity Mask: clips the children to its own rectangle; the mask image can be hidden
    struct UIMaskComponent
    {
        bool ShowMaskGraphic = true;
    };

    // Unity RawImage: any texture (video, render texture, file) + a UV rectangle
    struct UIRawImageComponent
    {
        std::string TexturePath;
        glm::vec4 Color{ 1.0f };
        glm::vec4 UVRect{ 0.0f, 0.0f, 1.0f, 1.0f };   // x, y, width, height
        bool RaycastTarget = true;
        std::string MaterialPath;                     // Unity Graphic.material (a .cqmat with a UI shader)
        std::shared_ptr<Texture2D> RuntimeTexture;
        std::string LoadedPath;
        std::shared_ptr<Texture2D> ExternalTexture;   // set by the Video Player / a script (takes precedence over the file)
    };

    enum class UIFitMode : int { Unconstrained = 0, MinSize, PreferredSize };
    // Unity ContentSizeFitter: sets the size by the content (text / layout group)
    struct UIContentSizeFitterComponent
    {
        UIFitMode HorizontalFit = UIFitMode::Unconstrained;
        UIFitMode VerticalFit = UIFitMode::PreferredSize;
    };

    enum class UIAspectMode : int { None = 0, WidthControlsHeight, HeightControlsWidth, FitInParent, EnvelopeParent };
    struct UIAspectRatioFitterComponent
    {
        UIAspectMode Mode = UIAspectMode::WidthControlsHeight;
        float AspectRatio = 1.0f;              // width / height
    };

    // Unity LayoutElement: reports a min / preferred / flexible size to layout groups (-1 = none)
    struct UILayoutElementComponent
    {
        bool IgnoreLayout = false;
        float MinWidth = -1.0f, MinHeight = -1.0f;
        float PreferredWidth = -1.0f, PreferredHeight = -1.0f;
        float FlexibleWidth = -1.0f, FlexibleHeight = -1.0f;
    };

    enum class UIScrollbarDirection : int { LeftToRight = 0, RightToLeft, BottomToTop, TopToBottom };
    struct UIScrollbarComponent
    {
        UISelectableState Selectable;
        UIScrollbarDirection Direction = UIScrollbarDirection::BottomToTop;
        float Value = 0.0f;                    // 0..1
        float Size = 0.2f;                     // the handle's ratio 0..1
        int NumberOfSteps = 0;                 // 0 = continuous
        glm::vec4 BackgroundColor{ 0.85f, 0.85f, 0.88f, 1.0f };
        glm::vec4 HandleColor{ 0.55f, 0.56f, 0.62f, 1.0f };
        std::string OnValueChanged;
        // Runtime
        bool Dragging = false;
        float DragGrab = 0.0f;                 // the grab point inside the handle (0..1)
        bool ChangedThisFrame = false;
    };

    // Unity Shadow / Outline (BaseMeshEffect): the image or text is drawn again behind, offset, with the effect colour
    // Unity UI > Effects > Position As UV1: the local position of every vertex of the image (Image / Raw Image / Text) (relative to the pivot,
    // canvas pixels) is written into the second UV channel (UV1); custom UI shaders (Image > Material) read it with a_UV1
    struct UIPositionAsUV1Component
    {
        uint8_t Reserved = 0;                   // no fields (EnTT does not give empty types with get<>)
    };

    struct UIShadowComponent
    {
        glm::vec4 EffectColor{ 0.0f, 0.0f, 0.0f, 0.5f };
        glm::vec2 EffectDistance{ 1.0f, -1.0f };   // pixels
        bool UseGraphicAlpha = true;
    };

    struct UIOutlineComponent
    {
        glm::vec4 EffectColor{ 0.0f, 0.0f, 0.0f, 0.5f };
        glm::vec2 EffectDistance{ 1.0f, -1.0f };   // in four directions
        bool UseGraphicAlpha = true;
    };

    // Unity EventTrigger: calls script methods on the same entity on pointer / navigation events
    struct UIEventTriggerComponent
    {
        std::string PointerEnter, PointerExit, PointerDown, PointerUp, PointerClick, Drag, Scroll;
        std::string Select, Deselect, Submit, Cancel;
    };

    // Unity EventSystem: the keyboard / gamepad navigation settings (still works with the defaults
    // if missing)
    struct UIEventSystemComponent
    {
        uint64_t FirstSelected = 0;
        bool SendNavigationEvents = true;
        float RepeatDelay = 0.4f;              // the first repeat when held (s)
        float RepeatRate = 0.12f;              // the later repeats (s)
    };

    enum class UILayoutType : int { Horizontal = 0, Vertical, Grid, HorizontalFlow, VerticalFlow };   // Flow: Godot H/VFlowContainer (what does not fit goes to the next row)
    enum class UIChildAlignment : int { UpperLeft = 0, UpperCenter, UpperRight, MiddleLeft, MiddleCenter, MiddleRight, LowerLeft, LowerCenter, LowerRight };

    struct UILayoutGroupComponent
    {
        UILayoutType Type = UILayoutType::Vertical;
        glm::vec4 Padding{ 10.0f, 10.0f, 10.0f, 10.0f };   // left, right, top, bottom
        float Spacing = 8.0f;
        glm::vec2 CellSize{ 100.0f, 100.0f };               // Grid
        glm::vec2 GridSpacing{ 8.0f, 8.0f };
        int Constraint = 0;                                 // Grid: 0 flexible, >0 fixed columns
        UIChildAlignment ChildAlignment = UIChildAlignment::UpperLeft;
        bool ControlChildWidth = true;
        bool ControlChildHeight = false;
        bool ChildForceExpandWidth = true;
        bool ChildForceExpandHeight = false;
        bool FitContent = false;                            // grow to the content size (ScrollRect content)
    };
}
