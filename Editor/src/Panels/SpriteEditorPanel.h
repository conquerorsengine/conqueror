#pragma once

#include "Renderer/SpriteSheet.h"

#include <imgui.h>
#include <glm/glm.hpp>
#include <glm/mat3x3.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Texture2D;
}

namespace Conqueror::Editor
{
    // The counterpart of the Unity Sprite Editor: automatic / grid slicing, creating and editing rectangles by hand
    // (move, resize), pivot, 9-slice borders, trimming, undo / redo; the result is saved as "<texture>.cqsprite". The
    // modes in the top-left menu: Sprite Editor, Custom Outline (the draw mesh), Custom Physics Shape (Polygon
    // Collider 2D), Secondary Textures (_NormalMap, _MaskTex ...) and Skinning Editor (bones, mesh, weights;
    // SpriteEditorModes.cpp).
    class SpriteEditorPanel
    {
    public:
        enum class EditorMode { Sprite = 0, Outline, Physics, Secondary, Skin };
        // New tools are appended at the end (automation / saves). Unity Skinning Editor: Create Edge,
        // Split Edge
        enum class SkinTool { PreviewPose = 0, EditBone, CreateBone, SplitBone, AutoGeometry, EditGeometry, CreateVertex, AutoWeights, WeightSlider, WeightBrush,
                              CreateEdge, SplitEdge };

        SpriteEditorPanel() = default;

        void OnImGuiRender(bool* open);
        bool Open(const std::filesystem::path& texturePath);
        bool Apply();
        void Revert();

        const std::filesystem::path& GetTexturePath() const { return m_TexturePath; }
        SpriteSheet& GetSheet() { return m_Sheet; }
        bool IsDirty() const { return m_Dirty; }

        // Slicing for automation / tests
        void SliceGridBySize(glm::ivec2 cell, glm::ivec2 offset = {}, glm::ivec2 padding = {});
        void SliceGridByCount(glm::ivec2 count);
        void SliceAutomatic();

        void SetMode(EditorMode mode);
        EditorMode GetMode() const { return m_Mode; }
        void SelectSprite(int index);
        int GetSelectedSprite() const { return m_Selected; }
        glm::vec2 CanvasPoint(const glm::vec2& texturePixel) const { return TexToScreen(texturePixel); }

        // Custom Outline / Custom Physics Shape: the outline of the non-transparent region for the selected slice (all if
        // nothing is selected)
        void GenerateShapes(float tolerance);

        // Skinning Editor (the selected slice)
        void SetSkinTool(SkinTool tool);
        int SkinAddBone(const glm::vec2& start, const glm::vec2& tip, int parent);
        void SkinAutoGeometry(int density, int alphaTolerance);
        void SkinAutoWeights();
        void SkinSetPose(int bone, float degrees);
        void SkinResetPose();
        // Unity Create Edge: a permanent edge between vertices a-b (the mesh is retriangulated; the triangles crossing the edge are removed
        // and both sides are filled)
        bool SkinCreateEdge(int a, int b, std::string* error = nullptr);
        // Unity Split Edge: splits the a-b edge at t (0..1); the new vertex
        int SkinSplitEdge(int a, int b, float t);
        // Unity Bone Influence: whether the bone affects this sprite; when turned off its weights are
        // removed
        void SkinSetBoneInfluence(int bone, bool influence);
        // Unity Copy Rig / Paste Rig: the bones (and the mesh + weights) are copied scaled to the slice
        // size
        void SkinCopyRig();
        bool SkinPasteRig(bool bones, bool mesh);
        bool SkinHasEdge(int a, int b) const;
        // Secondary Textures
        void AddSecondaryTexture(const std::string& name, const std::string& path);

    private:
        enum class DragMode
        {
            None, Create, Move, Pan, Pivot,
            ResizeL, ResizeR, ResizeB, ResizeT, ResizeLB, ResizeRB, ResizeLT, ResizeRT,
            BorderL, BorderR, BorderB, BorderT
        };

        void DrawToolbar();
        void DrawCanvas();
        void DrawSidebar();
        void DrawSlicePopup();
        void DrawSpriteList();
        void DrawCanvasInfo(bool hovered, const glm::vec2& mouseTex);

        // Modes (SpriteEditorModes.cpp)
        void DrawModeCanvas(bool hovered);
        void DrawPolygonToolbar();
        void DrawPolygonMode(ImDrawList* dl, bool hovered);
        void DrawPolygonSidebar();
        void DrawSecondarySidebar();
        void DrawSkinMode(ImDrawList* dl, bool hovered);
        void DrawSkinSidebar();
        void HandleModeShortcuts();
        void EnsureSingleSprite();
        void ValidateModeSelection();
        int SpriteAt(const glm::vec2& texturePixel) const;
        std::string UniqueBoneName(const SpriteSkinData& skin) const;
        void EnsurePoseSize(const SpriteSkinData& skin);
        std::vector<glm::mat3> SkinPoseMatrices(const SpriteSkinData& skin) const;

