#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"

// The Viewport panel: document tabs, a tool bar, and one, two or four panes
class MViewportTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Viewport;

    /** The viewport of InEditor */
    explicit MViewportTool(class MEditor& InEditor);

    /** Releases the pictures, the badges and the world renderer */
    ~MViewportTool() override;

    /** Draws the shown world into the picture, once per frame after the panels were laid out */
    void Render(class MRenderer& Renderer) override;

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] FVector GetViewCenter() const;

    /** The panes and their cameras, to restore after a restart */
    [[nodiscard]] FViewportViews WriteViews() const { return LViewportLibrary::WriteViews(Data); }

    /** Takes back the panes and cameras that WriteViews gave */
    void ReadViews(const FViewportViews& Views) { LViewportLibrary::ReadViews(Data, Editor, Views); }

    /** Chooses the tool */
    void SetTool(EViewportTool Tool);

private:
    /** What a pane keeps to draw: its picture, its frozen culling view and its overlay */
    struct FPaneRender final
    {
        /** The picture the world is drawn into */
        TUniquePtr<class ATextureAsset> Picture;

        /** The view its camera culls by while culling is frozen, or unset */
        TOptional<FFrozenCulling> Frozen;

        /** What it draws over its picture in this frame */
        FViewportOverlayView Overlay;
    };

    /** Draws the panel: the scene strip, the tool bar, then each pane */
    void Draw();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

    /** Pane Index's picture, or null before it is made */
    [[nodiscard]] class ATextureAsset* GetPicture(int32 Index) const;

    /** Draws pane Index at Size with its overlays and the mouse's work */
    [[nodiscard]] bool DrawPane(int32 Index, FVector2 Size, bool bSplit);

    /** Hands the mouse and keys over the active pane to the viewport */
    [[nodiscard]] bool HandlePaneInput(const class WUICanvasWidget& Canvas, bool bOverNavigation);

    /** Hands the mouse over the active pane to the other tools; true when one of them takes the left button */
    [[nodiscard]] bool ShareMouseWithTools(const class WUICanvasWidget& Canvas, const struct FViewportInput& Input, bool bOverNavigation);

    /** Draws the game's debug words and UI over pane Index's picture */
    void DrawGameUI(const class WUICanvasWidget& Canvas, int32 Index);

    /** Outlines pane Index while a placeable asset is dragged, and places it when dropped */
    void DrawDrop(const class WUICanvasWidget& Canvas, int32 Index, FVector2 Size);

    /** Tints the pane under a drag and says in a pill at its top what letting go does */
    void DrawDropPill(const class WUICanvasWidget& Canvas, FVector2 Size, FStringView Action);

    /** Makes the current pane's overlay for this frame and draws its words, gizmo and legend */
    void DrawOverlays(const class WUICanvasWidget& Canvas, FVector2 Size);

    /** Draws a frame around the picture while the game plays */
    void DrawPlayOverlay(const class WUICanvasWidget& Canvas, FVector2 Size);

    /** Draws the navigation disc and the view label at the bottom left; true when the mouse is on them */
    [[nodiscard]] bool DrawNavigation(const class WUICanvasWidget& Canvas, FVector2 Size);

    /** Draws a small tooltip with its bottom-left corner at BottomLeft: Text, then Key */
    void DrawNavigationTip(const class WUICanvasWidget& Canvas, FVector2 BottomLeft, FStringView Text, FStringView Key);

    /** Draws the view's name, which opens the pane's view menu, from LeftMiddle */
    [[nodiscard]] bool DrawViewLabel(const class WUICanvasWidget& Canvas, FVector2 LeftMiddle);

    /** Draws the strips over the picture: the active prefab's, and the piloted camera's */
    void DrawSceneStrip();

    /** Draws the strip under the tabs while a prefab tab is active */
    void DrawPrefabStrip(const FPrefabStripView& Prefab);

    /** Draws the strip that names the piloted camera, with the way out */
    void DrawPilotStrip(const FSceneStripView& Strip);

    /** Draws the switch between the editor's modes, such as Select and Terrain */
    void DrawModes();

    /** Draws the bar of modes, tools, snaps, gizmo space, view, view modes and the Show menu */
    void DrawToolBar();

    /** Draws the location, rotation and scale snaps, each with a menu of sizes */
    void DrawSnaps();

    /** Draws the view modes, the Show menu and the layout button, right-aligned */
    void DrawModeBar();

    /** Draws the shown world into Picture as the current pane sees it */
    void RenderPane(class MRenderer& Renderer, FPaneRender& Pane);

    /** Draws the game as it draws itself, through its camera, into the current picture */
    void RenderGame(class MRenderer& Renderer, class MGame& Game, FVector2 PictureSize, TOptional<FFrozenCulling>& Frozen);

    /** Draws the edit world as the current pane sees it, with its overlay and sprites */
    void RenderEditView(class MRenderer& Renderer, TOptional<FFrozenCulling>& Frozen);

    /** Starts the current pane's scene in view Mode and draws meshes, drop preview and debug */
    void RenderScene(class MRenderer& Renderer, const struct FRenderViewDesc& Mode, TOptional<FFrozenCulling>& Frozen);

    /** Draws the sprite quads, textured, or as outlines when bWireframe */
    void DrawSpriteQuads(class MRenderer& Renderer, const TArray<FSpriteQuad>& Quads, bool bWireframe);

    /** Makes WorldRenderer's meshes follow the editor's rules with bEdit, else the game's */
    void UseMeshRules(bool bEdit);

    /** Draws the current pane's overlay lines and the shared marks into the scene */
    void DrawSceneOverlay(class MRenderer& Renderer);

    /** Draws the shared markers: badges on lights and cameras, dots elsewhere */
    void DrawMarkers(class MRenderer& Renderer);

    /** Makes the badge textures again when their size in pixels changed; returns that size */
    int32 MakeBadgeTextures(class MRenderer& Renderer);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The viewport's state */
    FViewportData Data;

    /** Draws the shown world as the game draws itself while it plays, else as the editor sees it */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The rules WorldRenderer's meshes last followed: 0 for the game's */
    uint64 MeshRules = ~0ull;

    /** What each pane keeps to draw, by pane */
    TArray<FPaneRender> PaneRenders;

    /** The panes drawn in this frame, whose pictures are seen */
    TArray<int32> DrawnPanes;

    /** The marks every pane draws in this frame, made once for all of them */
    FViewportOverlayView Marks;

    /** Each badge picture's texture, by picture */
    TStaticArray<TUniquePtr<class ATextureAsset>, static_cast<int32>(EBadgePicture::Count)> BadgeTextures;

    /** True while a tool, such as a brush, takes the left button over the active pane */
    bool bToolMouse = false;

    /** The badge textures' size in pixels; 0 before they are made */
    int32 BadgeTextureSize = 0;
};