        glm::vec2 TexToScreen(const glm::vec2& px) const;
        glm::vec2 ScreenToTex(const glm::vec2& screen) const;
        void FrameAll();

        void PushUndo();
        void Undo();
        void Redo();
        void MarkDirty() { m_Dirty = true; }
        void AddSprites(const std::vector<glm::vec4>& rects, bool replace);
        glm::vec2 PivotPreset(int preset) const;

        std::filesystem::path m_TexturePath;
        std::shared_ptr<Texture2D> m_Texture;
        std::vector<uint8_t> m_Pixels; // RGBA8, row 0 = top
        int m_Width = 0, m_Height = 0;

        SpriteSheet m_Sheet;
        EditorMode m_Mode = EditorMode::Sprite;
        bool m_ReadOnly = false;   // A Packages asset: only shown (Unity: "the asset is not editable")
        bool m_Dirty = false;
        int m_Selected = -1;

        std::vector<std::vector<SpriteDef>> m_UndoStack;
        std::vector<std::vector<SpriteDef>> m_RedoStack;

        // View
        ImVec2 m_CanvasMin{ 0, 0 }, m_CanvasSize{ 0, 0 };
        glm::vec2 m_Pan{ 0.0f };
        float m_Zoom = 1.0f;
        bool m_RequestFrame = true;
        bool m_ShowGrid = true;

        // Interaction
        DragMode m_Drag = DragMode::None;
        glm::vec2 m_DragStartTex{ 0.0f };
        glm::vec4 m_DragStartRect{ 0.0f };
        glm::vec4 m_DragStartBorder{ 0.0f };
        bool m_DragPushedUndo = false;

        // Slicing settings
        int m_SliceType = 0;       // 0 Automatic, 1 Cell size, 2 Cell count
        glm::ivec2 m_CellSize{ 32, 32 };
        glm::ivec2 m_CellCount{ 4, 4 };
        glm::ivec2 m_Offset{ 0, 0 };
        glm::ivec2 m_Padding{ 0, 0 };
        int m_SlicePivot = 0;      // preset index
        bool m_SliceKeepExisting = false;
        bool m_SkipEmpty = true;
        int m_MinSize = 4;

        // Custom Outline / Physics Shape
        int m_PolyPath = -1, m_PolyVertex = -1;     // the selected vertex
        bool m_PolyDragging = false;
        bool m_PolyCreating = false;
        glm::vec2 m_PolyCreateStart{ 0.0f };
        bool m_Snap = true;
        float m_OutlineTolerance = 0.5f;
        std::vector<std::vector<glm::vec2>> m_PolyClipboard;
        bool m_HasPolyClipboard = false;

        // Secondary Textures: preview
        int m_SecondarySelected = -1;
        std::shared_ptr<Texture2D> m_SecondaryPreview;
        std::string m_SecondaryPreviewPath;

        // Skinning Editor
        enum class SkinDrag { None, Joint, Tip, Body, PoseRotate, PoseMove, Vertices, BoxSelect, Brush };
        SkinTool m_SkinTool = SkinTool::EditBone;
        SkinDrag m_SkinDrag = SkinDrag::None;
        int m_SelectedBone = -1;
        std::vector<int> m_SelectedVerts;
        glm::vec2 m_SkinDragLast{ 0.0f };
        glm::vec2 m_BoxStart{ 0.0f };
        bool m_BonePlacing = false;
        glm::vec2 m_BoneStart{ 0.0f };
        int m_BoneParent = -1;
        ImVec2 m_BonePressScreen{ 0, 0 };
        std::vector<float> m_PoseRotation;          // radians; preview only, not saved
        std::vector<glm::vec2> m_PoseOffset;
        int m_Density = 12;
        int m_AlphaTolerance = 1;
        bool m_GeometryWeights = true;
        float m_BrushSize = 24.0f;                  // texture pixels (radius)
        float m_BrushHardness = 0.5f;
        float m_BrushStep = 0.15f;
        int m_BrushMode = 0;                        // 0 Add, 1 Subtract, 2 Smooth
        int m_SliderMode = 0;                       // 0 Add & Subtract, 1 Smooth
        float m_SliderValue = 0.0f;
        bool m_SliderPushedUndo = false;
        int m_EdgeStart = -1;                       // Create Edge: the last vertex of the chain
        std::string m_SkinMessage;                  // tool warning (the edge goes outside the mesh ...)
        // Unity Visibility: bone and mesh transparency
        float m_BoneOpacity = 1.0f;
        float m_MeshOpacity = 1.0f;
        // The Copy Rig clipboard (with the slice size)
        SpriteSkinData m_RigClipboard;
        glm::vec2 m_RigClipboardSize{ 0.0f };
        bool m_HasRigClipboard = false;
        bool m_PasteBones = true, m_PasteMesh = true;

        std::vector<SpriteDef> m_SidebarSnapshot;
        bool m_SidebarEditing = false;

        bool m_ConfirmDiscard = false;
        std::filesystem::path m_PendingOpen;
    };
}
